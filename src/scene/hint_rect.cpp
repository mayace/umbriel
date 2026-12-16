#include "scene/hint_rect.h"

#include "config/config.h"
#include "output/output.h"
#include "scene/cairo_buffer.h"
#include "scene/color.h"
#include "server/server.h"

// clang-format off
#include <algorithm>
#include <cairo.h>
#include <cmath>
#include "wlr.h"
// clang-format on

namespace umbriel {

  namespace {
    constexpr int kFadeMs = 100;
    constexpr int kMorphMs = 75;
    constexpr int kSwapSize = 48;

    // Cache a 2x glyph so moving the hint between outputs never redraws the arrows.
    wlr_scene_buffer* createSwapIcon(wlr_scene_tree* parent) {
      auto* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kSwapSize * 2, kSwapSize * 2);
      auto* cr = cairo_create(surface);
      cairo_scale(cr, 2, 2);
      cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
      cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
      for (int i = 0; i < 2; ++i) {
        cairo_move_to(cr, 6, 16);
        cairo_line_to(cr, 42, 16);
        cairo_move_to(cr, 33, 7);
        cairo_line_to(cr, 42, 16);
        cairo_line_to(cr, 33, 25);
        cairo_translate(cr, kSwapSize, kSwapSize);
        cairo_scale(cr, -1, -1);
      }
      cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
      cairo_set_line_width(cr, 6);
      cairo_stroke_preserve(cr);
      cairo_set_source_rgb(cr, 1, 1, 1);
      cairo_set_line_width(cr, 3.5);
      cairo_stroke(cr);
      cairo_destroy(cr);

      auto* buffer = createCairoBuffer(surface);
      auto* icon = wlr_scene_buffer_create(parent, buffer);
      wlr_buffer_drop(buffer);
      if (icon != nullptr) {
        icon->point_accepts_input = [](wlr_scene_buffer*, double*, double*) { return false; };
      }
      return icon;
    }

    bool sameBox(const wlr_box& left, const wlr_box& right) {
      return left.x == right.x && left.y == right.y && left.width == right.width && left.height == right.height;
    }
  } // namespace

  HintRect::HintRect(Server& server, wlr_scene_tree* parent) : m_server(&server), m_parent(parent) {
    m_server->registerAnimatable(this);
  }

  HintRect::~HintRect() {
    m_server->unregisterAnimatable(this);
    hideImmediate();
    if (m_tree != nullptr) {
      wlr_scene_node_destroy(&m_tree->node);
      m_tree = nullptr;
      m_rect = nullptr;
    }
  }

  void HintRect::ensureScene() {
    if (m_tree != nullptr) {
      return;
    }
    m_tree = wlr_scene_tree_create(m_parent);
    float color[4]{};
    premultiplied(color, config().colors.insertHint, 0.0F);
    m_rect = wlr_scene_rect_create(m_tree, 1, 1, color);
    // A drop preview must not intercept a toplevel drag's data target.
    m_rect->accepts_input = false;
    wlr_scene_node_set_enabled(&m_tree->node, false);
  }

  void HintRect::show(Output* output, const wlr_box& box, int cornerRadius, bool swap) {
    if (box.width <= 0 || box.height <= 0) {
      hideImmediate();
      return;
    }

    ensureScene();
    wlr_scene_rect_set_corner_radius(m_rect, cornerRadius);
    if (swap && m_swapIcon == nullptr) {
      m_swapIcon = createSwapIcon(m_tree);
    }
    if (m_swapIcon != nullptr) {
      wlr_scene_node_set_enabled(&m_swapIcon->node, swap);
    }

    if (!m_visible) {
      wlr_scene_node_set_enabled(&m_tree->node, true);
      m_x.snap(box.x);
      m_y.snap(box.y);
      m_w.snap(box.width);
      m_h.snap(box.height);
      m_targetBox = box;
      m_alpha.snap(0.0);
      m_alpha.retarget(1.0, kFadeMs, Easing::EaseOutCubic);
      m_visible = true;
    } else if (output != m_output) {
      m_x.snap(box.x);
      m_y.snap(box.y);
      m_w.snap(box.width);
      m_h.snap(box.height);
      m_targetBox = box;
    } else if (!sameBox(box, m_targetBox)) {
      retargetGeometry(box);
      m_targetBox = box;
    }

    m_output = output;
    applyState();
    wlr_scene_node_raise_to_top(&m_tree->node);
    wlr_output_schedule_frame(output->wlr());
  }

  void HintRect::hideImmediate() {
    m_alpha.snap(0.0);
    if (m_tree != nullptr) {
      wlr_scene_node_set_enabled(&m_tree->node, false);
    }
    m_visible = false;
    m_output = nullptr;
  }

  bool HintRect::tickAnimations(double nowMsec) {
    const bool alphaTicked = m_alpha.tick(nowMsec);
    const bool xTicked = m_x.tick(nowMsec);
    const bool yTicked = m_y.tick(nowMsec);
    const bool widthTicked = m_w.tick(nowMsec);
    const bool heightTicked = m_h.tick(nowMsec);
    const bool geometryTicked = xTicked || yTicked || widthTicked || heightTicked;
    if (alphaTicked || geometryTicked) {
      applyState();
    }
    return hasActiveAnimations();
  }

  bool HintRect::hasActiveAnimations() const {
    return m_alpha.animating() || m_x.animating() || m_y.animating() || m_w.animating() || m_h.animating();
  }

  void HintRect::retargetGeometry(const wlr_box& box) {
    m_x.retarget(box.x, kMorphMs, Easing::EaseOutCubic);
    m_y.retarget(box.y, kMorphMs, Easing::EaseOutCubic);
    m_w.retarget(box.width, kMorphMs, Easing::EaseOutCubic);
    m_h.retarget(box.height, kMorphMs, Easing::EaseOutCubic);
  }

  void HintRect::applyState() {
    wlr_scene_node_set_position(&m_tree->node, std::lround(m_x.current()), std::lround(m_y.current()));
    wlr_scene_rect_set_size(m_rect, std::max(1L, std::lround(m_w.current())), std::max(1L, std::lround(m_h.current())));
    float color[4]{};
    premultiplied(color, config().colors.insertHint, static_cast<float>(m_alpha.current()));
    wlr_scene_rect_set_color(m_rect, color);
    if (m_swapIcon != nullptr && m_swapIcon->node.enabled) {
      const int size = std::min({kSwapSize, m_rect->width, m_rect->height});
      wlr_scene_buffer_set_dest_size(m_swapIcon, size, size);
      wlr_scene_node_set_position(&m_swapIcon->node, (m_rect->width - size) / 2, (m_rect->height - size) / 2);
      wlr_scene_buffer_set_opacity(m_swapIcon, static_cast<float>(m_alpha.current()));
    }
  }

} // namespace umbriel
