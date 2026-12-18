#!/usr/bin/env bash
# An opt-in gap control routes wheel and click actions without changing the normal bindings or crossing strip edges.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"

pointer() { "$UMBRIEL_POINTER_CLIENT" 1280 720 "$@"; }
expect_column() {
  "$UMBRIEL" settle
  local actual
  actual=$("$UMBRIEL" focused-window --json | jq -r '.column')
  [[ $actual == "$1" ]] || { echo "expected column $1, got $actual after $2"; exit 1; }
}

"$UMBRIEL" config set animation.enabled false > /dev/null
"$UMBRIEL" config set appearance.position_indicator false > /dev/null
"$UMBRIEL" config set layout.gap 8 > /dev/null
"$UMBRIEL" msg workspace-set-layout deck > /dev/null
for title in first second third; do
  "$UMBRIEL_UNMAP_CLIENT" "$title" 600 400 > /dev/null 2>&1 &
  await_window "$title"
done
"$UMBRIEL" settle
pointer move 640 716 notch -1
expect_column 2 'disabled handle'
"$UMBRIEL" config set appearance.navigation_handle true > /dev/null
"$UMBRIEL" settle
pointer move 300 716 notch -1
expect_column 2 'wheel outside the handle'
pointer move 640 716 notch -1
expect_column 1 'wheel up'
pointer notch 1 notch 1
expect_column 2 'wheel down at the boundary'

readonly log="$UMBRIEL_RUNTIME_DIR/handle-overview.jsonl"
"$UMBRIEL" subscribe overview > "$log" &
await_lines "$log" '.*overview' 1
pointer click 272
await_lines "$log" '.*"mode":"deck".*"open":true' 1
"$UMBRIEL" msg overview-close > /dev/null
"$UMBRIEL" msg workspace-set-layout scrolling > /dev/null
"$UMBRIEL" msg column-focus-last > /dev/null
"$UMBRIEL" settle
pointer move 640 716 notch -1
expect_column 1 'Scrolling wheel navigation'
pointer click 272
await_lines "$log" '.*"mode":"spread".*"open":true' 1
"$UMBRIEL" msg overview-close > /dev/null
"$UMBRIEL" settle
"$UMBRIEL" msg column-focus-last > /dev/null
"$UMBRIEL" msg window-toggle-fullscreen > /dev/null
"$UMBRIEL" settle
pointer move 640 716 notch -1
expect_column 2 'fullscreen'
"$UMBRIEL" msg window-toggle-fullscreen > /dev/null
"$UMBRIEL" settle
"$UMBRIEL" config set layout.gap 0 > /dev/null
"$UMBRIEL" settle
pointer move 640 716 notch -1
expect_column 2 'no gap'
"$UMBRIEL" config set layout.gap 8 > /dev/null
"$UMBRIEL" settle
pointer move 640 716 notch -1
expect_column 1 'gap restored'
"$UMBRIEL" config unset appearance.navigation_handle > /dev/null
pointer notch -1
expect_column 1 'disabled at runtime'
echo 'navigation handle respected opt-in, gap and strip limits and opened Deck and Spread'
