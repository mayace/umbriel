#!/usr/bin/env bash
# Pointer events that leave the cursor stationary must not replace a keyboard-selected spread card. Closing the spread
# other than by cancelling activates the highlighted card; Escape cancels it.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"

readonly LEFT_LOG="$UMBRIEL_RUNTIME_DIR/spread-left.log"
readonly RIGHT_LOG="$UMBRIEL_RUNTIME_DIR/spread-right.log"

cat >> "$UMBRIEL_CONFIG" <<'EOF'

[input.focus]
follows_mouse = "off"

[input.cursor]
follows_focus = false

[appearance]
border_width = 0

[animation.dim_unfocused]
dim = 0.25

[animation.overview]
duration_ms = 100

[layout.scrolling]
default_extent_fraction = 0.5

[keybinds]
"Mod+WheelUp" = "window-focus-left"
"Mod+WheelDown" = "window-focus-right"
EOF
"$UMBRIEL" msg config-reload > /dev/null

pointer() {
  "$UMBRIEL_POINTER_CLIENT" 1280 720 "$@"
}

wait_for_windows() {
  for _ in $(seq 60); do
    [[ $("$UMBRIEL" windows --json | jq length) -eq $1 ]] && return
    sleep 0.05
  done
  echo "expected $1 windows: $("$UMBRIEL" windows --json)"
  exit 1
}

expect_focus() {
  if ! "$UMBRIEL" windows --json | jq -e --arg title "$1" 'any(.[]; .title == $title and .focused and .active)' > /dev/null; then
    echo "$2: expected focus on $1: $("$UMBRIEL" windows --json)"
    exit 1
  fi
}

assert_spread_shade() {
  local bright=$1 dim=$2 region live inactive
  local image="$UMBRIEL_RUNTIME_DIR/spread-shade.png"
  grim "$image"
  # The workspace strip occupies the left edge and the full-size cards occupy the grid to its right.
  for region in 176x720+0+0 1088x720+192+0; do
    live=$("$UMBRIEL_PIXEL_PROBE" "$image" count "${bright} > 0.97 && g < 0.02 && ${dim} < 0.02" "$region")
    inactive=$("$UMBRIEL_PIXEL_PROBE" "$image" count "${dim} > 0.65 && ${dim} < 0.95 && g < 0.02 && ${bright} < 0.02" "$region")
    if ((live < 100 || inactive < 100)); then
      echo "Spread shade did not follow selection in $region: bright=$live dim=$inactive"
      return 1
    fi
  done
}

FILL_COLOR=0xFFFF0000 "$UMBRIEL_UNMAP_CLIENT" spread-left 1200 700 > "$LEFT_LOG" 2>&1 &
wait_for_windows 1
FILL_COLOR=0xFF0000FF "$UMBRIEL_UNMAP_CLIENT" spread-right 1200 700 > "$RIGHT_LOG" 2>&1 &
wait_for_windows 2
left_id=$("$UMBRIEL" windows --json | jq -r '.[] | select(.title == "spread-left") | .id')
"$UMBRIEL" msg window-focus "$left_id" > /dev/null
"$UMBRIEL" settle

"$UMBRIEL" msg overview-open spread > /dev/null
"$UMBRIEL" settle
# Two side-by-side cards: keep the pointer over the left card while the arrow selects the right one.
pointer move 350 360
"$UMBRIEL" settle
assert_spread_shade r b
pointer keyboard-only tap 106 # Right
pointer relative 0 0
"$UMBRIEL" settle
assert_spread_shade b r
pointer keyboard-only tap 28 # Enter
"$UMBRIEL" settle
expect_focus spread-right "stationary pointer event replaced keyboard selection"
grim "$UMBRIEL_RUNTIME_DIR/desktop-shade.png"
desktop_dim=$("$UMBRIEL_PIXEL_PROBE" "$UMBRIEL_RUNTIME_DIR/desktop-shade.png" count 'r > 0.65 && r < 0.95 && g < 0.02 && b < 0.02')
if ((desktop_dim < 1000)); then
  echo "closing Spread did not restore desktop dimming: dim=$desktop_dim"
  exit 1
fi
pointer keyboard-only tap 30 # A
await_events "$RIGHT_LOG" 'key 30 1' 1

