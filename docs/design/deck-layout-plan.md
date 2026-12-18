# Deck layout

- STATUS: OPEN

## Goal

Add `mode = "deck"` as a per-workspace layout. Keep tiled windows in a stable sequence and show one at a time, filling the usable workspace without changing the window’s maximized or fullscreen state. Use existing focus actions to switch windows instantly.

## Steps

### Phase 1 — Foundation (MVP)

- [x] Trace scrolling and reuse its ordered columns, swaps, and snapshots in `src/layout/deck.h`.
- [x] Register `deck` for configuration, IPC and runtime switching. Preserve column order between Deck and scrolling.
- [x] Enforce one tiled window per viewport-sized column. Respect panels, struts, and gaps. Keep explicitly floating windows and dialogs independent.
- [x] Insert after focus. On close, prefer the next tile, then the previous one.
- [x] Support instant focus and reordering without panning, resizing, or splitting columns.
- [x] Exercise insertion, switching, reordering, closing, struts, floating dialogs, fullscreen, and ordinary scrolling in the headless compositor.
- [x] Document configuration and navigation in `docs/user/layout-deck.md` and link it from `README.md`.
- [x] Confirm the existing `window-focus-last` action alternates between Deck windows without reordering them.

### Phase 2 — Local overview MVP (complete)

- [x] Reuse spread overview’s live previews, selection and input handling.
- [x] Open a floating selector via `overview-open deck` or `overview-toggle deck`. Show only the focused workspace’s Deck tiles in sequence, highlighting the current selection.
- [x] Move selection with Left/Right; Enter confirms and Escape cancels without changing focus.
- [x] Support mouse wheel navigation, click to select and outside click to cancel.
- [x] Verify selection and order through window changes, confirm/cancel and workspace isolation. Document usage in `docs/user/layout-deck.md`.

### Phase 3 — Keyboard refinement (complete)

- [x] Support unmodified H/J/K/L as Left/Down/Up/Right in the Deck selector.
- [x] Fix Shift+Tab and wrap Tab/Shift+Tab at the ends. Keep directional and wheel navigation bounded.
- [x] Verify direct switching with the existing Mod+WheelUp/Down bindings and document controls.

### Phase 4 — Visual refinement

#### 4A — Application icons (complete)

- [x] Reuse application icons beside Deck preview titles. Keep title-only captions when no icon is available.
- [x] Verify icon rendering, fallback, and keyboard selection without changing the global overviews.

#### 4A.1 — Icon resolution (complete)

- [x] Keep client-supplied Wayland/X11 icons first. Resolve icon names and `.desktop` entries through the configured icon theme, including XDG user directories and Flatpak exports.
- [x] Render SVG and PNG icons, cache results across selector openings, and provide a generic fallback.
- [x] Verify Luciole, Bazaar, user/theme icons, and missing-icon behavior. Document lookup and build dependencies.

#### 4B — Appearance configuration (complete)

Icon and caption refinement are part of 4B. Omitted settings preserve the existing appearance.

- [x] Expose preview width, gap, corner radius, background opacity, and selector position.
- [x] Allow an optional `max_columns` limit before previews wrap to another row. Keep automatic layout by default.
- [x] Configure icon size and toggle icons and titles independently, including icon-only captions.
- [x] Support caption placement inside, above, or below previews.
- [x] Refresh icons when applications change them and invalidate cached icons when the system theme changes.

Configuration (the two visibility flags inherit `[overview].titles` when omitted):

```toml
[overview.deck]
preview_width = 264
gap = 16
corner_radius = 14
background_opacity = 0.94
position = "center"
# max_columns = 5  # Omit for automatic layout.
show_icons = true
icon_size = 16
show_titles = true
caption_position = "inside"
```

#### 4C — Optional animations (complete)

- [x] Add `[animation.deck]` with instant switching by default, duration and curve controls.
- [x] Implement crossfade and directional slide between established tiles without animating intermediate tiles.
- [x] Verify transitions, rapid switching, interruption and default behavior. Document configuration.

#### 4D — Upstream compatibility and isolation (complete)

- [x] Move Deck selector layout, icon handling and keyboard entry points into `src/overview/deck.cpp`.
- [x] Move Deck switching animation logic into `src/workspace/deck_motion.cpp`.
- [x] Keep shared rendering, lifecycle and input code shared; reduce Deck-specific branches without changing behavior.
- [x] Document a lightweight upstream sync and regression workflow and run the checks.

### Phase 5 — Advanced overview

#### 5A — Numbered shortcuts (complete)

- [x] Show numbered preview badges and let `1`–`9` and `0` immediately activate the first ten tiles in Deck order.
- [x] Add `numbered_shortcuts` and `show_numbers` to `[overview.deck]`, both enabled by default.
- [x] Verify reordering, hidden badges, disabled shortcuts and navigation beyond the numbered range. Document usage.

#### 5B — Searchable selector (complete)

- [x] Add an Emacs-inspired search mode to filter previews by window title or application without reordering Deck.
- [x] Keep typing separate from navigation shortcuts. Support keyboard selection, confirmation and cancellation.

`Ctrl+S` or `/` starts case-insensitive substring search over titles and app IDs. H/J/K/L and digits type text; Backspace edits. Use arrows, Tab/Shift+Tab or repeated Ctrl+S to navigate. Enter confirms a match, Ctrl+G returns to the full selector, and Escape cancels the selector.

#### 5C — Application grouping (complete)

- [x] Offer optional grouping by application with window counts and expandable groups.
- [x] Keep the default flat list and never change the underlying Deck order.

