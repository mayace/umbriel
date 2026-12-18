#include "osd/navigation_handle.h"

#include "config/config.h"
#include "input/cursor.h"
#include "input/seat.h"
#include "layer/layer_surface.h"
#include "layout/column_position.h"
#include "output/output.h"
#include "overview/overview.h"
#include "scene/cairo_buffer.h"
#include "server/overlays.h"
#include "server/server.h"
#include "wlr.h"
#include "workspace/scratchpad.h"
#include "workspace/workspace.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace umbriel {
  namespace {
    constexpr int width = 96;
    constexpr int gapHeight = 8;
    constexpr int expandedHeight = 24;

    // Only the bottom gap accepts input, even while the hover label extends above it.
    wlr_box handleBox(const Output& output) {
      const auto area = output.usableArea();
      return {area.x + (area.width - width) / 2, area.y + area.height - gapHeight, width, gapHeight};
    }

    // Rendering and input must agree, even between a layout change and the next output frame.
    Workspace* eligibleWorkspace(Server& server, Output& output, ColumnPosition& position) {
      if (!config().appearance.navigationHandle
          || !output.wlr()->enabled
          || server.sessionLocked()
          || server.overlays().modalVisible()
          || (server.overview() && server.overview()->active())
          || (server.scratchpadManager() && server.scratchpadManager()->modalOn(&output))
          || output.workspaceGroup() == nullptr
          || output.fullscreenAboveTopLayer()) {
        return nullptr;
      }
      Workspace* workspace = output.workspaceGroup()->active();
      const auto area = output.usableArea();
      if (!workspace
          || !workspace->focusedView()
          || workspace->layoutConfig().gap < gapHeight
          || area.width < width
          || area.height < expandedHeight) {
        return nullptr;
      }
      const auto& layout = workspace->layout();
      position = columnPosition(layout, layout.columnOf(workspace->focusedView()));
      return position.count > 1 ? workspace : nullptr;
    }

    // A fixed-width track keeps large workspaces readable without growing the input region.
    wlr_buffer* drawHandle(ColumnPosition position, int scale, bool hovered) {
      const int height = hovered ? expandedHeight : gapHeight;
      auto* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width * scale, height * scale);
      cairo_t* cr = cairo_create(surface);
      cairo_scale(cr, scale, scale);
      cairo_set_source_rgba(cr, 0.07, 0.08, 0.1, 0.88);
      cairo_paint(cr);
      cairo_set_source_rgb(cr, 0.95, 0.95, 0.98);
      if (hovered) {
        const auto label = std::format("{} / {}", position.index + 1, position.count);
        cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 12);
        cairo_text_extents_t extents{};
        cairo_text_extents(cr, label.c_str(), &extents);
        cairo_move_to(cr, (width - extents.x_advance) / 2, 13);
        cairo_show_text(cr, label.c_str());
      }
      const double thumb = std::max(6.0, static_cast<double>(width) / position.count);
      const double x = (width - thumb) * position.index / (position.count - 1);
      cairo_rectangle(cr, x, height - 6, thumb, 4);
      cairo_fill(cr);
      cairo_destroy(cr);
      return createCairoBuffer(surface);
    }
  } // namespace

  void NavigationHandle::sync(Server& server, Output& output) {
    if (!m_buffer && !config().appearance.navigationHandle) {
      return;
    }
    ColumnPosition position;
    Workspace* workspace = eligibleWorkspace(server, output, position);
    if (!workspace) {
      if (m_buffer != nullptr) {
        wlr_scene_node_destroy(&m_buffer->node);
        m_buffer = nullptr;
      }
      m_hovered = false;
      m_notches = 0;
      return;
    }
    const auto box = handleBox(output);
    const auto origin = output.layoutBox();
    const int scale = std::max(1, static_cast<int>(std::ceil(output.wlr()->scale)));
    const bool hovered = target(server) == workspace;
    if (m_buffer == nullptr
        || m_index != position.index
        || m_count != position.count
        || m_hovered != hovered
        || m_scale != scale) {
      auto* pixels = drawHandle(position, scale, hovered);
      if (!pixels) {
        return;
      }
      if (m_buffer == nullptr) {
        m_buffer = wlr_scene_buffer_create(output.layerPopupTree(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY), pixels);
      } else {
        wlr_scene_buffer_set_buffer(m_buffer, pixels);
      }
      wlr_buffer_drop(pixels);
      if (!m_buffer) {
        return;
      }
      m_buffer->point_accepts_input = [](wlr_scene_buffer*, double*, double*) { return false; };
      m_index = position.index;
      m_count = position.count;
      m_hovered = hovered;
      m_scale = scale;
      if (!hovered) {
        m_notches = 0;
      }
      wlr_scene_buffer_set_dest_size(m_buffer, width, hovered ? expandedHeight : gapHeight);
    }
    wlr_scene_node_set_position(
        &m_buffer->node, box.x - origin.x, box.y - origin.y - (hovered ? expandedHeight - gapHeight : 0)
    );
  }

  Workspace* NavigationHandle::target(Server& server) {
    if (!config().appearance.navigationHandle || !server.cursor()) {
      return nullptr;
    }
    const auto* cursor = server.cursor()->wlr();
    Output* output = server.outputFromWlr(wlr_output_layout_output_at(server.outputLayout(), cursor->x, cursor->y));
    if (!output || !output->navigationHandle().m_buffer) {
      return nullptr;
    }
    const auto box = handleBox(*output);
    if (!wlr_box_contains_point(&box, cursor->x, cursor->y)
        || !server.cursor()->canCaptureInput()
        || wlr_seat_pointer_has_grab(server.seat()->wlr())
        || server.exclusiveKeyboardLayer()) {
      return nullptr;
    }
    ColumnPosition position;
    Workspace* workspace = eligibleWorkspace(server, *output, position);
    if (!workspace) {
      return nullptr;
    }
    // A float or shell popup can cover the gap. Do not steal its input.
    double sx = 0;
    double sy = 0;
    wlr_surface* surface = nullptr;
    LayerSurface* layer = nullptr;
    if (server.viewAt(cursor->x, cursor->y, &surface, &sx, &sy, &layer)
        || (layer && layer->layerSurface()->current.layer != ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND)) {
      return nullptr;
    }
    return workspace;
  }

  // Only pointer crossings need a repaint on an otherwise idle output.
  void NavigationHandle::updateHover(Server& server) {
    Workspace* workspace = target(server);
    for (const auto& output : server.outputs()) {
      auto& handle = output->navigationHandle();
      if (handle.m_hovered != (workspace && workspace->group()->output() == output.get())) {
        handle.sync(server, *output);
      }
    }
  }

  // Accumulate fractional wheel notches locally. Stop at strip boundaries instead of crossing outputs.
  bool NavigationHandle::scroll(Server& server, double notches) {
    Workspace* workspace = target(server);
    if (!workspace) {
      return false;
    }
    auto& accumulated = workspace->group()->output()->navigationHandle().m_notches;
    accumulated += notches;
    while (std::abs(accumulated) >= 1.0) {
      const int direction = accumulated < 0 ? -1 : 1;
      accumulated -= direction;
      View* next =
          workspace->scrollingVertical() ? workspace->focusVertical(direction) : workspace->focusAdjacent(direction);
      if (!next) {
        accumulated = 0;
        break;
      }
      server.focusView(next, FocusReason::PointerPress);
    }
    return true;
  }

  // Reuse the workspace's existing selector rather than building another window list.
  bool NavigationHandle::click(Server& server) {
    Workspace* workspace = target(server);
    if (!workspace || !server.overview()) {
      return false;
    }
    server.refocusExplicit(workspace->group()->output());
    server.overview()->open(workspace->layoutMode() == LayoutMode::Deck ? OverviewMode::Deck : OverviewMode::Spread);
    return true;
  }
} // namespace umbriel
