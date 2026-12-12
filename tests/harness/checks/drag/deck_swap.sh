#!/usr/bin/env bash
# harness: outputs=2
# A center drop exchanges the visible Deck tiles, not their neighbors, even at different output scales.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"
cat >> "$UMBRIEL_CONFIG" <<'EOF'
[layout]
mode = "deck"
[animation]
enabled = false
[output.HEADLESS-1]
position = [0, 0]
[output.HEADLESS-2]
position = [1280, 0]
scale = 2
[[window_rule]]
match.title = "^left-"
default_output = "HEADLESS-1"
[[window_rule]]
match.title = "^right-"
default_output = "HEADLESS-2"
EOF
"$UMBRIEL" msg config-reload > /dev/null
for name in right-first right-last left-first left-last; do
  "$UMBRIEL_UNMAP_CLIENT" "$name" 1200 700 > /dev/null 2>&1 &
  if [[ $name == right-first ]]; then peer=$!; fi
  await_window "$name"
done
# Exchange different indices so an append on either side cannot pass both directions.
for name in right-first left-last; do
  "$UMBRIEL" msg window-focus "$(window_by_title "$name" | jq -r .id)" > /dev/null
done
"$UMBRIEL" settle

check_order() {
  "$UMBRIEL" settle
  local windows
  windows=$("$UMBRIEL" windows --json)
  jq -e --arg left "$1" --arg right "$2" --arg action "${3:-swap}" '
    def deck($output): map(select(.output == $output)) | sort_by(.x) | map(.title);
    deck("HEADLESS-1") == ["left-first", $left] and deck("HEADLESS-2") == [$right, "right-last"] and
    any(.[]; .title == $left and .focused and .x < 640 and .x + .w > 640) and
    any(.[]; .title == $right and .focused and .x < 1600 and .x + .w > 1600) and
    ($action == "cancel" or any(.[]; .title == "left-last" and .active))' <<< "$windows" > /dev/null || { echo "$windows"; exit 1; }
}

drag() {
  "$UMBRIEL_POINTER_CLIENT" 1920 720 move "$1" 180 mod logo press 272 move "$2" 180 move "$2" "$3" release 272 mod none
}

check_order left-last right-first
drag 640 1600 180
check_order right-first left-last
drag 1600 640 360
check_order left-last right-first

# Opening an overview cancels the drag, even with a swap preview.
pointer_hold 1920 720 move 640 360 mod logo press 272 move 1600 180 -- release 272 mod none
"$UMBRIEL" msg overview-open > /dev/null
"$UMBRIEL" settle
"$UMBRIEL" msg overview-close > /dev/null
pointer_release
check_order left-last right-first cancel

# Closing the previewed tile must not exchange its newly exposed neighbor instead.
pointer_hold 1920 720 move 640 360 mod logo press 272 move 1600 180 -- release 272 mod none
kill "$peer"
await_window_closed right-first
pointer_release
"$UMBRIEL" settle
window_by_title left-last | jq -e '.output == "HEADLESS-1" and .x >= 0' > /dev/null
window_by_title right-last | jq -e '.output == "HEADLESS-2" and .x >= 1280' > /dev/null

# Moving out of the center before release restores the ordinary move, not a swap.
"$UMBRIEL_POINTER_CLIENT" 1920 720 move 640 360 mod logo press 272 move 1600 180 move 1880 180 release 272 mod none
"$UMBRIEL" settle
for name in left-last right-last; do
  window_by_title "$name" | jq -e '.output == "HEADLESS-2"' > /dev/null
done
