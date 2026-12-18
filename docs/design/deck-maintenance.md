# Maintaining Deck across upstream changes

[Deck](../user/layout-deck.md) is a built-in layout, not a plugin. Keep policy in the Deck files and use the compositor’s existing lifecycle hooks:

- `src/layout/deck.h` owns selection and tile geometry. Scrolling supplies ordered columns, swaps and snapshots, not viewport movement.
- `src/overview/deck.cpp` builds the local grid in column order, handles Deck keys and attaches icons. `deck_icons.cpp` resolves non-client icons. Spread owns the live cards and navigation; overview owns the shared rendering and input lifecycle. Deck assigns `keybinds.shortcut_keys` (default `1234567890`) by position in `m_spreadOrder`, not by focus history or global shortcut assignments. Match local chords only after global bindings, using the shared shortcut matcher. Keep filtering and grouping local to the selector. Groups use the first member’s slot; only the expanded app ID survives a grid rebuild, not a list of view pointers. Derive badges and their activation targets from the same displayed order without modifying workspace columns.
- `src/workspace/deck_motion.cpp` selects the tile before arrange and animates only presentation after placement. Workspace must finish the transition before either view leaves, the workspace deactivates, or the layout changes. Never retain a released view or leave a partial opacity applied.

When following the [fork’s upstream sync checklist](custom-maintenance.md#upstream-sync-checklist), review the Deck hooks above and preserve upstream behavior for other layouts.

## Regression checks

With a debug build configured from the repository root:

```sh
meson compile -C build-debug
meson test -C build-debug --print-errorlogs
tests/harness/check.sh build-debug/umbriel drag/deck_swap layout/stacking_mode overview/deck_numbers overview/deck_search overview/deck_groups overview/deck_keybinds \
  overview/shortcut_keys overview/spread overview/keybind_actions \
  protocol/xdg_toplevel_icon protocol/xwayland_toplevel_icon animation/tiled animation/fullscreen_open_center
```

Also try `instant`, `crossfade` and `slide` with three tiles. Jump over the middle tile, reverse direction, then interrupt a switch by closing a tile or opening the selector. Confirm the final tile is fully visible, Escape leaves focus unchanged, and switching back to scrolling preserves column order.
