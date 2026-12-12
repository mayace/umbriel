#include "config/config.h"
#include "layout/deck.h"
#include "output/output.h"
#include "overview/overview.h"
#include "server/server.h"
#include "view/view.h"
#include "wlr.h"
#include "workspace/workspace.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace umbriel {

  Workspace::DeckSwitch Workspace::selectDeckTile(int outputWidth) {
    finishDeckMotion();
    auto& deck = static_cast<DeckLayout&>(*m_layout);
    const int before = deck.activeColumn();
    deck.select(m_focusedView);
    deck.setOutputWidth(outputWidth);
    const int after = deck.activeColumn();
    const auto& animation = config().animation;
    if (before < 0
        || before == after
        || !m_active
        || m_inSwitchTransition
        || m_scratchpad
        || !animation.enabled
        || !animation.deck.enabled
        || animation.deck.style == "instant"
        || !m_focusedView
        || !m_focusedView->positioned()) {
      return {};
    }
    return {deck.columns()[static_cast<size_t>(before)].views.front(), after > before ? 1 : -1};
  }

  bool Workspace::tickDeckMotion(double nowMsec) {
    auto& progress = m_deckMotion.progress;
    progress.tick(nowMsec);
    if (progress.animating()
        && config().animation.enabled
        && config().animation.deck.enabled
        && !(m_server->overview() && m_server->overview()->active())) {
      presentDeckMotion();
      return true;
    }
    finishDeckMotion();
    return false;
  }

  void Workspace::startDeckMotion(DeckSwitch change) {
    const auto [outgoing, direction] = change;
    // The layout has already landed. Only presentation moves, never focus, sizing or Deck order.
    for (View* view : {outgoing, m_focusedView}) {
      if (!view->mapped()
          || !view->tiled()
          || view->layoutFullscreen()
          || view->maximizedToEdges()
          || view->presentationSuppressed()
          || view->tiledOpeningActive()) {
        return;
      }
    }
    const auto& settings = config().animation.deck;
    auto& motion = m_deckMotion;
    motion.incoming = m_focusedView;
    motion.outgoing = outgoing;
    motion.slot = presentedTiledBox(outgoing);
    motion.slot.x = m_focusedView->layoutTargetX();
    motion.step = settings.style == "slide" ? direction * m_group->output()->layoutBox().width : 0;
    motion.progress.snap(0.0);
    motion.progress.retarget(1.0, settings.durationMs, settings.curve);
    motion.progress.seedStartMsec(static_cast<double>(m_server->animationClockMsec()));
    motion.incoming->beginLayoutMotion(1.0F);
    motion.outgoing->beginLayoutMotion(-1.0F);
    motion.incoming->raiseToTop();
    presentDeckMotion();
    wlr_output_schedule_frame(m_group->output()->wlr());
  }

  void Workspace::presentDeckMotion() {
    const auto& motion = m_deckMotion;
    const double progress = std::clamp(motion.progress.current(), 0.0, 1.0);
    wlr_box outgoing = motion.slot;
    const int shift = static_cast<int>(std::lround(progress * motion.step));
    outgoing.x -= shift;
    motion.outgoing->presentTiledBox(outgoing);
    if (motion.step == 0) {
      // Source-over already attenuates the tile underneath; fading both would expose the wallpaper.
      motion.incoming->setDeckOpacity(static_cast<float>(progress));
    } else {
      wlr_box incoming = presentedTiledBox(motion.incoming);
      incoming.x += motion.step - shift;
      motion.incoming->presentTiledBox(incoming);
    }
  }

  void Workspace::finishDeckMotion() {
    auto& motion = m_deckMotion;
    if (!motion.incoming) {
      return;
    }
    View* incoming = std::exchange(motion.incoming, nullptr);
    View* outgoing = std::exchange(motion.outgoing, nullptr);
    motion.progress.snap(1.0);
    incoming->setDeckOpacity(1.0F);
    for (View* view : {outgoing, incoming}) {
      if (view->mapped() && m_layout->columnOf(view) >= 0 && !view->layoutFullscreen()) {
        view->completeLayoutMotion(presentedTiledBox(view));
      } else {
        view->endLayoutMotion();
      }
    }
  }

} // namespace umbriel
