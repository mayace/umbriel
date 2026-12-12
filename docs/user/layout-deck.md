# Deck layout

Deck shows one tiled window at a time. Each tile fills the usable workspace, respecting panels, struts and edge padding. This does not put the window in maximized or fullscreen state. Floating windows and dialogs can still appear above it.

Try it on the current workspace with `umbriel msg workspace-set-layout deck`. To make it the default:

```toml
[layout]
mode = "deck"
```

New tiles go immediately to the right of the focused tile. Use `window-focus-left` and `window-focus-right` to switch instantly without changing the order. Use `window-move-left` and `window-move-right` to reorder tiles. Closing the focused tile normally selects its right neighbor, or the left one at the end of the deck.

Each tile has its own column. Unlike [scrolling](layout-scrolling.md), Deck does not allow free panning, tile resizing, stacking rows or tab groups. Use `workspace-set-layout toggle scrolling deck` to switch between the two layouts.
