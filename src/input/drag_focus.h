#pragma once

#include "server/keyboards.h"
#include "wlr.h"

namespace umbriel {

  // Give a layer keyboard focus without cancelling an active data drag.
  inline void enterLayerPreservingDrag(Keyboards& keyboards, wlr_seat* seat, wlr_surface* surface) {
    if (seat->drag != nullptr) {
      // A drag ignores normal enters, but ending its keyboard grab also tears down its pointer grab.
      keyboards.notifyEnter(surface, Keyboards::Grab::Bypass);
      return;
    }

    // Dismiss any popup grab that would intercept the layer's keyboard enter.
    wlr_seat_keyboard_end_grab(seat);
    keyboards.notifyEnter(surface);
  }

} // namespace umbriel
