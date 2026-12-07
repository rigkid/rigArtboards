#pragma once

#include <functional>
#include <string>
#include "ImGuiPanel.h"

namespace rigkit {

class VectorDoc;

/**
 * @brief Shared Pathfinder (Shape Modes + Pathfinders) over VectorDoc selection.
 * @details Shells wire VectorDoc + an optional undo mutate hook. Multi-layer
 * selections copy foreign paths onto the primary layer before the boolean.
 */
class PathfinderPanel : public ImGuiPanel {
  public:
	explicit PathfinderPanel(const std::string& title = "Pathfinder###artboards.pathfinder");

	void setVectorDoc(VectorDoc* doc) { m_doc = doc; }

	/**
	 * @brief Optional undo wrapper: label + body. When unset, body runs bare.
	 * @details Svg shell: mutateDocGeometry. Plotter: dirty + optional snapshot.
	 */
	void setMutateHook(std::function<void(const char* label, std::function<void()> body)> hook) {
		m_mutate = std::move(hook);
	}

	/** @brief Opens the host Offset Path dialog (live preview lives on the artboard). */
	void setOffsetPathHook(std::function<void()> hook) { m_offsetPath = std::move(hook); }

  protected:
	void renderContents() override;

  private:
	VectorDoc* m_doc = nullptr;
	std::function<void(const char*, std::function<void()>)> m_mutate;
	std::function<void()> m_offsetPath;
	float m_joinTolMm = 0.02f;
	float m_fitTolMm = 0.1f;
	bool m_fitPreferArcs = false;
	bool m_fitRefitCurves = false;
	std::string m_status;
};

} // namespace rigkit
