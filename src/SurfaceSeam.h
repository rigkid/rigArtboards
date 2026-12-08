#pragma once

#include <entt/entt.hpp>
#include <functional>
#include <glm/glm.hpp>
#if defined(RIGARTBOARDS_HAS_IMGUI)
#include <imgui.h>
#endif
#include <vector>

#include "CPaths.h"
#include "Canvas2D.h"

namespace rigkit {
namespace artboards {

/** @brief Hit priority for shell-registered pickables (higher wins earlier). */
enum class PickPriority : int {
	Empty = 0,
	Artboard = 10,
	Path = 20,
	Shell = 30,
	Handle = 40
};

struct SurfacePickable {
	PickPriority priority = PickPriority::Shell;
	entt::entity entity = entt::null;
	glm::vec2 minMm{0.f};
	glm::vec2 maxMm{0.f};
	const char* label = "";
};

struct SurfaceMap {
	CanvasMap2D canvas;

	bool valid() const { return canvas.scale > 0.f; }
	float scale() const { return canvas.scale; }

	ImVec2 toScreen(const glm::vec2& mm) const { return canvas.toScreen(mm); }
	glm::vec2 toMm(const ImVec2& screen) const { return canvas.toContent(screen); }
};

/** @brief Shell applies path transforms; owns undo. */
using ApplyPathFn = std::function<bool(ecs::CPaths& bag, int pathIndex)>;

struct SurfaceApply {
	/** @brief Called once per selected path; shell records undo around the gesture. */
	std::function<void(const ApplyPathFn&)> applyToSelection;
};

using OverlayFn = std::function<void(ImDrawList* dl, const SurfaceMap& map)>;

struct SurfaceSeam {
	std::vector<SurfacePickable> pickables;
	OverlayFn beforeContent;
	OverlayFn afterContent;
	SurfaceApply apply;
};

} // namespace artboards
} // namespace rigkit