`[overview.deck].group_by_app` defaults to `false`. Group exact nonempty app IDs in first-occurrence order. Enter, click or a number opens a counted group; Backspace returns to the grouped list. Search includes all individual tiles, even from inside a group. Escape cancels the selector.

#### 5D — Independent window count color (complete)

- [x] Use `[colors.overview].deck_count` (default `"#a6e3a1"`) for the `×N` count, independently of `badge` and number visibility.
- [x] Verify default and custom colors with visible and hidden shortcuts.

#### 5E — Configurable Deck keybindings (complete)

- [x] Allow remapping selector keys while retaining existing defaults and keeping search input separate from navigation.
- [x] Verify configuration validation, disabled bindings, modified chords, search and group navigation.

Each array replaces the corresponding defaults; `[]` disables that action’s local keys. Global bindings still take precedence. In search, plain and shifted text and Backspace edit the query. Selector actions take precedence over positional shortcuts, so keep those keys distinct. `shortcut_keys` uses unique printable ASCII characters (at least two, excluding spaces, case-insensitive) in displayed order.

```toml
[overview.deck.keybinds]
search = ["Ctrl+S", "/"]
exit_search = ["Ctrl+G"]
collapse_group = ["BackSpace"]
left = ["h", "Left"]
right = ["l", "Right"]
up = ["k", "Up"]
down = ["j", "Down"]
next = ["Tab"]
previous = ["Shift+Tab"]
confirm = ["Return", "KP_Enter"]
cancel = ["Escape"]
close_window = ["Delete"]
shortcut_keys = "1234567890"
```

### Cross-output center drop (MVP)

- [x] Direct cursor drags between Deck outputs exchange ordinary tiles in the center 40% × 40% of the destination tile. Keep normal edge and overview drops. No new settings. See `drag/deck_swap` for regression coverage.
- [ ] Verify on a desktop with two outputs.

### Phase 6 — Documentation and release readiness (deferred)

Start only when Deck is approved for release. Until then, keep new documentation in this plan and the [maintenance note](deck-maintenance.md).

- [ ] Finish the [user guide](../user/layout-deck.md) with supported behavior, defaults, keybindings and configuration examples.
- [ ] Review relevant READMEs, feature lists, layout references, actions, IPC, packaging notes and example configurations. Update only what Deck affects.
- [ ] Verify cross-links and examples against the release build, then run the [regression checks](deck-maintenance.md#regression-checks).

### On hold

- Touchpad swipes, touchscreen gestures and gesture-driven overview invocation.

## Notes

- `default_extent_fraction = 1.0` in scrolling approximates the geometry but does not enforce it. Prefer reusing scrolling internals over copying the layout.
- Focus changes must not reorder windows. The same stable order should drive a future workspace-local overview.
- Keyboard first, mouse second. No interaction should require touch gestures.
- Phase 2: 191 Meson tests and five overview harness checks passed. A temporary headless probe verified the keybind, live preview colors, click/cancel, insertion, removal and reordering while open. Desktop feedback was positive.
- Phase 3: 191 Meson tests and three headless checks passed, including multi-row HJKL navigation, Tab wraparound in both directions, and direct wheel switching.
- Phase 4A: 191 Meson tests and six overview/protocol checks passed. A headless probe verified Wayland and X11 icons, system PNGs (Emacs and kitty), missing-icon fallback and keyboard selection. Icons resolve once per preview, not on every frame.
- Phase 4A.1: libsfdo handles theme lookup and librsvg renders SVGs. 192 Meson tests and six overview/protocol checks passed. Headless probes using Luciole and Bazaar app IDs showed the installed icons with the default settings and with Papirus, including without `XDG_DATA_DIRS`.
- Phase 4B: 192 Meson tests and six overview/protocol checks passed. Headless probes verified two-column navigation, all caption modes, edge placement, and a live X11 icon change. Theme changes are checked on the next selector opening. Settings documented in `docs/user/layout-deck.md`.
- Phase 4C: 192 Meson tests and 13 animation/overview checks passed. A frozen-clock headless probe verified instant switching, 50% blending, directional slides including nonadjacent jumps, rapid reversal, and interruption by overview, layout changes and window closure. The selector remains instant.
- Phase 4D: 192 Meson tests, 16 harness checks and three temporary Deck probes passed. All 22 headless captures matched their pre-refactor checksums. See the [upstream sync checklist](custom-maintenance.md#upstream-sync-checklist). Shared lifecycle hooks still need review after upstream changes.
- Phase 5A: 192 Meson tests and six overview checks passed, including `overview/deck_numbers`. An 11-tile headless probe confirmed badges `1`–`9`, `0`, no badge on the eleventh preview, and matching captures when badges were hidden or shortcuts disabled. Deck numbering is independent of global overview shortcuts.
- Phase 5B: 192 Meson tests and 19 harness checks passed, including `overview/deck_search`. A frozen-clock probe verified focus, final tile visibility and scrolling order after reversing a jump and cancelling search in all three animation modes.
- Phase 5C: 20 harness checks passed, including `overview/deck_groups`. A temporary probe verified click expansion, cancellation, final tile visibility and scrolling order for all three animation modes. All 192 Meson tests passed with the installed data directory masked; otherwise the missing-config test finds the packaged config.
- Phase 5D: 192 isolated Meson tests and 20 harness checks passed. Headless captures confirmed independent shortcut and count colors, including count-only badges. Rechecked all three animation modes.
- Phase 5E: 192 isolated Meson tests and 21 harness checks passed, including `overview/deck_keybinds`. A frozen-clock probe verified remapped navigation and cancellation during interrupted switches in all three animation modes.
