#include "PathfinderPanel.h"

#include "CPathEditSelection.h"
#include "CPaths.h"
#include "CPlotLayer.h"
#include "PathBooleanOps.h"
#include "PathEditOps.h"
#include "PathFitOps.h"
#include "VectorDoc.h"

#include <algorithm>
#include <vector>
#if defined(RIGARTBOARDS_HAS_IMGUI)
#include <imgui.h>
#include "ImGuiExpr.h"
#endif

namespace rigkit {
namespace {

int copyPathEntry(const ecs::CPaths& src, size_t i, ecs::CPaths& dst) {
	const int idx = static_cast<int>(dst.paths.size());
	dst.paths.push_back(src.paths[i]);
	pathEdit::ensurePathPaintSlots(dst, idx);
	if (i < src.pathColors.size()) {
		dst.pathColors[idx] = src.pathColors[i];
	}
	dst.pathFilled[idx] = src.isFilled(i) ? 1 : 0;
	dst.pathStroked[idx] = src.isStroked(i) ? 1 : 0;
	if (i < src.pathStrokeColors.size()) {
		dst.pathStrokeColors[idx] = src.pathStrokeColors[i];
	}
	dst.pathStrokeWidths[idx] = src.strokeWidth(i);
	dst.pathFillPaint[idx] = src.fillPaint(i);
	dst.pathStrokePaint[idx] = src.strokePaint(i);
	if (src.isEvenOdd(i)) {
		dst.pathFillRule.resize(static_cast<size_t>(idx) + 1, 0);
		dst.pathFillRule[static_cast<size_t>(idx)] = 1;
	}
	pathEdit::setPathStrokeCap(dst, idx, src.strokeCap(i));
	pathEdit::setPathStrokeJoin(dst, idx, src.strokeJoin(i));
	pathEdit::setPathMiterLimit(dst, idx, src.miterLimit(i));
	if (src.isDashed(i)) {
		pathEdit::setPathDash(dst, idx, src.pathDash[i], src.dashOffset(i));
	}
	return idx;
}

} // namespace

PathfinderPanel::PathfinderPanel(const std::string& title) : ImGuiPanel(title) {
	setCategory("Artboards");
}

void PathfinderPanel::renderContents() {
	if (!m_doc) {
		ImGui::TextUnformatted("No VectorDoc");
		return;
	}
	auto& sel = m_doc->pathEdit();
	const auto layers = m_doc->layerEntities();

	auto bagOf = [&](int li) -> ecs::CPaths* {
		if (li < 0 || li >= static_cast<int>(layers.size())) {
			return nullptr;
		}
		auto e = layers[static_cast<size_t>(li)];
		if (!m_doc->ecs().hasComponent<ecs::CPaths>(e)) {
			return nullptr;
		}
		return &m_doc->ecs().getComponent<ecs::CPaths>(e);
	};

	const auto refs = sel.selectedRefs();
	ImGui::TextWrapped("Shift+click 2+ paths on the artboard or Layers.");
	ImGui::Text("Selected: %zu", refs.size());
	const bool can = refs.size() >= 2;

	auto& flatten = m_doc->meta().flattenTolMm;
	if (DragFloatExpr("Flatten", &flatten, 0.005f, 0.001f, 5.f, "%.3f mm")) {
		m_doc->markPathsGpuDirty();
		m_doc->setDirty(true);
		m_doc->bumpToolpathPreviewEpoch();
	}
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("How far a chord may stray from a curve (mm).\n"
						  "Pathfinder bakes this into the result paths.");
	}

