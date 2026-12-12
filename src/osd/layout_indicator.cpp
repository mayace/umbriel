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

  void LayoutIndicator::show(Server& server, const Workspace& workspace) {
    hide();
    Output* output = workspace.group() != nullptr ? workspace.group()->output() : server.focusedOutput();
    if (output == nullptr) {
      return;
    }
    const auto area = output->usableArea();
    const auto box = output->layoutBox();
    std::string name(layoutModeName(workspace.layoutMode()));
    if (name.empty() || area.width <= 0 || area.height <= 0) {
      return;
    }
    name.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));

    // Paint the keycap in one input-transparent buffer so the background cannot intercept clicks.
    const auto& colors = config().colors;
    const auto bg = keycapBackgroundColor(colors.background, colors.overview.badge);
    const auto rendered = renderTextBuffer({
        .markup = std::format("<span foreground='{}' weight='bold'> {} </span>", rgbaHex(colors.overview.badge), name),
        .font = "monospace 19",
        .maxWidth = area.width,
        .padding = 0,
        .scale = std::max(1.0, std::ceil(static_cast<double>(output->wlr()->scale))),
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
    m_badge = wlr_scene_buffer_create(output->layerPopupTree(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY), rendered.buffer);
    wlr_buffer_drop(rendered.buffer);
    if (m_badge == nullptr) {
      return;
    }
    m_destroy.notify = onDestroy;
    wl_signal_add(&m_badge->node.events.destroy, &m_destroy);
    m_badge->point_accepts_input = [](wlr_scene_buffer*, double*, double*) { return false; };
    wlr_scene_buffer_set_dest_size(m_badge, rendered.logicalWidth, rendered.logicalHeight);
    wlr_scene_node_set_position(
        &m_badge->node, area.x - box.x + (area.width - rendered.logicalWidth) / 2, area.y - box.y + 16
    );

    m_fadeStart = std::chrono::steady_clock::now() + 1s;
    m_timer = wl_event_loop_add_timer(wl_display_get_event_loop(server.display()), onTimer, this);
    if (m_timer == nullptr || wl_event_source_timer_update(m_timer, 1000) < 0) {
      hide();
    }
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
    wlr_scene_buffer_set_opacity(self.m_badge, 1.0F - std::clamp(progress, 0.0F, 1.0F));
    return 0;
  }

  void LayoutIndicator::hide() {
    if (m_badge != nullptr) {
      wlr_scene_node_destroy(&m_badge->node);
    }
  }

  void LayoutIndicator::onDestroy(wl_listener* listener, void*) {
    LayoutIndicator* self = wl_container_of(listener, self, m_destroy);
    wl_list_remove(&listener->link);
    self->m_badge = nullptr;
    if (self->m_timer != nullptr) {
      wl_event_source_remove(self->m_timer);
      self->m_timer = nullptr;
    }
  }
} // namespace umbriel
