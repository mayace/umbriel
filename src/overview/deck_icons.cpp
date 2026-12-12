#include "overview/deck_icons.h"

#include <algorithm>
#include <glib.h>
#include <librsvg/rsvg.h>
#include <sfdo-icon.h>

namespace umbriel {
  namespace {
    constexpr size_t kCapacity = 128;

    bool basenameOnly(std::string_view value) {
      return !value.empty()
          && value.size() <= 255
          && value.front() != '.'
          && !value.contains('/')
          && !value.contains('\0');
    }

    std::string setting(const std::string& path, const char* group, const char* key) {
      GKeyFile* file = g_key_file_new();
      gchar* value = g_key_file_load_from_file(file, path.c_str(), G_KEY_FILE_NONE, nullptr)
          ? g_key_file_get_string(file, group, key, nullptr)
          : nullptr;
      std::string result = value != nullptr ? value : "";
      g_free(value);
      g_key_file_unref(file);
      return result;
    }

    std::string configuredTheme() {
      const std::string config = g_get_user_config_dir();
      for (const char* file : {"/gtk-4.0/settings.ini", "/gtk-3.0/settings.ini"}) {
        auto theme = setting(config + file, "Settings", "gtk-icon-theme-name");
        if (basenameOnly(theme)) {
          return theme;
        }
      }
      auto theme = setting(config + "/kdeglobals", "Icons", "Theme");
      return basenameOnly(theme) ? theme : "hicolor";
    }

    cairo_surface_t* render(const char* path, int pixels) {
      const std::string_view file(path);
      cairo_surface_t* image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pixels, pixels);
      cairo_t* cr = cairo_create(image);
      bool ok = false;
      if (file.ends_with(".svg")) {
        if (RsvgHandle* svg = rsvg_handle_new_from_file(path, nullptr)) {
          const double size = pixels;
          const RsvgRectangle viewport{0, 0, size, size};
          ok = rsvg_handle_render_document(svg, cr, &viewport, nullptr);
          g_object_unref(svg);
        }
      } else if (file.ends_with(".png")) {
        cairo_surface_t* png = cairo_image_surface_create_from_png(path);
        const int w = cairo_image_surface_get_width(png);
        const int h = cairo_image_surface_get_height(png);
        if (w > 0 && h > 0) {
          const double scale = static_cast<double>(pixels) / std::max(w, h);
          cairo_translate(cr, (pixels - w * scale) / 2, (pixels - h * scale) / 2);
          cairo_scale(cr, scale, scale);
          cairo_set_source_surface(cr, png, 0, 0);
          cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
          cairo_paint(cr);
          ok = true;
        }
        cairo_surface_destroy(png);
      }
      ok = ok && cairo_status(cr) == CAIRO_STATUS_SUCCESS;
      cairo_destroy(cr);
      if (!ok) {
        cairo_surface_destroy(image);
        return nullptr;
      }
      return image;
    }

