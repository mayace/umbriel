#pragma once

#include <chrono>
#include <wayland-server-core.h>

struct wlr_scene_buffer;

namespace umbriel {
  class Server;
  class Workspace;

  class LayoutIndicator {
  public:
    LayoutIndicator() = default;
    ~LayoutIndicator();
    LayoutIndicator(const LayoutIndicator&) = delete;
    LayoutIndicator& operator=(const LayoutIndicator&) = delete;

    void show(Server& server, const Workspace& workspace);

  private:
    void hide();
    static void onDestroy(wl_listener* listener, void* data);
    static int onTimer(void* data);

    wlr_scene_buffer* m_badge = nullptr;
    wl_listener m_destroy{};
    wl_event_source* m_timer = nullptr;
    std::chrono::steady_clock::time_point m_fadeStart;
  };
} // namespace umbriel
