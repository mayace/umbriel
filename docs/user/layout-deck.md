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

With `[overview] titles = true`, each preview shows the application icon beside its title when available. Deck uses the window’s own Wayland or X11 icon first, then looks for a system PNG matching the icon name or application ID in `/usr/share/icons/hicolor` or `/usr/share/pixmaps`. If no icon matches, the title appears on its own.

- **H/L**, **Left/Right**, or the mouse wheel moves the highlight through Deck order, stopping at either end.
- **J/K** or **Down/Up** moves one row down or up when there is a preview in the same column.
- **Tab** selects the next preview and **Shift+Tab** selects the previous one. Both wrap around.
- **Enter**, clicking a preview, or pressing the toggle again focuses the highlighted tile.
- **Escape** or clicking outside the previews cancels the selection.
