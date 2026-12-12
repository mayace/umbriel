#pragma once

#include <chrono>
#include <list>
#include <string>
#include <wayland-server-core.h>

struct wlr_scene_buffer;

namespace umbriel {
  enum class LayoutScope;
  class Output;
  class Server;
  class Workspace;

  class LayoutIndicator {
  public:
    LayoutIndicator() = default;
    ~LayoutIndicator();
    LayoutIndicator(const LayoutIndicator&) = delete;
    LayoutIndicator& operator=(const LayoutIndicator&) = delete;

    void show(Server& server, const Workspace& workspace, LayoutScope scope);

  private:
    struct Badge {
      wlr_scene_buffer* buffer;
      wl_listener destroy{};
    };

    void addBadge(Output& output, const std::string& markup);
    void hide();
    static void onDestroy(wl_listener* listener, void* data);
    static int onTimer(void* data);

    std::list<Badge> m_badges; // Stable addresses for the scene destroy listeners.
    wl_event_source* m_timer = nullptr;
    std::chrono::steady_clock::time_point m_fadeStart;
  };
} // namespace umbriel
