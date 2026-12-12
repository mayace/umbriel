# Deck layout

Deck shows one tiled window at a time. Each tile fills the usable workspace, respecting panels, struts and edge padding. This does not put the window in maximized or fullscreen state. Floating windows and dialogs can still appear above it.

Try it on the current workspace with `umbriel msg workspace-set-layout deck`. To make it the default:

```toml
[layout]
mode = "deck"
```

New tiles go immediately to the right of the focused tile. Use `window-focus-left` and `window-focus-right` to switch without changing the order. Use `window-move-left` and `window-move-right` to reorder tiles. Closing the focused tile normally selects its right neighbor, or the left one at the end of the deck.

Each tile has its own column. Unlike [scrolling](layout-scrolling.md), Deck does not allow free panning, tile resizing, stacking rows or tab groups. Use `workspace-set-layout toggle scrolling deck` to switch between the two layouts.

The packaged [wheel bindings](keybinds.md#example-scroll-wheel-navigation) also switch tiles directly without opening the selector: **Mod+WheelUp** focuses left and **Mod+WheelDown** focuses right.

## Switching animations

Switching is instant by default. To blend between tiles, add:

```toml
[animation.deck]
style = "crossfade" # instant, crossfade, slide
# duration_ms = 180
# curve = "easeout"
```

`slide` brings the next tile in from its side of the deck. Even when jumping several positions, only the two selected windows move. Focus changes immediately. Opening, closing, and reordering windows do not trigger this transition, and fullscreen switches remain instant.

The [shared animation settings](animation.md) apply unless overridden here. Set `enabled = false` under `[animation.deck]` to disable the transition without changing its style. The Deck selector still opens and closes instantly.

## Local overview

Run `umbriel msg overview-open deck` or add a binding:

```toml
[keybinds]
"Mod+Shift+I" = "overview-toggle deck"
```

The floating selector shows live previews of the current workspace’s tiles in Deck order. It skips floating windows and does nothing on an empty Deck or in another layout.

- **1–9** focus the corresponding tile immediately and close the selector. **0** selects the tenth tile. Numbers follow Deck order, not focus history. An unused number leaves the selector open.
- **H/L**, **Left/Right**, or the mouse wheel moves the highlight through Deck order, stopping at either end.
- **J/K** or **Down/Up** moves one row down or up when there is a preview in the same column.
- **Tab** selects the next preview and **Shift+Tab** selects the previous one. Both wrap around.
- **Enter**, clicking a preview, or pressing the toggle again focuses the highlighted tile.
- **Escape** or clicking outside the previews cancels the selection.

### Selector appearance

`[overview.deck]` affects only the Deck selector. These are the defaults with `[overview].titles = true`:

```toml
[overview.deck]
preview_width = 264
gap = 16
corner_radius = 14
background_opacity = 0.94
position = "center"          # center, top, bottom, left, right
# max_columns = 5           # Omit for automatic wrapping.
numbered_shortcuts = true
show_numbers = true
show_icons = true
icon_size = 16
show_titles = true
caption_position = "inside" # inside, above, below
```

Sizes are in logical pixels. `preview_width` includes the preview’s share of the gap. The selector shrinks cells and gaps to fit the usable workspace. `corner_radius` and `background_opacity` (0–1) apply to the panel behind the previews. `max_columns` sets how many previews fit in a row before wrapping; it never changes Deck order.

Set `show_numbers = false` to hide the badges while keeping number keys active. Set `numbered_shortcuts = false` to disable both. These settings are independent of `[overview].shortcuts` and `shortcut_keys`. Use the usual navigation keys or mouse for tiles beyond ten.

`show_icons` and `show_titles` each inherit `[overview].titles` when omitted. For icon-only captions, set `show_icons = true` and `show_titles = false`. Outside captions reserve space in each row and are hidden if space is too tight.

Deck prefers the window’s Wayland or X11 icon, then tries its icon name, the `Icon` field of the application’s `.desktop` entry, and the application ID. Unmatched windows get a generic icon. Client icon changes are reflected while the selector is open.

Deck supports SVG and PNG icons in user and system XDG directories, including Flatpak exports. It reads the icon theme from GTK 4 or GTK 3 `settings.ini`, then KDE’s `kdeglobals`, and falls back to `hicolor`. Resolved icons are cached across openings. Opening the selector again checks for a changed theme and clears stale icons.
