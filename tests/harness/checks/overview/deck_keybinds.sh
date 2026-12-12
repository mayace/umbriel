#!/usr/bin/env bash
# Deck-local chords replace their defaults without taking printable input away from search.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"

"$UMBRIEL" config set animation.enabled false > /dev/null
"$UMBRIEL" msg workspace-set-layout deck > /dev/null

bind() {
  "$UMBRIEL" config set "overview.deck.keybinds.$1" "$2" > /dev/null
}

pick() {
  local expected=$1
  shift
  "$UMBRIEL" settle
  "$UMBRIEL" msg overview-open deck > /dev/null
  "$UMBRIEL_POINTER_CLIENT" 1280 720 keyboard-only "$@"
  "$UMBRIEL" settle
  if ! window_by_title "$expected" | jq -e '.focused and .active' > /dev/null; then
    echo "expected $expected after $*: $("$UMBRIEL" windows --json | jq -c '[.[] | select(.focused) | .title]')"
    exit 1
  fi
}

for name in Alpha Beta Gamma; do
  app=Editor
  if [[ $name == Beta ]]; then app=Browser; fi
  APP_ID=$app "$UMBRIEL_UNMAP_CLIENT" "$name" 1200 700 > /dev/null 2>&1 &
  await_window "$name"
done

bind left '["x"]'
bind right '[]'
bind next '["Ctrl+N"]'
bind previous '["Ctrl+P"]'
bind search '["Ctrl+F"]'
bind exit_search '["Ctrl+U"]'
bind confirm '["F2"]'
bind cancel '["F3"]'
bind collapse_group '["F4"]'
bind shortcut_keys '"abc"'

pick Beta tap 105 tap 35 tap 28 tap 45 tap 60 # Left, h, Return no longer work; x, F2 does.
pick Alpha tap 106 tap 38 mod control tap 25 mod none tap 60 # Disabled Right/l, Ctrl+P.
pick Beta tap 1 mod control tap 49 mod none tap 60 # Escape no longer cancels; Ctrl+N.
pick Beta tap 45 tap 61 # x then F3 cancels.
pick Gamma tap 2 tap 46 # Old 1 ignored; c selects the third window.
pick Beta mod control tap 33 mod none tap 48 tap 18 tap 20 tap 30 tap 60 # Ctrl+F beta F2, not b or a shortcuts.
pick Alpha mod control tap 33 mod none tap 34 mod control tap 22 mod none tap 30 # Ctrl+U exits search.
"$UMBRIEL" config set overview.deck.group_by_app true > /dev/null
pick Beta tap 30 tap 62 tap 48 # a opens Editor; F4 collapses; b selects Browser, not Gamma.

echo "Deck remaps replaced defaults, supported modifiers and preserved search text and group navigation"