# A real pointer movement must still select the card under it, even though desktop hover focus is off.
"$UMBRIEL" msg overview-open spread > /dev/null
"$UMBRIEL" settle
pointer relative 1 0
pointer keyboard-only tap 28
"$UMBRIEL" settle
expect_focus spread-left "real pointer motion did not select the hovered card"

# The toggle that dismisses the spread activates the highlighted card, as Enter would.
"$UMBRIEL" msg overview-open spread > /dev/null
"$UMBRIEL" settle
pointer keyboard-only tap 106 # Right
"$UMBRIEL" msg overview-toggle spread > /dev/null
"$UMBRIEL" settle
expect_focus spread-right "overview-toggle did not activate the selected window"

# Escape cancels: the window focused before the spread keeps focus.
"$UMBRIEL" msg overview-open spread > /dev/null
"$UMBRIEL" settle
pointer keyboard-only tap 105 # Left
pointer keyboard-only tap 1 # Escape
"$UMBRIEL" settle
expect_focus spread-right "Escape activated the selected window instead of cancelling"

# A focus moved over IPC while the spread is up does not replace its highlight: closing activates the highlighted card.
"$UMBRIEL" msg overview-open spread > /dev/null
"$UMBRIEL" settle
"$UMBRIEL" msg window-focus "$left_id" > /dev/null
"$UMBRIEL" msg overview-close > /dev/null
"$UMBRIEL" settle
expect_focus spread-right "overview-close restored the IPC focus instead of the highlighted card"

# Deck uses column order, not stacking order, and must never select another workspace's window.
"$UMBRIEL" msg workspace-set-layout deck > /dev/null
"$UMBRIEL" msg workspace-switch --index 2 > /dev/null
"$UMBRIEL_UNMAP_CLIENT" other-workspace 1200 700 > /dev/null 2>&1 &
wait_for_windows 3
"$UMBRIEL" msg workspace-switch --index 1 > /dev/null
"$UMBRIEL" msg window-focus "$left_id" > /dev/null
"$UMBRIEL" settle
"$UMBRIEL" msg overview-open deck > /dev/null
pointer keyboard-only tap 106 tap 1 # Right, Escape
"$UMBRIEL" settle
expect_focus spread-left "Deck cancellation changed focus"
"$UMBRIEL" msg overview-open deck > /dev/null
pointer keyboard-only tap 106 tap 106 tap 28 # Right twice stops at the last tile, Enter commits.
"$UMBRIEL" settle
expect_focus spread-right "Deck navigation left the workspace or used focus order"
"$UMBRIEL" msg window-move-left > /dev/null
"$UMBRIEL" settle
"$UMBRIEL" msg overview-toggle deck > /dev/null
pointer notch 1
"$UMBRIEL" msg overview-toggle deck > /dev/null
"$UMBRIEL" settle
expect_focus spread-left "Deck wheel navigation did not follow reordered columns"

# Reordered Deck: spread-right, spread-left. Only Tab and Shift+Tab wrap.
deck_pick() {
  local expected=$1
  shift
  "$UMBRIEL" msg overview-open deck > /dev/null
  pointer keyboard-only "$@" tap 28
  "$UMBRIEL" settle
  expect_focus "$expected" "Deck selection failed for $*"
}
deck_pick spread-right tap 15 # Tab from the last tile
deck_pick spread-left mod shift tap 15 mod none # Shift+Tab from the first tile
deck_pick spread-right tap 35 tap 35 # h stops at the first tile
deck_pick spread-left tap 38 tap 38 # l stops at the last tile

pointer mod logo notch -1 mod none
"$UMBRIEL" settle
expect_focus spread-right "Mod+WheelUp did not switch tiles directly"
pointer mod logo notch 1 mod none
"$UMBRIEL" settle
expect_focus spread-left "Mod+WheelDown did not switch tiles directly"

# The sixth tile starts a second row. The extra window on workspace 2 is not a Deck candidate.
for i in 3 4 5 6; do
  "$UMBRIEL_UNMAP_CLIENT" "deck-$i" 1200 700 > /dev/null 2>&1 &
  wait_for_windows "$((i + 1))"
done
"$UMBRIEL" settle
deck_pick spread-right tap 37 # k
deck_pick deck-6 tap 36 # j

echo "spread and Deck keyboard selection, cancellation, workspace isolation and wheel navigation verified"