    // A minimal window glyph for installations with no generic application icon in the theme.
    cairo_surface_t* genericIcon(int pixels) {
      auto* image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pixels, pixels);
      auto* cr = cairo_create(image);
      cairo_scale(cr, pixels / 32.0, pixels / 32.0);
      cairo_set_source_rgb(cr, 0.65, 0.72, 0.82);
      cairo_set_line_width(cr, 3);
      cairo_rectangle(cr, 3.5, 5.5, 25, 21);
      cairo_move_to(cr, 4, 12);
      cairo_line_to(cr, 28, 12);
      cairo_stroke(cr);
      cairo_destroy(cr);
      return image;
    }
  } // namespace

  bool DeckIcons::themeChanged() const { return m_themeName != configuredTheme(); }

  DeckIcons::DeckIcons(int iconSize) : m_pixels(2 * iconSize), m_themeName(configuredTheme()) {
    const std::string home = g_get_user_data_dir();
    m_dataDirs.push_back(home);
    for (const char* const* dir = g_get_system_data_dirs(); *dir != nullptr; ++dir) {
      m_dataDirs.emplace_back(*dir);
    }
    // Sessions started from a TTY may not have sourced Flatpak's XDG_DATA_DIRS profile.
    for (const std::string& dir : {home + "/flatpak/exports/share", std::string("/var/lib/flatpak/exports/share")}) {
      if (std::ranges::find(m_dataDirs, dir) == m_dataDirs.end()) {
        m_dataDirs.push_back(dir);
      }
    }
    std::vector<std::string> paths{std::string(g_get_home_dir()) + "/.icons/"};
    for (const auto& dir : m_dataDirs) {
      paths.push_back(dir + "/icons/");
    }
    paths.emplace_back("/usr/share/pixmaps/");
    std::vector<sfdo_string> roots;
    for (const auto& path : paths) {
      roots.push_back({path.c_str(), path.size()});
    }
    m_context = sfdo_icon_ctx_create(nullptr);
    if (m_context != nullptr) {
      const int flags = SFDO_ICON_THEME_LOAD_OPTION_ALLOW_MISSING | SFDO_ICON_THEME_LOAD_OPTION_RELAXED;
      m_theme = sfdo_icon_theme_load_from(m_context, m_themeName.c_str(), roots.data(), roots.size(), flags);
      if (m_theme == nullptr) {
        m_theme = sfdo_icon_theme_load_from(m_context, "hicolor", roots.data(), roots.size(), flags);
      }
    }
  }

  DeckIcons::~DeckIcons() {
    clear();
    sfdo_icon_theme_destroy(m_theme);
    sfdo_icon_ctx_destroy(m_context);
  }

  void DeckIcons::clear() {
    for (const auto& [key, image] : m_cache) {
      cairo_surface_destroy(image);
    }
    m_cache.clear();
  }

  cairo_surface_t* DeckIcons::named(std::string_view name) const {
    if (!m_theme || !basenameOnly(name)) {
      return nullptr;
    }
    auto* file =
        sfdo_icon_theme_lookup(m_theme, name.data(), name.size(), m_pixels, 1, SFDO_ICON_THEME_LOOKUP_OPTIONS_DEFAULT);
    if (file == nullptr || file == SFDO_ICON_FILE_INVALID) {
      return nullptr;
    }
    auto* image = render(sfdo_icon_file_get_path(file, nullptr), m_pixels);
    sfdo_icon_file_destroy(file);
    return image;
  }

  cairo_surface_t* DeckIcons::resolve(std::string_view iconName, std::string_view appId) const {
    if (auto* image = named(iconName)) {
      return image;
    }
    if (!appId.empty()) {
      for (const auto& dir : m_dataDirs) {
        const auto icon = setting(dir + "/applications/" + std::string(appId) + ".desktop", "Desktop Entry", "Icon");
        if (!icon.empty()) {
          // Only installed desktop entries can specify absolute paths, never client-provided names or IDs.
          if (auto* image = icon.starts_with('/') ? render(icon.c_str(), m_pixels) : named(icon)) {
            return image;
          }
          break;
        }
      }
      if (auto* image = named(appId)) {
        return image;
      }
    }
    if (auto* image = named("application-x-executable")) {
      return image;
    }
    return genericIcon(m_pixels);
  }

  cairo_surface_t* DeckIcons::lookup(std::string_view iconName, std::string_view appId) {
    if (appId.ends_with(".desktop")) {
      appId.remove_suffix(8);
    }
    // Keep both cache keys and filesystem lookup inputs bounded, even for arbitrary client metadata.
    const std::pair<std::string, std::string> key{
        basenameOnly(iconName) ? iconName : "", basenameOnly(appId) ? appId : ""
    };
    if (const auto found = m_cache.find(key); found != m_cache.end()) {
      return cairo_surface_reference(found->second);
    }
    if (m_cache.size() >= kCapacity) {
      clear();
    }
    auto* image = resolve(key.first, key.second);
    m_cache.emplace(key, image);
    return cairo_surface_reference(image);
  }
} // namespace umbriel
