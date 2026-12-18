#include "osd/layout_indicator.h"

#include "config/config.h"
#include "config/keybind_parse.h"
#include "output/output.h"
#include "scene/color.h"
#include "scene/text_buffer.h"
#include "server/server.h"
#include "wlr.h"
#include "workspace/workspace.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace umbriel {
  using namespace std::chrono_literals;

  LayoutIndicator::~LayoutIndicator() { hide(); }

  // Announce a layout change on the affected output(s).
  void LayoutIndicator::show(Server& server, const Workspace& workspace, LayoutScope scope) {
    hide();
    std::string name(layoutModeName(workspace.layoutMode()));
    if (name.empty()) {
      return;
    }
    name.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));

    const auto& colors = config().colors;
    const auto& indicator = colors.layoutIndicator;
    auto foreground = indicator.workspace.value_or(colors.overview.badge);
    if (scope == LayoutScope::Output) {
      foreground = indicator.output.value_or(colors.overview.deckCount);
    } else if (scope == LayoutScope::Global) {
      foreground = indicator.global.value_or(colors.accentSecondary);
    }
    const auto markup = std::format("<span foreground='{}' weight='bold'> {} </span>", rgbaHex(foreground), name);
    if (scope == LayoutScope::Global) {
      for (const auto& output : server.outputs()) {
        addBadge(*output, markup);
      }
    } else if (Output* output = workspace.group() != nullptr ? workspace.group()->output() : server.focusedOutput()) {
      addBadge(*output, markup);
    }
    scheduleFade(server);
  }

  void LayoutIndicator::showPosition(Server& server, const Workspace& workspace, const View& destination) {
    hide();
    if (workspace.layoutMode() != LayoutMode::Deck && workspace.layoutMode() != LayoutMode::Scrolling) {
      return;
    }
    // Deck has one tile per column. Scrolling rows and tabs share their column's position.
    const auto& layout = workspace.layout();
    const int count = static_cast<int>(layout.columns().size());
    const int index = layout.columnOf(&destination);
    Output* output = workspace.group() != nullptr ? workspace.group()->output() : nullptr;
    if (output == nullptr || count < 2 || index < 0 || index >= count) {
      return;
    }
    std::string label = std::format(" {}/{} ", index + 1, count);
    // Keep the number readable on narrow outputs and long strips.
    if (count <= 10 && output->usableArea().width >= 400) {
      label += " ";
      for (int i = 0; i < count; ++i) {
        label += i == index ? "●" : "○";
      }
      label += " ";
    }
    const auto markup =
        std::format("<span foreground='{}' weight='bold'>{}</span>", rgbaHex(config().colors.overview.badge), label);
    addBadge(*output, markup, Edge::Bottom);
    scheduleFade(server);
  }

  // Start the shared hold and fade lifecycle only after a badge was created.
  void LayoutIndicator::scheduleFade(Server& server) {
    if (m_badges.empty()) {
      return;
    }
    m_fadeStart = std::chrono::steady_clock::now() + 1s;
    m_timer = wl_event_loop_add_timer(wl_display_get_event_loop(server.display()), onTimer, this);
    if (m_timer == nullptr || wl_event_source_timer_update(m_timer, 1000) < 0) {
      hide();
    }
  }

  void LayoutIndicator::addBadge(Output& output, const std::string& markup, Edge edge) {
    if (!output.wlr()->enabled) {
      return;
    }
    const auto area = output.usableArea();
    const auto box = output.layoutBox();
    if (area.width <= 0 || area.height <= 0) {
      return;
    }
    // Paint the keycap in one input-transparent buffer so the background cannot intercept clicks.
    const auto& colors = config().colors;
    const auto bg = keycapBackgroundColor(colors.background, colors.overview.badge);
    const auto rendered = renderTextBuffer({
        .markup = markup,
        .font = edge == Edge::Bottom ? "monospace 13" : "monospace 19",
        .maxWidth = area.width,
        .padding = 0,
        .scale = std::max(1.0, std::ceil(static_cast<double>(output.wlr()->scale))),
        .ellipsize = true,
        .bgR = bg[0],
        .bgG = bg[1],
        .bgB = bg[2],
        .bgA = bg[3],
    });
    if (rendered.buffer == nullptr) {
      return;
    }
    // The output-local popup tree moves and clips with the monitor and destroys the badge on unplug.
    auto* buffer = wlr_scene_buffer_create(output.layerPopupTree(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY), rendered.buffer);
    wlr_buffer_drop(rendered.buffer);
    if (buffer == nullptr) {
      return;
    }
    Badge& badge = m_badges.emplace_back(buffer);
    badge.destroy.notify = onDestroy;
    wl_signal_add(&buffer->node.events.destroy, &badge.destroy);
    buffer->point_accepts_input = [](wlr_scene_buffer*, double*, double*) { return false; };
    wlr_scene_buffer_set_dest_size(buffer, rendered.logicalWidth, rendered.logicalHeight);
    const int y = edge == Edge::Bottom ? std::max(0, area.height - rendered.logicalHeight - 16) : 16;
    wlr_scene_node_set_position(
        &buffer->node, area.x - box.x + (area.width - rendered.logicalWidth) / 2, area.y - box.y + y
    );
  }

  int LayoutIndicator::onTimer(void* data) {
    auto& self = *static_cast<LayoutIndicator*>(data);
    const auto elapsed = std::chrono::steady_clock::now() - self.m_fadeStart;
    constexpr auto fade = 150ms;
    if (!config().animation.enabled || elapsed >= fade || wl_event_source_timer_update(self.m_timer, 16) < 0) {
      self.hide();
      return 0;
    }
    const float progress = std::chrono::duration<float>(elapsed) / fade;
    const float opacity = 1.0F - std::clamp(progress, 0.0F, 1.0F);
    for (const Badge& badge : self.m_badges) {
      if (badge.buffer != nullptr) {
        wlr_scene_buffer_set_opacity(badge.buffer, opacity);
      }
    }
    return 0;
  }

  void LayoutIndicator::hide() {
    if (m_timer != nullptr) {
      wl_event_source_remove(m_timer);
      m_timer = nullptr;
    }
    for (const Badge& badge : m_badges) {
      if (badge.buffer != nullptr) {
        wlr_scene_node_destroy(&badge.buffer->node);
      }
    }
    m_badges.clear();
  }

  void LayoutIndicator::onDestroy(wl_listener* listener, void*) {
    Badge* badge = wl_container_of(listener, badge, destroy);
    wl_list_remove(&listener->link);
    badge->buffer = nullptr;
  }
} // namespace umbriel
