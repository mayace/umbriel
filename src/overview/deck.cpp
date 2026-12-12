#include "config/config.h"
#include "input/shortcut_keysym.h"
#include "output/output.h"
#include "overview/deck_icons.h"
#include "overview/overview.h"
#include "scene/cairo_buffer.h"
#include "scene/color.h"
#include "scene/text_buffer.h"
#include "server/server.h"
#include "view/view.h"
#include "wlr.h"
#include "workspace/workspace.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <glib.h>
#include <string_view>
#include <unordered_map>
#include <xkbcommon/xkbcommon.h>

namespace umbriel {
  namespace {
    std::string_view deckAppId(const View& view) {
      const char* id = view.appId();
      return id && g_utf8_validate(id, -1, nullptr) ? id : "";
    }

    std::string folded(const char* text) {
      if (!text || !g_utf8_validate(text, -1, nullptr)) {
        return {};
      }
      char* value = g_utf8_casefold(text, -1);
      std::string result(value);
      g_free(value);
      return result;
    }
  } // namespace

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

  void Overview::updateDeckQuery(std::optional<std::string> query) {
    m_deckQuery = std::move(query);
    m_spreadLayoutDirty = true;
    applyProgress();
  }

  bool Overview::handleDeckKey(uint32_t keysym, uint32_t rawKeysym, uint32_t modifiers) {
    const auto& deck = config().overview.deck;
    const auto& keys = deck.keybinds;
    const auto matches = [&](const auto& chords) {
      return std::ranges::any_of(chords, [&](const auto& chord) {
        const auto expected = chord.modifiers | (chord.useMod ? m_server->modKey() : 0);
        return matchesShortcutKeysym(expected, chord.keysym, modifiers, keysym, rawKeysym);
      });
    };
    // Plain and shifted text always belongs to the query, even when remapped to a selector action.
    if (m_deckQuery && (modifiers == 0 || modifiers == WLR_MODIFIER_SHIFT)) {
      if (keysym == XKB_KEY_BackSpace) {
        const auto& query = *m_deckQuery;
        if (!query.empty()) {
          const char* last = g_utf8_prev_char(query.data() + query.size());
          updateDeckQuery(std::string(query.data(), last));
        }
        return true;
      }
      if (g_unichar_isprint(xkb_keysym_to_utf32(keysym))) {
        char text[8]{};
        if (xkb_keysym_to_utf8(keysym, text, sizeof(text)) > 0) {
          updateDeckQuery(*m_deckQuery + text);
        }
        return true;
      }
    }
    if (deckSearching() && matches(keys.exitSearch)) {
      updateDeckQuery(std::nullopt);
      return true;
    }
    if (matches(keys.search)) {
      if (deckSearching()) {
        return handleSpreadKey(XKB_KEY_Tab);
      }
      updateDeckQuery(std::string{});
      return true;
    }
    if (!deckSearching() && !m_deckGroup.empty() && matches(keys.collapseGroup)) {
      m_deckGroup.clear();
      m_spreadLayoutDirty = true;
      applyProgress();
      return true;
    }
    if (matches(keys.cancel)) {
      return handleSpreadKey(XKB_KEY_Escape);
    }
    if (matches(keys.confirm)) {
      return (deckSearching() && m_spreadOrder.empty()) || handleSpreadKey(XKB_KEY_Return);
    }
    if (matches(keys.closeWindow)) {
      return deckSearching() || handleSpreadKey(XKB_KEY_Delete);
    }
    if (matches(keys.left)) {
      return handleSpreadKey(XKB_KEY_Left);
    }
    if (matches(keys.right)) {
      return handleSpreadKey(XKB_KEY_Right);
    }
    if (matches(keys.up)) {
      return handleSpreadKey(XKB_KEY_Up);
    }
    if (matches(keys.down)) {
      return handleSpreadKey(XKB_KEY_Down);
    }
    if (matches(keys.next)) {
      return handleSpreadKey(XKB_KEY_Tab);
    }
    if (matches(keys.previous)) {
      return handleSpreadKey(XKB_KEY_ISO_Left_Tab);
    }
    if (deckSearching() || !deck.numberedShortcuts || (modifiers != 0 && modifiers != WLR_MODIFIER_SHIFT)) {
      return false;
    }
    // Match the displayed character, including digits produced by the numeric keypad.
    const auto symbol = xkb_keysym_to_utf32(xkb_keysym_to_lower(keysym));
    const auto& labels = keys.shortcutKeys;
    const auto match = std::ranges::find_if(labels, [symbol](char label) {
      return static_cast<uint32_t>(g_ascii_tolower(label)) == symbol;
    });
    if (match == labels.end()) {
      return false;
    }
    if (m_spreadLayoutDirty) {
      refreshDeckLayout();
    }
    const auto index = static_cast<size_t>(match - labels.begin());
    if (index < m_spreadOrder.size()) {
      Card* card = m_spreadOrder[index];
      View* view = card->view;
      if (view->mapped() && !expandDeckGroup(card)) {
        closeToWorkspace(view->workspace(), view, true);
      }
    }
    return true;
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

  void Overview::renderDeckPrompt(OutputState& state, int x, int y, int width, int height) {
    if (state.deckPrompt) {
      wlr_scene_node_destroy(&state.deckPrompt->node);
      state.deckPrompt = nullptr;
    }
    if (width <= 0 || height <= 0) {
      return;
    }
    const auto content = m_deckQuery
        ? std::format("<b>{}:</b> {}▏", m_spreadOrder.empty() ? "No matches" : "I-search", escapeMarkup(*m_deckQuery))
        : std::format("<b>{}</b> · {}", escapeMarkup(m_deckGroup), m_spreadOrder.size());
    auto text = renderTextBuffer({
        .markup = std::format("<span foreground='{}'>{}</span>", rgbaHex(config().colors.textPrimary), content),
        .font = config().appearance.titleBar.font,
        .maxWidth = width,
        .padding = 0,
        .scale = std::ceil(state.output->wlr()->scale),
        .ellipsize = true,
        .bgA = 0.0,
    });
    if (!text.buffer) {
      return;
    }
    state.deckPrompt = wlr_scene_buffer_create(state.tree, text.buffer);
    wlr_buffer_drop(text.buffer);
    if (auto* prompt = state.deckPrompt) {
      prompt->point_accepts_input = [](wlr_scene_buffer*, double*, double*) { return false; };
      wlr_scene_buffer_set_dest_size(prompt, text.logicalWidth, text.logicalHeight);
      wlr_scene_node_set_position(
          &prompt->node, x + (width - text.logicalWidth) / 2, y + (height - text.logicalHeight) / 2
      );
    }
  }

  bool Overview::expandDeckGroup(Card* card) {
    if (!card || card->deckGroupSize < 2) {
      return false;
    }
    m_deckGroup = deckAppId(*card->view);
    m_spreadSelected = card->view;
    m_spreadLayoutDirty = true;
    applyProgress();
    return true;
  }

  void Overview::groupDeckCards() {
    if (!m_deckGroup.empty()) {
      const auto member = [this](const Card* card) { return deckAppId(*card->view) == m_deckGroup; };
      if (std::ranges::any_of(m_spreadOrder, member)) {
        std::erase_if(m_spreadOrder, [&](const Card* card) { return !member(card); });
        return;
      }
      m_deckGroup.clear(); // The last member closed while expanded.
    }

    // Reserve the first occurrence's slot. Use the selected member as the preview without moving that slot.
    std::unordered_map<std::string_view, size_t> slots;
    std::vector<Card*> groups;
    for (Card* card : m_spreadOrder) {
      const auto id = deckAppId(*card->view);
      if (id.empty()) {
        groups.push_back(card);
        continue;
      }
      const auto [slot, first] = slots.try_emplace(id, groups.size());
      if (first) {
        groups.push_back(card);
        continue;
      }
      Card*& preview = groups[slot->second];
      ++preview->deckGroupSize;
      if (card->view == m_spreadSelected) {
        card->deckGroupSize = preview->deckGroupSize;
        preview = card;
      }
    }
    m_spreadOrder = std::move(groups);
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
      card->deckGroupSize = 1;
    }
    const auto query = m_deckQuery ? folded(m_deckQuery->c_str()) : std::string{};
    // Stacking order and focus history must not affect the order of the selector.
    if (hasDeckTiles(workspace)) {
      for (const Column& column : workspace->layout().columns()) {
        if (Card* card = findCard(column.views.front())) {
          if (!query.empty()
              && !folded(card->view->title()).contains(query)
              && !folded(card->view->appId()).contains(query)) {
            continue;
          }
          m_spreadOrder.push_back(card);
        }
      }
    }
    if (!config().overview.deck.groupByApp) {
      m_deckGroup.clear();
    } else if (!deckSearching()) {
      groupDeckCards();
    }
    for (Card* card : m_spreadOrder) {
      card->spread.included = true;
    }
    const size_t count = m_spreadOrder.size();
    wlr_scene_rect* panel = state->backgroundTint;
    wlr_scene_node_set_enabled(&panel->node, count != 0 || deckSearching());
    if (count == 0 && !deckSearching()) {
      m_spreadSelected = nullptr;
      renderDeckPrompt(*state, 0, 0, 0, 0);
      return;
    }
    if (std::ranges::none_of(m_spreadOrder, [this](const Card* card) { return card->view == m_spreadSelected; })) {
      m_spreadSelected = count ? m_spreadOrder.front()->view : nullptr;
    }
    const wlr_box area = workspace->usableArea();
    using Deck = Config::Overview::Deck;
    const auto& deck = config().overview.deck;
    const size_t columns = deck.maxColumns ? static_cast<size_t>(*deck.maxColumns)
                                           : std::max<size_t>(5, static_cast<size_t>(std::ceil(std::sqrt(count))));
    // An empty result still needs one cell's width for the prompt, but no preview rows.
    m_spreadColumns = std::max<size_t>(1, std::min(count, columns));
    const double rows = static_cast<double>((count + m_spreadColumns - 1) / m_spreadColumns);
    const double width = std::min<double>(deck.previewWidth, 0.88 * area.width / static_cast<double>(m_spreadColumns));
    const double promptHeight = deckSearching() || !m_deckGroup.empty() ? std::min(36.0, area.height * 0.2) : 0.0;
    const double rowLimit = (0.75 * area.height - promptHeight) / std::max(1.0, rows);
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
    const double gridHeight = height * rows + promptHeight;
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
    renderDeckPrompt(
        *state, static_cast<int>(x), static_cast<int>(y), static_cast<int>(gridWidth), static_cast<int>(promptHeight)
    );
    for (size_t i = 0; i < count; ++i) {
      // Numbers belong to positions, not windows. Reassign on every grid change, even a pure reorder.
      Card& card = *m_spreadOrder[i];
      std::string label;
      if (!deckSearching() && deck.numberedShortcuts && deck.showNumbers && i < deck.keybinds.shortcutKeys.size()) {
        label = deck.keybinds.shortcutKeys[i];
      }
      if (card.deckGroupSize > 1) {
        label += std::format("{}×{}", label.empty() ? "" : "  ", card.deckGroupSize);
      }
      if (card.shortcut != label) {
        card.shortcut = label;
        renderCardShortcut(card);
      }
      auto& spread = card.spread;
      spread.cell = {
          x + static_cast<double>(i % m_spreadColumns) * width + gap,
          y
              + promptHeight
              + static_cast<double>(i / m_spreadColumns) * height
              + gap
              + (deck.captionPosition == Deck::Caption::Above ? m_deckCaptionSpace : 0),
          width - 2 * gap, height - 2 * gap - m_deckCaptionSpace
      };
      spread.cellFrom = spread.cell;
    }
  }

} // namespace umbriel
