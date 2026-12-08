#include "AlignPanel.h"

#include "CArtboard.h"
#include "CDocToMachine.h"
#include "CImages.h"
#include "CPathEditSelection.h"
#include "CStampPreview.h"
#include "CWorkingRaster.h"
#include "DocRevision.h"
#include "PathAlignOps.h"
#include "SelectionBounds.h"
#include "VectorDoc.h"
#include "Workzone.h"

#include <algorithm>
#include <cmath>
#if defined(RIGARTBOARDS_HAS_IMGUI)
#include <imgui.h>
#endif

namespace rigkit {
namespace {

bool resolveWorkzoneFrameDoc(VectorDoc& doc, const std::string& zoneId,
							 pathEdit::AlignFrame& out) {
	if (zoneId.empty()) {
		return false;
	}
	auto& ecs = doc.ecs();
	const entt::entity ze = plot::findZoneById(ecs, zoneId);
	if (ze == entt::null || !ecs.hasComponent<ecs::CArtboard>(ze)) {
		return false;
	}
	const auto& board = ecs.getComponent<ecs::CArtboard>(ze);
	ecs::CDocToMachine xform;
	const entt::entity de = doc.docEntity();
	if (de != entt::null && ecs.hasComponent<ecs::CDocToMachine>(de)) {
		xform = ecs.getComponent<ecs::CDocToMachine>(de);
	}
	const glm::vec2 d0 = xform.machineToDocument(board.pos);
	const glm::vec2 d1 = xform.machineToDocument(board.pos + board.size);
	out.minX = std::min(d0.x, d1.x);
	out.minY = std::min(d0.y, d1.y);
	out.maxX = std::max(d0.x, d1.x);
	out.maxY = std::max(d0.y, d1.y);
	return true;
}

bool alignSelectedImage(VectorDoc& doc, int layerIndex, int imageIndex, pathEdit::PathAlignOp op,
						const pathEdit::AlignFrame& frame) {
	auto& ecs = doc.ecs();
	const auto layers = doc.layerEntities();
	if (layerIndex < 0 || layerIndex >= static_cast<int>(layers.size()) || imageIndex < 0) {
		return false;
	}
	const entt::entity le = layers[static_cast<size_t>(layerIndex)];
	if (!ecs.hasComponent<ecs::CImages>(le)) {
		return false;
	}
	auto& images = ecs.getComponent<ecs::CImages>(le);
	if (imageIndex >= static_cast<int>(images.items.size())) {
		return false;
	}
	auto& item = images.items[static_cast<size_t>(imageIndex)];
	const float minX = item.pos.x;
	const float minY = item.pos.y;
	const float maxX = item.pos.x + item.size.x;
	const float maxY = item.pos.y + item.size.y;

	glm::vec2 delta{0.f, 0.f};
	switch (op) {
	case pathEdit::PathAlignOp::Left:
		delta.x = frame.minX - minX;
		break;
	case pathEdit::PathAlignOp::HCenter:
		delta.x = 0.5f * (frame.minX + frame.maxX) - 0.5f * (minX + maxX);
		break;
	case pathEdit::PathAlignOp::Right:
		delta.x = frame.maxX - maxX;
		break;
	case pathEdit::PathAlignOp::Bottom:
		delta.y = frame.minY - minY;
		break;
	case pathEdit::PathAlignOp::VCenter:
		delta.y = 0.5f * (frame.minY + frame.maxY) - 0.5f * (minY + maxY);
		break;
	case pathEdit::PathAlignOp::Top:
		delta.y = frame.maxY - maxY;
		break;
	default:
		return false;
	}
	if (std::abs(delta.x) < 1e-4f && std::abs(delta.y) < 1e-4f) {
		return false;
	}
	item.pos += delta;
	if (imageIndex == 0 && ecs.hasComponent<ecs::CWorkingRaster>(le)) {
		auto& r = ecs.getComponent<ecs::CWorkingRaster>(le);
		r.drawX = item.pos.x;
		r.drawY = item.pos.y;
		r.drawW = item.size.x;
		r.drawH = item.size.y;
		++r.revision;
	}
	if (imageIndex == 0 && ecs.hasComponent<ecs::CStampPreview>(le)) {
		auto& p = ecs.getComponent<ecs::CStampPreview>(le);
		p.drawX += delta.x;
		p.drawY += delta.y;
	}
	doc.bumpViewEpoch();
	doc.bumpToolpathPreviewEpoch();
	plot::markPlotJobStale(doc.ecs());
	return true;
}

} // namespace

AlignPanel::AlignPanel(const std::string& title) : ImGuiPanel(title) {
	setCategory("Artboards");
}

void AlignPanel::renderContents() {
	if (!m_doc) {
		ImGui::TextUnformatted("No VectorDoc");
		return;
	}

	auto& ecs = m_doc->ecs();
	auto& sel = m_doc->pathEdit();
	const auto refs = sel.selectedRefs();
	const auto layers = m_doc->layerEntities();

	bool hasImageSel = false;
	std::string imgZoneId;
	if (sel.imageIndex >= 0 && sel.layerIndex >= 0 &&
		sel.layerIndex < static_cast<int>(layers.size())) {
		const entt::entity le = layers[static_cast<size_t>(sel.layerIndex)];
		if (ecs.hasComponent<ecs::CImages>(le)) {
			const auto& items = ecs.getComponent<ecs::CImages>(le).items;
			if (sel.imageIndex < static_cast<int>(items.size())) {
				hasImageSel = true;
				imgZoneId = items[static_cast<size_t>(sel.imageIndex)].zoneId;
			}
		}
	}

	if (hasImageSel && refs.empty()) {
		ImGui::TextUnformatted("Selected: 1 image");
	} else {
		ImGui::Text("Selected: %zu", refs.size());
	}
	const bool canAlign = !refs.empty() || hasImageSel;
	const bool canDistribute = refs.size() >= 3;

	int target = static_cast<int>(m_target);
	if (hasImageSel && refs.empty()) {
		// One image has no multi-selection frame - align it to its zone or Page.
		target = static_cast<int>(Target::Artboard);
	}
	ImGui::RadioButton("Selection", &target, static_cast<int>(Target::Selection));
	ImGui::SameLine();
	const std::string boardLabel =
		(hasImageSel && !imgZoneId.empty()) ? ("Zone (" + imgZoneId + ")") : "Artboard";
	ImGui::RadioButton(boardLabel.c_str(), &target, static_cast<int>(Target::Artboard));
	m_target = static_cast<Target>(target);

	pathEdit::AlignFrame frame;
	if (m_target == Target::Selection && !refs.empty()) {
		const auto b = artboards::selectionBounds(m_doc->ecs(), layers, sel);
		if (b.valid) {
			frame = {b.minX, b.minY, b.maxX, b.maxY};
		} else {
			ImGui::TextDisabled("Select paths to define the frame.");
		}
	} else if (hasImageSel && !imgZoneId.empty() &&
			   resolveWorkzoneFrameDoc(*m_doc, imgZoneId, frame)) {
		// Frame resolved to the image's assigned workzone in document mm.
	} else {
		// The artboard is the document page (CPage). CArtboard entities are
		// machine workzones in machine space - never an align target here.
		const auto paper = m_doc->pageSize();
		frame = {0.f, 0.f, paper.x > 1.f ? paper.x : 210.f, paper.y > 1.f ? paper.y : 297.f};
	}

	auto run = [&](pathEdit::PathAlignOp op, const char* label, bool enabled) {
		if (!enabled) {
			return;
		}
		auto body = [&] {
			bool changed = false;
			if (!refs.empty()) {
				changed = pathEdit::applyPathAlignRefs(m_doc->ecs(), layers, refs, op, frame);
			} else if (hasImageSel) {
				changed = alignSelectedImage(*m_doc, sel.layerIndex, sel.imageIndex, op, frame);
			}
			if (changed) {
				m_doc->setDirty(true);
				m_status = label;
			} else {
				m_status = "No change";
			}
		};
		if (m_mutate) {
			m_mutate(label, body);
		} else {
			body();
		}
	};

	ImGui::Separator();
	ImGui::TextDisabled("Align");
	if (!canAlign) {
		ImGui::BeginDisabled();
	}
	if (ImGui::Button("Left", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::Left, "Align Left", true);
	}
	if (ImGui::Button("H Center", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::HCenter, "Align H Center", true);
	}
	if (ImGui::Button("Right", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::Right, "Align Right", true);
	}
	if (ImGui::Button("Top", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::Top, "Align Top", true);
	}
	if (ImGui::Button("V Center", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::VCenter, "Align V Center", true);
	}
	if (ImGui::Button("Bottom", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::Bottom, "Align Bottom", true);
	}
	if (!canAlign) {
		ImGui::EndDisabled();
	}

	ImGui::Spacing();
	ImGui::TextDisabled("Distribute");
	if (!canDistribute) {
		ImGui::BeginDisabled();
	}
	if (ImGui::Button("Distribute H", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::DistributeH, "Distribute H", true);
	}
	if (ImGui::Button("Distribute V", ImVec2(-1, 0))) {
		run(pathEdit::PathAlignOp::DistributeV, "Distribute V", true);
	}
	if (!canDistribute) {
		ImGui::EndDisabled();
	}

	if (!m_status.empty()) {
		ImGui::Separator();
		ImGui::TextUnformatted(m_status.c_str());
	}
}

} // namespace rigkit
