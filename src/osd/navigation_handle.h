#pragma once

struct wlr_scene_buffer;

namespace umbriel {
  class Output;
  class Server;
  class Workspace;

  // One per output. The output's popup tree owns the buffer and destroys it on unplug.
  class NavigationHandle {
  public:
    // Refresh on output frames and pointer crossings; unchanged state reuses the rendered buffer.
    void sync(Server& server, Output& output);
    // Return only an interactive handle under the pointer, never an application or panel.
    static Workspace* target(Server& server);
    static void updateHover(Server& server);
    static bool scroll(Server& server, double notches);
    static bool click(Server& server);

  private:
    wlr_scene_buffer* m_buffer = nullptr;
    int m_index = -1;
    int m_count = 0;
    int m_scale = 0;
    bool m_hovered = false;
    double m_notches = 0;
  };
} // namespace umbriel
