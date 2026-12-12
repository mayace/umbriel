#include "overview/deck_icons.h"

#include "check.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
  void writeFile(const std::filesystem::path& path, const std::string& contents) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << contents;
  }

  uint32_t decodedColor(cairo_surface_t* image) {
    cairo_surface_flush(image);
    const auto* pixels = reinterpret_cast<const uint32_t*>(cairo_image_surface_get_data(image));
    const uint32_t value = pixels[0];
    cairo_surface_destroy(image);
    return value;
  }
} // namespace

UMBRIEL_TEST(deckResolvesDesktopAliasesThemeAndFlatpakWithoutFollowingClientPaths) {
  char pattern[] = "/tmp/umbriel-deck-icons-XXXXXX";
  if (!mkdtemp(pattern)) {
    std::abort();
  }
  const std::filesystem::path root(pattern);
  setenv("HOME", pattern, 1);
  setenv("XDG_CONFIG_HOME", pattern, 1);
  setenv("XDG_DATA_HOME", pattern, 1);
  setenv("XDG_DATA_DIRS", (root / "system").c_str(), 1);
  writeFile(root / "gtk-4.0/settings.ini", "[Settings]\ngtk-icon-theme-name=Fixture\n");
  for (const auto* theme : {"Fixture", "hicolor"}) {
    writeFile(
        root / "icons" / theme / "index.theme",
        "[Icon Theme]\nName=Test\nComment=Test\nDirectories=32x32/apps\n"
        "[32x32/apps]\nSize=32\nType=Fixed\nContext=Applications\n"
    );
  }
  const auto flatpak = root / "flatpak/exports/share";
  writeFile(flatpak / "applications/org.example.Test.desktop", "[Desktop Entry]\nType=Application\nIcon=alias\n");
  const auto svg = [](const char* color) {
    return std::string(
               "<svg xmlns='http://www.w3.org/2000/svg' width='32' height='32'>"
               "<rect width='32' height='32' fill='"
           )
        + color
        + "'/></svg>";
  };
  const auto themed = root / "icons/Fixture/32x32/apps/alias.svg";
  writeFile(themed, svg("#ff0000"));
  writeFile(flatpak / "icons/hicolor/32x32/apps/alias.svg", svg("#0000ff"));
  writeFile(flatpak / "icons/hicolor/32x32/apps/other.svg", svg("#00ff00"));
  writeFile(root / "icons/Fixture/32x32/apps/application-x-executable.svg", svg("#ffff00"));

  umbriel::DeckIcons icons(16);
  CHECK(!icons.themeChanged());
  CHECK_EQ(decodedColor(icons.lookup("", "org.example.Test")), 0xffff0000U);
  CHECK_EQ(decodedColor(icons.lookup("other", "org.example.Test")), 0xff00ff00U);
  CHECK_EQ(decodedColor(icons.lookup(themed.string(), "../missing")), 0xffffff00U);
  std::filesystem::remove(themed);
  CHECK_EQ(decodedColor(icons.lookup("", "org.example.Test")), 0xffff0000U);
  writeFile(root / "gtk-4.0/settings.ini", "[Settings]\ngtk-icon-theme-name=hicolor\n");
  CHECK(icons.themeChanged());
  umbriel::DeckIcons refreshed(32);
  CHECK(!refreshed.themeChanged());
  auto* image = refreshed.lookup("", "org.example.Test.desktop");
  CHECK_EQ(cairo_image_surface_get_width(image), 64);
  CHECK_EQ(decodedColor(image), 0xff0000ffU);
  std::filesystem::remove_all(root);
}

int main() { return RUN_TESTS(); }