	auto run = [&](pathEdit::PathBooleanOp op, const char* label) {
		if (!can) {
			return;
		}
		auto body = [&] {
			const int primary = sel.layerIndex >= 0 ? sel.layerIndex : refs.front().layerIndex;
			auto* dst = bagOf(primary);
			if (!dst) {
				m_status = "No paths on layer";
				return;
			}

			std::vector<int> opIndices;
			std::vector<ecs::PathSelRef> foreign;
			const int pathCountBeforeCopy = static_cast<int>(dst->paths.size());
			for (const auto& r : refs) {
				if (!r.valid()) {
					continue;
				}
				if (r.layerIndex == primary) {
					opIndices.push_back(r.pathIndex);
					continue;
				}
				const auto* src = bagOf(r.layerIndex);
				if (!src || r.pathIndex >= static_cast<int>(src->paths.size())) {
					m_status = "Stale selection";
					return;
				}
				foreign.push_back(r);
				opIndices.push_back(copyPathEntry(*src, static_cast<size_t>(r.pathIndex), *dst));
			}
			if (opIndices.size() < 2) {
				while (static_cast<int>(dst->paths.size()) > pathCountBeforeCopy) {
					pathEdit::deletePath(*dst, static_cast<int>(dst->paths.size()) - 1);
				}
				m_status = "Select 2+ paths";
				return;
			}

			if (!pathEdit::applyPathBoolean(*dst, opIndices, op, m_doc->flattenTolMm())) {
				while (static_cast<int>(dst->paths.size()) > pathCountBeforeCopy) {
					pathEdit::deletePath(*dst, static_cast<int>(dst->paths.size()) - 1);
				}
				m_status = "Failed";
				return;
			}
			std::sort(foreign.begin(), foreign.end(),
					  [](const ecs::PathSelRef& a, const ecs::PathSelRef& b) {
						  return a.layerIndex != b.layerIndex ? a.layerIndex > b.layerIndex
															  : a.pathIndex > b.pathIndex;
					  });
			for (const auto& r : foreign) {
				if (auto* src = bagOf(r.layerIndex)) {
					pathEdit::deletePath(*src, r.pathIndex);
				}
			}
			sel.clearPaths();
			const int last = static_cast<int>(dst->paths.size()) - 1;
			if (last >= 0) {
				sel.selectOnly(primary, last);
			}
			m_doc->setDirty(true);
			m_status = label;
		};

		if (m_mutate) {
			m_mutate(label, body);
		} else {
			body();
		}
	};

	if (!can) {
		ImGui::BeginDisabled();
	}

	ImGui::TextDisabled("Shape Modes");
	if (ImGui::Button("Unite", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Unite, "Unite");
	}
	if (ImGui::Button("Minus Front", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::MinusFront, "Minus Front");
	}
	if (ImGui::Button("Minus Back", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::MinusBack, "Minus Back");
	}
	if (ImGui::Button("Intersect", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Intersect, "Intersect");
	}
	if (ImGui::Button("Exclude", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Exclude, "Exclude");
	}

	ImGui::Spacing();
	ImGui::TextDisabled("Pathfinders");
	if (ImGui::Button("Divide", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Divide, "Divide");
	}
	if (ImGui::Button("Trim", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Trim, "Trim");
	}
	if (ImGui::Button("Merge", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Merge, "Merge");
	}
	if (ImGui::Button("Crop", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Crop, "Crop");
	}
	if (ImGui::Button("Outline", ImVec2(-1, 0))) {
		run(pathEdit::PathBooleanOp::Outline, "Outline");
	}

	if (!can) {
		ImGui::EndDisabled();
	}

	ImGui::Spacing();
	ImGui::TextDisabled("Offset");
	const bool canOffset = !refs.empty() && m_offsetPath;
	if (!canOffset) {
		ImGui::BeginDisabled();
	}
	if (ImGui::Button("Offset Path...", ImVec2(-1, 0)) && m_offsetPath) {
		m_offsetPath();
	}
	if (!canOffset) {
		ImGui::EndDisabled();
	}

