#pragma once

#include "layout/scrolling.h"

#include <algorithm>

extern "C" {
#include <wlr/util/box.h>
}

namespace umbriel {

  // Share scrolling's ordered columns, swaps and snapshots, but not its viewport or row editing.
  // Workspace::scrollingLayout() deliberately excludes Deck so gestures cannot pan between cards.
  class DeckLayout final : public ScrollingLayout {
  public:
    LayoutMode mode() const override { return LayoutMode::Deck; }

    int activeColumn() const { return columnOf(m_active); }

    void select(const View* view) {
      if (columnOf(view) >= 0) {
        m_active = view;
      }
    }

    void removeView(View* view) override {
      const int index = columnOf(view);
      ScrollingLayout::removeView(view);
      if (view == m_active && index >= 0) {
        m_active = columns().empty()
            ? nullptr
            : columns()[std::min(static_cast<size_t>(index), columns().size() - 1)].views.front();
      }
      if (view == maximizedView()) {
        setMaximizedView(nullptr);
      }
    }

    void insertViewIntoColumn(View* view, int column, int row) override {
      insertView(view, column + (row > 0 ? 1 : 0));
    }

    void arrange(const wlr_box& usable) override {
      m_area = contentArea(usable);
      if (m_active == nullptr && !columns().empty()) {
        m_active = columns().front().views.front();
      }
    }

    // Use an entire output as the step, not just the usable width: panels and struts must not expose a neighbor.
    void setOutputWidth(int width) { m_outputWidth = width; }
    int offset(const View* view) const {
      return (columnOf(view) - columnOf(m_active)) * std::max(m_outputWidth, m_area.width);
    }

    wlr_box targetBox(const View* view) const override {
      if (columnOf(view) < 0) {
        return {};
      }
      wlr_box box = m_area;
      box.x += offset(view);
      return box;
    }

    InitialSize
    initialSize(const wlr_box& usable, bool, std::optional<double>, std::optional<int>, const View*) const override {
      const wlr_box area = contentArea(usable);
      return {.width = area.width, .height = area.height};
    }

    TabbedContainers* tabbedContainers() override { return nullptr; }
    bool consume(View*, int) override { return false; }
    bool consumeFrom(View*, int) override { return false; }
    bool expel(View*, int) override { return false; }
    bool moveViewVertical(View*, int) override { return false; }
    bool cycleWidth(int, int) override { return false; }
    bool toggleFullWidth(int column) override { return toggleMaximizedColumn(column); }
    bool isFullWidth(int column) const override { return isMaximizedColumn(column); }
    void clearFullWidthState(int column) override { clearMaximizedColumn(column); }
    double maxExtentFraction() const override { return 1.0; }
    bool setWidthFraction(int, double) override { return false; }
    bool setHeightFraction(View*, double) override { return false; }
    uint32_t resizeEdgesAt(const View*, double, double) const override { return 0; }
    uint32_t sanitizeResizeEdges(const View*, uint32_t) const override { return 0; }
    uint32_t sanitizeEdgeDragEdges(const View*, uint32_t) const override { return 0; }
    std::unique_ptr<ResizeGrab> beginResize(View*, uint32_t, const wlr_box&) override { return nullptr; }

  private:
    const View* m_active = nullptr;
    wlr_box m_area{};
    int m_outputWidth = 0;
  };

} // namespace umbriel
