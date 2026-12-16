#!/usr/bin/env bash
# Mapping a keyboard-interactive layer must not tear down an active data drag and strand its source.
set -euo pipefail
source "$UMBRIEL_HARNESS_LIB"

readonly DRAG_CLIENT="${UMBRIEL_DRAG_CLIENT:-./build-debug/tests/drag-client}"
readonly POINTER="${UMBRIEL_POINTER_CLIENT:-./build-debug/tests/pointer-client}"
readonly LAYER_CLIENT="${UMBRIEL_LAYER_CLIENT:-./build-debug/tests/layer-client}"
readonly DRAG_LOG="$UMBRIEL_RUNTIME_DIR/source.log"
readonly PANEL_LOG="$UMBRIEL_RUNTIME_DIR/panel.log"

"$DRAG_CLIENT" > "$DRAG_LOG" 2>&1 &
await_events "$DRAG_LOG" ready 1 source

# Keep the initiating button down while the layer maps, then release over empty space.
"$POINTER" 1280 720 mod none move 32 32 press 272 pause 1500 move 640 350 release 272 &
pointer=$!
await_events "$DRAG_LOG" drag-started 1 source
"$LAYER_CLIENT" HEADLESS-1 40 keyboard=on-demand > "$PANEL_LOG" 2>&1 &
await_events "$PANEL_LOG" keyboard-enter 1 panel
if ! kill -0 "$pointer" 2>/dev/null || grep -q '^drag-cancelled$' "$DRAG_LOG"; then
  echo 'drag ended before the panel acquired focus'
  exit 1
fi
wait "$pointer"
await_events "$DRAG_LOG" drag-cancelled 1 source
echo 'layer took focus without preventing drag cancellation on release'
