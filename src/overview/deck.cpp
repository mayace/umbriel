#include "config/config.h"
#include "output/output.h"
#include "overview/deck_icons.h"
#include "overview/overview.h"
#include "scene/cairo_buffer.h"
#include "scene/color.h"
#include "server/server.h"
#include "view/view.h"
#include "wlr.h"
#include "workspace/workspace.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <xkbcommon/xkbcommon.h>

namespace umbriel {
  namespace {
    constexpr std::string_view kDeckNumbers = "1234567890";
  }

  bool Overview::hasDeckTiles(const Workspace* workspace) {
    return workspace && workspace->layoutMode() == LayoutMode::Deck && !workspace->layout().columns().empty();
  }

  Output* Overview::deckOutput() const {
    // The keyboard-driven selector belongs on the focused output, even when the mouse is elsewhere.
    Output* output = m_server->focusedOutput();
    if (!output) {
      output = m_server->outputFromWlr(m_server->preferredOutput());
    }
    const auto* group = output ? output->workspaceGroup() : nullptr;
    return group && hasDeckTiles(group->active()) ? output : nullptr;
  }

  bool Overview::handleDeckKey(uint32_t keysym) {
    // Both the number row and the numeric keypad produce digit characters.
    const auto digit = xkb_keysym_to_utf32(keysym);
    if (config().overview.deck.numberedShortcuts && digit >= '0' && digit <= '9') {
      if (m_spreadLayoutDirty) {
        refreshDeckLayout();
      }
      const size_t index = kDeckNumbers.find(static_cast<char>(digit));
      if (index < m_spreadOrder.size()) {
        View* view = m_spreadOrder[index]->view;
        if (view->mapped()) {
          closeToWorkspace(view->workspace(), view, true);
        }
      }
      return true;
    }
    switch (xkb_keysym_to_lower(keysym)) {
    case XKB_KEY_h:
      return handleSpreadKey(XKB_KEY_Left);
    case XKB_KEY_j:
      return handleSpreadKey(XKB_KEY_Down);
    case XKB_KEY_k:
      return handleSpreadKey(XKB_KEY_Up);
    case XKB_KEY_l:
      return handleSpreadKey(XKB_KEY_Right);
    default:
      return handleSpreadKey(keysym);
    }
  }

  int Overview::deckCaptionY(const Card& card, int pillHeight) const {
    const auto& cell = card.spread.cell;
    if (config().overview.deck.captionPosition == Config::Overview::Deck::Caption::Above) {
      return static_cast<int>(std::lround(cell.y)) - card.box.y - m_deckCaptionSpace;
    }
    return static_cast<int>(std::lround(cell.y + cell.height)) - card.box.y + m_deckCaptionSpace - pillHeight;
  }

  void Overview::ensureDeckIcon(Card& card) {
    auto& controls = card.controls;
    const auto& overview = config().overview;
    if (controls.appIcon || !overview.deck.showIcons.value_or(overview.titles)) {
      return;
    }
    const int iconSize = overview.deck.iconSize;
    const View& view = *card.view;
    wlr_buffer* buffer = view.lockIconBuffer();
    const bool clientIcon = buffer != nullptr;
    if (!clientIcon) {
      if (!m_deckIcons) {
        m_deckIcons = std::make_unique<DeckIcons>(iconSize);
      }
      const char* appId = view.appId();
      if (auto* surface = m_deckIcons->lookup(view.iconName(), appId != nullptr ? appId : "")) {
        buffer = createCairoBuffer(surface);
      }
    }
    if (!buffer) {
      return;
    }
    controls.appIcon = wlr_scene_buffer_create(controls.tree, buffer);
    if (auto* icon = controls.appIcon) {
      icon->point_accepts_input = [](wlr_scene_buffer*, double*, double*) { return false; };
      const double factor = static_cast<double>(iconSize) / std::max(buffer->width, buffer->height);
      wlr_scene_buffer_set_dest_size(
          icon, std::max(1, static_cast<int>(std::lround(buffer->width * factor))),
          std::max(1, static_cast<int>(std::lround(buffer->height * factor)))
      );
    }
    if (clientIcon) {
      wlr_buffer_unlock(buffer);
    } else {
      wlr_buffer_drop(buffer);
    }
  }

  void Overview::onViewIconChanged(View* view) {
    if (!m_deck || !m_active) {
      return;
    }
    if (Card* card = findCard(view); card && card->controls.appIcon) {
      wlr_scene_node_destroy(&card->controls.appIcon->node);
      card->controls.appIcon = nullptr;
      m_cardPresentationDirty = true;
      wlr_output_schedule_frame(m_spreadOutput->wlr());
    }
  }

