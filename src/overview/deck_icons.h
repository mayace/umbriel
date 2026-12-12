#pragma once

#include <cairo.h>
#include <map>
#include <string>
#include <string_view>
#include <vector>

struct sfdo_icon_ctx;
struct sfdo_icon_theme;

namespace umbriel {

  // Only filesystem icons are shared. A client-supplied buffer belongs to its individual window.
  class DeckIcons {
  public:
    explicit DeckIcons(int iconSize);
    bool themeChanged() const;
    ~DeckIcons();
    DeckIcons(const DeckIcons&) = delete;
    DeckIcons& operator=(const DeckIcons&) = delete;

    // The caller owns a reference, independent of eviction or the lifetime of the selector.
    [[nodiscard]] cairo_surface_t* lookup(std::string_view iconName, std::string_view appId);

  private:
    cairo_surface_t* named(std::string_view name) const;
    cairo_surface_t* resolve(std::string_view iconName, std::string_view appId) const;
    void clear();

    const int m_pixels;
    const std::string m_themeName;
    std::vector<std::string> m_dataDirs;
    sfdo_icon_ctx* m_context = nullptr;
    sfdo_icon_theme* m_theme = nullptr;
    std::map<std::pair<std::string, std::string>, cairo_surface_t*> m_cache;
  };
} // namespace umbriel
