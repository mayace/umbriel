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
  class View;

  class LayoutIndicator {
  public:
    LayoutIndicator() = default;
    ~LayoutIndicator();
    LayoutIndicator(const LayoutIndicator&) = delete;
    LayoutIndicator& operator=(const LayoutIndicator&) = delete;

    void show(Server& server, const Workspace& workspace, LayoutScope scope);
    // Show the destination tile or column of a successful navigation action.
    void showPosition(Server& server, const Workspace& workspace, const View& destination);

  private:
    struct Badge {
      wlr_scene_buffer* buffer;
      wl_listener destroy{};
    };

    enum class Edge { Top, Bottom };
    // Layout names use the top edge by default; navigation feedback uses the bottom.
    void addBadge(Output& output, const std::string& markup, Edge edge = Edge::Top);
    void scheduleFade(Server& server);
    void hide();
    static void onDestroy(wl_listener* listener, void* data);
    static int onTimer(void* data);

    std::list<Badge> m_badges; // Stable addresses for the scene destroy listeners.
    wl_event_source* m_timer = nullptr;
    std::chrono::steady_clock::time_point m_fadeStart;
  };
} // namespace umbriel