  void Overview::refreshDeckLayout() {
    m_spreadLayoutDirty = false;
    m_spreadOrder.clear();
    OutputState* state = stateFor(m_spreadOutput);
    if (state == nullptr) {
      return;
    }
    Workspace* workspace = state->output->workspaceGroup()->active();
    for (const auto& card : state->cards) {
      card->spread.included = false;
    }
    // Stacking order and focus history must not affect the order of the selector.
    if (hasDeckTiles(workspace)) {
      for (const Column& column : workspace->layout().columns()) {
        if (Card* card = findCard(column.views.front())) {
          card->spread.included = true;
          m_spreadOrder.push_back(card);
        }
      }
    }
    const size_t count = m_spreadOrder.size();
    wlr_scene_rect* panel = state->backgroundTint;
    wlr_scene_node_set_enabled(&panel->node, count != 0);
    if (count == 0) {
      m_spreadSelected = nullptr;
      return;
    }
    if (std::ranges::none_of(m_spreadOrder, [this](const Card* card) { return card->view == m_spreadSelected; })) {
      m_spreadSelected = m_spreadOrder.front()->view;
    }
    const wlr_box area = workspace->usableArea();
    using Deck = Config::Overview::Deck;
    const auto& deck = config().overview.deck;
    const size_t columns = deck.maxColumns ? static_cast<size_t>(*deck.maxColumns)
                                           : std::max<size_t>(5, static_cast<size_t>(std::ceil(std::sqrt(count))));
    m_spreadColumns = std::min(count, columns);
    const double rows = static_cast<double>((count + m_spreadColumns - 1) / m_spreadColumns);
    const double width = std::min<double>(deck.previewWidth, 0.88 * area.width / static_cast<double>(m_spreadColumns));
    const double rowLimit = 0.75 * area.height / rows;
    // Keep at least half of a crowded row for the live preview.
    m_deckCaptionSpace = deckCaptionSpace();
    if (m_deckCaptionSpace > rowLimit / 2) {
      m_deckCaptionSpace = 0;
    }
    const double height = std::min(width * 0.62 + m_deckCaptionSpace, rowLimit);
    // Each cell contributes half the requested gap. Scale it down on short rows as before.
    const double previewHeight = height - m_deckCaptionSpace;
    const double gap = std::min(
        {deck.gap / 2.0 * std::min(1.0, previewHeight / 80.0), previewHeight * 0.25, width * 0.25, area.width * 0.03,
         area.height * 0.06}
    );
    const double gridWidth = width * static_cast<double>(m_spreadColumns);
    const double gridHeight = height * rows;
    const auto offset = [gap](double free, bool start, bool end) {
      const double inset = std::min(free / 2, gap + 16);
      return start ? inset : end ? free - inset : free / 2;
    };
    const auto pos = deck.position;
    const double x = area.x + offset(area.width - gridWidth, pos == Deck::Position::Left, pos == Deck::Position::Right);
    const double y =
        area.y + offset(area.height - gridHeight, pos == Deck::Position::Top, pos == Deck::Position::Bottom);
    auto color = config().colors.overview.backgroundTint;
    color[3] = static_cast<float>(deck.backgroundOpacity);
    std::array<float, 4> background{};
    premultiplied(background.data(), color, 1.0F);
    wlr_scene_rect_set_color(panel, background.data());
    wlr_scene_rect_set_corner_radius(
        panel, std::min(deck.cornerRadius, static_cast<int>(std::min(gridWidth, gridHeight) / 2 + gap))
    );
    wlr_scene_node_set_position(&panel->node, static_cast<int>(x - gap), static_cast<int>(y - gap));
    wlr_scene_rect_set_size(panel, static_cast<int>(gridWidth + 2 * gap), static_cast<int>(gridHeight + 2 * gap));
    for (size_t i = 0; i < count; ++i) {
      // Numbers belong to positions, not windows. Reassign on every grid change, even a pure reorder.
      Card& card = *m_spreadOrder[i];
      const auto label = deck.numberedShortcuts && deck.showNumbers && i < kDeckNumbers.size()
          ? kDeckNumbers.substr(i, 1)
          : std::string_view{};
      if (card.shortcut != label) {
        card.shortcut = label;
        renderCardShortcut(card);
      }
      auto& spread = card.spread;
      spread.cell = {
          x + static_cast<double>(i % m_spreadColumns) * width + gap,
          y
              + static_cast<double>(i / m_spreadColumns) * height
              + gap
              + (deck.captionPosition == Deck::Caption::Above ? m_deckCaptionSpace : 0),
          width - 2 * gap, height - 2 * gap - m_deckCaptionSpace
      };
      spread.cellFrom = spread.cell;
    }
  }

} // namespace umbriel
