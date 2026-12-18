#pragma once

#include "layout/layout.h"

namespace umbriel {

  // Shared by native navigation feedback and IPC. Internal columns in other layouts have no stable user-facing order.
  struct ColumnPosition {
    int index = -1;
    int count = 0;
  };

  // Accept the result of Layout::columnOf so callers inspecting tab membership need only one lookup.
  inline ColumnPosition columnPosition(const Layout& layout, int column) {
    if (column < 0 || (layout.mode() != LayoutMode::Scrolling && layout.mode() != LayoutMode::Deck)) {
      return {};
    }
    return {column, static_cast<int>(layout.columns().size())};
  }

} // namespace umbriel
