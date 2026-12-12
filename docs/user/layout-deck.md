# Deck layout

Deck shows one tiled window at a time. Each tile fills the usable workspace, respecting panels, struts and edge padding. This does not put the window in maximized or fullscreen state. Floating windows and dialogs can still appear above it.

Try it on the current workspace with `umbriel msg workspace-set-layout deck`. To make it the default:

```toml
[layout]
mode = "deck"
```

New tiles go immediately to the right of the focused tile. Use `window-focus-left` and `window-focus-right` to switch instantly without changing the order. Use `window-move-left` and `window-move-right` to reorder tiles. Closing the focused tile normally selects its right neighbor, or the left one at the end of the deck.

Each tile has its own column. Unlike [scrolling](layout-scrolling.md), Deck does not allow free panning, tile resizing, stacking rows or tab groups. Use `workspace-set-layout toggle scrolling deck` to switch between the two layouts.

The packaged [wheel bindings](keybinds.md#example-scroll-wheel-navigation) also switch tiles directly without opening the selector: **Mod+WheelUp** focuses left and **Mod+WheelDown** focuses right.

## Local overview

Run `umbriel msg overview-open deck` or add a binding:

```toml
[keybinds]
"Mod+Shift+I" = "overview-toggle deck"
```

The floating selector shows live previews of the current workspace’s tiles in Deck order. It skips floating windows and does nothing on an empty Deck or in another layout.

When `titles` is enabled in `[overview]`, each preview shows an icon beside its title. Deck prefers the window’s Wayland or X11 icon, then tries its icon name, the `Icon` field of the application’s `.desktop` entry, and the application ID. Unmatched windows get a generic icon.

Deck supports SVG and PNG icons in user and system XDG directories, including Flatpak exports. It reads the icon theme from GTK 4 or GTK 3 `settings.ini`, then KDE’s `kdeglobals`, and falls back to `hicolor`. Resolved icons are cached across selector openings.

- **H/L**, **Left/Right**, or the mouse wheel moves the highlight through Deck order, stopping at either end.
- **J/K** or **Down/Up** moves one row down or up when there is a preview in the same column.
- **Tab** selects the next preview and **Shift+Tab** selects the previous one. Both wrap around.
- **Enter**, clicking a preview, or pressing the toggle again focuses the highlighted tile.
- **Escape** or clicking outside the previews cancels the selection.
