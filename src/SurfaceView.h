#pragma once

#include <glm/glm.hpp>
#include <imgui.h>
#include <vector>

#include "CArtboard.h"
#include "CBedView.h"

namespace rigkit {
namespace artboards {

struct FitRectMm {
	float minX = 0.f;
	float minY = 0.f;
	float maxX = 210.f;
	float maxY = 297.f;
};

/**
 * @brief One-frame result from `SurfaceView::handleNavigation`.
 * @details Use `blocksLeftClick()` to guard LMB canvas tools so mouseless pan
 * chords (Ctrl+LMB or Space+LMB) pan the surface instead of starting a click.
 */
struct SurfaceNavState {
	bool panning = false;	   ///< True while MMB / Ctrl+LMB / Space+LMB pan is dragging.
	bool panChordHeld = false; ///< True while Ctrl or Space pan chord is held (when allowed).
	bool navigated = false;	   ///< True when pan or zoom modified the view this frame.

	bool blocksLeftClick() const { return panning || panChordHeld; }
};

/**
 * @brief Pan / zoom-under-cursor / fit over `CBedView`.
 * @details Call `handleNavigation` (or `handleWheel`) before any code that
 * writes scale, so `pxToMm` still reads the old scale (fixes zoom-to-origin).
 */
struct SurfaceView {
	float minScale = 0.05f;
	float maxScale = 40.f;
	float wheelFactor = 1.1f;

	/** @brief Zoom keeping @p localPx (canvas-local) fixed in mm. */
	void handleWheel(ecs::CBedView& view, const glm::vec2& localPx, float wheel) const;

	/** @brief Multiply scale by @p factor, keeping @p localPx fixed in mm. */
	void handleZoom(ecs::CBedView& view, const glm::vec2& localPx, float factor) const;

	/** @brief Pan by screen-pixel delta. */
	void handlePan(ecs::CBedView& view, const glm::vec2& deltaPx) const;

	/**
	 * @brief Standard 2D navigation over an `InvisibleButton` canvas:
	 * wheel zoom, horizontal-wheel pan, keyboard `+`/`-` zoom, and pan via
	 * MMB, Ctrl+LMB, or Space+LMB (works without a mouse or middle button).
	 * @param allowLeftPan Set false while an existing tool/gizmo drag owns LMB.
	 * @param allowKeys Set false during inline canvas text editing.
	 */
	SurfaceNavState handleNavigation(ecs::CBedView& view, const ImVec2& canvasPos, bool hovered,
									 bool active, bool allowLeftPan = true,
									 bool allowKeys = true) const;

	/** @brief Fit @p world mm rect into @p canvasSize with margin. */
	void fit(ecs::CBedView& view, const ImVec2& canvasSize, const FitRectMm& world,
			 float marginPx = 24.f) const;

	/** @brief Draw filled/stroked artboard rects (page + fixtures). */
	void drawArtboards(ImDrawList* dl, const ImVec2& canvasPos, const ecs::CBedView& view,
					   const std::vector<const ecs::CArtboard*>& boards,
					   bool fillPage = true) const;

	/**
	 * @brief Background-pass grid in document mm (axis-aligned rect).
	 * @details Caller converts machine-space zones via machineToDocument first.
	 */
	void drawGrid(ImDrawList* dl, const ImVec2& canvasPos, const ecs::CBedView& view,
				  const FitRectMm& rectMm, float stepMm, ImU32 col) const;
};

} // namespace artboards
} // namespace rigkit
