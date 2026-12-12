# Deck layout

Deck shows one tiled window at a time. Each tile fills the usable workspace, respecting panels, struts and edge padding. This does not put the window in maximized or fullscreen state. Floating windows and dialogs can still appear above it.

Try it on the current workspace with `umbriel msg workspace-set-layout deck`. To make it the default:

```toml
[layout]
mode = "deck"
```

New tiles go immediately to the right of the focused tile. Use `window-focus-left` and `window-focus-right` to switch instantly without changing the order. Use `window-move-left` and `window-move-right` to reorder tiles. Closing the focused tile normally selects its right neighbor, or the left one at the end of the deck.

Each tile has its own column. Unlike [scrolling](layout-scrolling.md), Deck does not allow free panning, tile resizing, stacking rows or tab groups. Use `workspace-set-layout toggle scrolling deck` to switch between the two layouts.

## Local overview

Run `umbriel msg overview-open deck` or add a binding:

```toml
[keybinds]
"Mod+Shift+I" = "overview-toggle deck"
```

The floating selector shows live previews of the current workspace’s tiles in Deck order. It skips floating windows and does nothing on an empty Deck or in another layout.

- **Left/Right** or the mouse wheel moves the highlight without switching windows.
- **Enter**, clicking a preview, or pressing the toggle again focuses the highlighted tile.
- **Escape** or clicking outside the previews cancels the selection.