	ImGui::Spacing();
	ImGui::TextDisabled("Join & Promote");
	DragFloatExpr("Join Tol", &m_joinTolMm, 0.005f, 0.001f, 5.f, "%.3f mm");
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("Maximum gap between open endpoints to stitch together (mm).");
	}
	bool hasAnyPaths = !refs.empty();
	if (!hasAnyPaths) {
		for (size_t li = 0; li < layers.size(); ++li) {
			auto e = layers[li];
			if (m_doc->ecs().hasComponent<ecs::CPlotLayer>(e)) {
				const auto& layer = m_doc->ecs().getComponent<ecs::CPlotLayer>(e);
				if (!layer.visible || layer.locked) {
					continue;
				}
			}
			if (auto* bag = bagOf(static_cast<int>(li)); bag && !bag->paths.empty()) {
				hasAnyPaths = true;
				break;
			}
		}
	}
	if (!hasAnyPaths) {
		ImGui::BeginDisabled();
	}
	if (ImGui::Button("Join + Promote", ImVec2(-1, 0))) {
		auto body = [&] {
			std::vector<std::pair<int, std::vector<int>>> targets;
			const bool scopedToSelection = !refs.empty();
			if (scopedToSelection) {
				for (const auto& r : refs) {
					if (!r.valid()) {
						continue;
					}
					auto it = std::find_if(targets.begin(), targets.end(), [&](const auto& row) {
						return row.first == r.layerIndex;
					});
					if (it == targets.end()) {
						targets.push_back({r.layerIndex, {r.pathIndex}});
					} else {
						it->second.push_back(r.pathIndex);
					}
				}
			} else {
				for (int li = 0; li < static_cast<int>(layers.size()); ++li) {
					auto e = layers[static_cast<size_t>(li)];
					if (m_doc->ecs().hasComponent<ecs::CPlotLayer>(e)) {
						const auto& layer = m_doc->ecs().getComponent<ecs::CPlotLayer>(e);
						if (!layer.visible || layer.locked) {
							continue;
						}
					}
					if (auto* bag = bagOf(li); bag && !bag->paths.empty()) {
						targets.push_back({li, {}});
					}
				}
			}

			pathEdit::CurveFitOptions fitOpts;
			fitOpts.tolMm = std::clamp(m_fitTolMm, 0.005f, 5.f);
			fitOpts.cornerAngleDeg = 35.f;
			fitOpts.preferArcs = true;
			fitOpts.refitExistingCurves = false;
			const float joinTol = std::clamp(m_joinTolMm, 0.001f, 5.f);

			auto countCurves = [](const ecs::CPath& p) {
				int n = 0;
				for (const auto& c : p.commands) {
					if (c.type == ecs::CPath::Cmd::ArcTo || c.type == ecs::CPath::Cmd::CubicTo ||
						c.type == ecs::CPath::Cmd::QuadTo) {
						++n;
					}
				}
				return n;
			};

			int totalJoined = 0;
			int totalClosed = 0;
			int totalPromoted = 0;
			std::vector<ecs::PathSelRef> nextSelection;

			for (auto& [li, indices] : targets) {
				auto* bag = bagOf(li);
				if (!bag) {
					continue;
				}
				const auto joined = pathEdit::joinConnectedPaths(*bag, indices, joinTol);
				totalJoined += joined.joinedCount;
				totalClosed += joined.closedCount;
				for (int pi : joined.survivingIndices) {
					if (pi < 0 || pi >= static_cast<int>(bag->paths.size())) {
						continue;
					}
					auto& p = bag->paths[static_cast<size_t>(pi)];
					const int curvesBefore = countCurves(p);
					const size_t cmdsBefore = p.commands.size();
					ecs::CPath fitted = pathEdit::fitPathToCurves(p, fitOpts);
					const int curvesAfter = countCurves(fitted);
					if (fitted.commands.size() >= 2 &&
						(curvesAfter > curvesBefore || fitted.commands.size() < cmdsBefore)) {
						p = std::move(fitted);
						++totalPromoted;
					}
					if (scopedToSelection) {
						nextSelection.push_back({li, pi});
					}
				}
			}

			if (totalJoined > 0 || totalClosed > 0 || totalPromoted > 0) {
				if (scopedToSelection) {
					sel.clearPaths();
					if (!nextSelection.empty()) {
						sel.selectOnly(nextSelection.front().layerIndex,
									   nextSelection.front().pathIndex);
						for (size_t i = 1; i < nextSelection.size(); ++i) {
							sel.togglePath(nextSelection[i].layerIndex, nextSelection[i].pathIndex);
						}
					}
				}
				sel.commandIndex = -1;
				sel.part = ecs::PathEditPart::None;
				m_doc->markPathsGpuDirty();
				m_doc->markFillsDirty();
				m_doc->setDirty(true);
				m_doc->bumpToolpathPreviewEpoch();
				m_status = "Joined " + std::to_string(totalJoined) + ", closed " +
						   std::to_string(totalClosed) + ", promoted " +
						   std::to_string(totalPromoted);
			} else {
				m_status = "Nothing to join or promote";
			}
		};
		if (m_mutate) {
			m_mutate("Join + Promote", body);
		} else {
			body();
		}
	}
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("Stitch connected open paths within Join Tol, then promote\n"
						  "faceted circles and arcs to curves (undoable).\n"
						  "Runs on selected paths, or all visible layers if none selected.");
	}
	if (!hasAnyPaths) {
		ImGui::EndDisabled();
	}

	ImGui::Spacing();
	ImGui::TextDisabled("Curves");
	DragFloatExpr("Fit Tol", &m_fitTolMm, 0.005f, 0.005f, 5.f, "%.3f mm");
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("Allowed deviation from the original polyline (mm).\n"
						  "Larger values collapse more vertices into fewer curves.");
	}
	ImGui::Checkbox("Prefer circular arcs", &m_fitPreferArcs);
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("Emit exact circular ArcTo where a span matches a circle;\n"
						  "otherwise fit editable cubic Bezier curves.");
	}
	ImGui::Checkbox("Refit existing curves", &m_fitRefitCurves);
	if (ImGui::IsItemHovered()) {
		ImGui::SetTooltip("When off, only dense LineTo runs are fitted.\n"
						  "When on, existing curves are also simplified to Fit Tol.");
	}
	const bool canFit = !refs.empty();
	if (!canFit) {
		ImGui::BeginDisabled();
	}
	if (ImGui::Button("Fit Curves", ImVec2(-1, 0))) {
		auto body = [&] {
			pathEdit::CurveFitOptions opts;
			opts.tolMm = std::clamp(m_fitTolMm, 0.005f, 5.f);
			opts.cornerAngleDeg = 35.f;
			opts.preferArcs = m_fitPreferArcs;
			opts.refitExistingCurves = m_fitRefitCurves;

			size_t cmdsBefore = 0;
			size_t cmdsAfter = 0;
			int changed = 0;
			for (const auto& r : refs) {
				if (!r.valid()) {
					continue;
				}
				auto* bag = bagOf(r.layerIndex);
				if (!bag || r.pathIndex >= static_cast<int>(bag->paths.size())) {
					continue;
				}
				auto& p = bag->paths[static_cast<size_t>(r.pathIndex)];
				cmdsBefore += p.commands.size();
				ecs::CPath fitted = pathEdit::fitPathToCurves(p, opts);
				if (fitted.commands.size() >= 2) {
					p = std::move(fitted);
					++changed;
				}
				cmdsAfter += p.commands.size();
			}
			if (changed > 0) {
				sel.commandIndex = -1;
				sel.part = ecs::PathEditPart::None;
				m_doc->markPathsGpuDirty();
				m_doc->setDirty(true);
				m_doc->bumpToolpathPreviewEpoch();
				m_status = "Fit Curves (" + std::to_string(cmdsBefore) + " -> " +
						   std::to_string(cmdsAfter) + " cmds)";
			} else {
				m_status = "Nothing fitted";
			}
		};
		if (m_mutate) {
			m_mutate("Fit Curves", body);
		} else {
			body();
		}
	}
	if (!canFit) {
		ImGui::EndDisabled();
	}
	if (!m_status.empty()) {
		ImGui::Separator();
		ImGui::TextUnformatted(m_status.c_str());
	}
}

} // namespace rigkit
