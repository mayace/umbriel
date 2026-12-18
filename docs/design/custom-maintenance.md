# Maintaining Umbriel customizations

Use this index on `deck-layout`. Keep feature-specific details beside their owners. See [DEPLOY.md](../../DEPLOY.md) for the separate install and uninstall process.

## Implemented changes

- **Deck layout, selector and motion:** [Deck maintenance](deck-maintenance.md) owns integration points and regression checks. See the [Deck plan](deck-layout-plan.md) for phase history. For cross-output drops, review `src/workspace/drop_target.h` and `src/input/cursor_grab.cpp` alongside Deck swap behavior.
- **Layout scope and indicator:** `src/config/keybind_parse.cpp` and `src/server/actions.cpp` handle workspace, output and global choices. `src/osd/layout_indicator.cpp` selects the scope-specific indicator colors. Preserve the default scope when callers omit it.
- **Workspace position:** `focusWindowFromNavigation` in `src/server/actions.cpp` announces successful navigation, not passive focus changes. `appearance.position_indicator` (default `true`) controls only the native badge in `src/osd/layout_indicator.cpp`. `src/server/overlays.h` keeps the position and layout timers independent. Check rapid reversals, single columns, floats and stacked rows; the bottom badge must not intercept clicks.
- **Position IPC:** `src/layout/column_position.h` supplies both the badge and `windowEntry` in `src/server/ipc_commands.cpp`. Follow `windows` snapshots by workspace ID and `focused`, not array order. Deck tiles and Scrolling columns use zero-based `column` with `column_count`; rows and tabs share a position. Other windows report `-1` and `0`. Check `session/ipc_state` for focus and reorder events with the badge disabled, and `layout/tabbed_columns` for shared positions.
- **Native navigation handle:** `appearance.navigation_handle` defaults to `false`. Each output owns a `NavigationHandle` (`src/osd/navigation_handle.cpp`). Refresh after layout in `Output::handleFrame`; preserve binding and grab priority in `src/input/cursor{,_button}.cpp`. Only the 96 × 8 logical pixel bottom-center gap target accepts input, not the expanded label. `overview/navigation_handle` covers opt-in, wheel limits, Deck/Spread selection, fullscreen and gap changes. Check output unplug, lock and hover on desktop.
- **Layer focus during data drags:** `src/layer/layer_surface.cpp` uses `src/input/drag_focus.h` to preserve the active drag when transferring keyboard focus. Reuse `LayerSurface::focus()` rather than bypassing this path.
- **Move a window by ID:** `src/server/action_request.cpp`, `src/config/keybind_parse.cpp` and `src/server/actions.cpp` handle `--window` for workspace moves. Keep CLI completion, the cheatsheet and [action signatures](../user/actions.md) aligned. An omitted ID still targets the focused window; an invalid ID must not move it instead.

## Focus on keyboard enable

`focus_on_enable` is an optional `[[layer_rule]]` boolean, off by default. Match the exact namespace of a persistent layer. Example for a hypothetical launcher:

```toml
[[layer_rule]]
match.namespace = "^example-launcher$"
match.layer = "bottom"
focus_on_enable = true
```

- `src/config/{config.h,fields_rules.cpp,resolve.cpp}` define and merge the rule. `src/server/ipc_commands.cpp` exposes its resolved value per surface in `umbriel layers --json`. Missing or false means callers should retain their fallback. Remove the rule and reload to disable; this does not revoke existing focus.
- `src/layer/layer_surface.{h,cpp}` tracks the prior mode. Only a mapped `none` → `on_demand` transition may claim the idle seat on the preferred output. `focusedOutput()` is null on an idle seat. Repeated commits and rule reloads never request focus. Existing owners, keyboard grabs, drags, lock, overview and exclusive layers block acquisition. Map-time policy is unchanged.
- Dashboard integration still needs Noctalia to select the interactive connector. A two-output headless check using the experimental host verified transfers in both directions and terminal focus recovery. Before deployment, check physical reconnects, lock/unlock, overview and active grabs during transitions.

## Upstream sync checklist

Start on `deck-layout` with a clean working tree and all custom changes committed. Keep `main` free of custom commits. Check both sides since their common ancestor before integrating:

```sh
git status -sb
git fetch origin
git log --oneline HEAD..origin/main
git diff --stat HEAD...origin/main
git diff --stat origin/main...HEAD
git merge-tree --write-tree HEAD origin/main
```

`merge-tree` previews a merge without touching the working tree or index. Review overlapping changes even if it reports no conflicts, especially focus, scene lifetimes, input dispatch, configuration and build dependencies.

Compare upstream behavior before carrying patches forward. If upstream replaces a feature, verify its callers and tests before removing the local hook. Keep changes to shared input and focus paths independently reviewable.

Once approved, run `git merge origin/main` on `deck-layout`. Resolve conflicts using the feature ownership notes above, then run the regression checks below.

## Regression checks

Run the [Deck checks](deck-maintenance.md#regression-checks) for Deck changes. For the other implemented features, run the relevant checks from the repository root:

```sh
meson compile -C build-debug
meson test -C build-debug --print-errorlogs
tests/harness/check.sh build-debug/umbriel layout/layout_scopes layout/scrolling layout/tabbed_columns overview/spread_keyboard_selection overview/navigation_handle \
  drag/data_drag_layer_focus workspace/window_move_by_id rule/layer_focus_on_enable session/ipc_state
```
