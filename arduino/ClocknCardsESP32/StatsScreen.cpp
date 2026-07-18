#include "StatsScreen.h"

#include <Arduino.h>
#include <stdio.h>

#include "config.h"

namespace {

constexpr uint16_t kTabIdle = 0x2104;
constexpr uint16_t kTabActive = 0x3C57;
constexpr uint16_t kPanelBg = 0x1082;
constexpr uint16_t kInk = TFT_WHITE;
constexpr uint16_t kMuted = TFT_SILVER;
constexpr uint16_t kAccent = 0xFEA0;

}  // namespace

const char* StatsScreen::tabLabel(Tab tab) {
  switch (tab) {
    case Tab::Solo:
      return "Solo";
    case Tab::Played:
      return "Played";
    case Tab::LostTo:
      return "Lost To";
    case Tab::Multi:
      return "Multi";
    default:
      return "";
  }
}

void StatsScreen::layout() {
  const int16_t w = _display.width();
  const int16_t tabH = 22;
  const int16_t tabY = 28;
  const int16_t tabW = (int16_t)(w / (uint8_t)Tab::Count);

  for (uint8_t i = 0; i < (uint8_t)Tab::Count; i++) {
    _tabs[i] = {(int16_t)(i * tabW), tabY, tabW, tabH};
  }

  _content = {6, (int16_t)(tabY + tabH + 4), (int16_t)(w - 12), 150};
  const int16_t btnY = (int16_t)(_display.height() - 28);
  _resetButton = {6, btnY, 72, 22};
  _backButton = {(int16_t)(w - 70), btnY, 64, 22};
}

void StatsScreen::draw() {
  layout();
  _resetArmed = false;
  _display.fillBackground(TFT_BLACK);
  _display.drawHeader("STATS", nullptr);
  drawTabs();
  drawContent();
  drawFooterButtons();
}

void StatsScreen::drawFooterButtons() const {
  TFT_eSPI& tft = _display.tft();

  const uint16_t resetFill = _resetArmed ? 0xA000 : 0x4208;
  const uint16_t resetEdge = _resetArmed ? TFT_RED : kAccent;
  tft.fillRoundRect(_resetButton.x, _resetButton.y, _resetButton.w,
                    _resetButton.h, 4, resetFill);
  tft.drawRoundRect(_resetButton.x, _resetButton.y, _resetButton.w,
                    _resetButton.h, 4, resetEdge);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(kInk, resetFill);
  tft.drawString(_resetArmed ? "Sure?" : "Reset",
                 (int16_t)(_resetButton.x + _resetButton.w / 2),
                 (int16_t)(_resetButton.y + _resetButton.h / 2), 2);

  tft.fillRoundRect(_backButton.x, _backButton.y, _backButton.w, _backButton.h, 4,
                    0x4208);
  tft.drawRoundRect(_backButton.x, _backButton.y, _backButton.w, _backButton.h, 4,
                    kAccent);
  tft.setTextColor(kInk, 0x4208);
  tft.drawString("Back", (int16_t)(_backButton.x + _backButton.w / 2),
                 (int16_t)(_backButton.y + _backButton.h / 2), 2);
}

void StatsScreen::drawTabs() const {
  TFT_eSPI& tft = _display.tft();
  for (uint8_t i = 0; i < (uint8_t)Tab::Count; i++) {
    const UiRect& r = _tabs[i];
    const bool active = (Tab)i == _tab;
    const uint16_t fill = active ? kTabActive : kTabIdle;
    tft.fillRect(r.x, r.y, r.w, r.h, fill);
    tft.drawRect(r.x, r.y, r.w, r.h, active ? kAccent : TFT_DARKGREY);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(active ? TFT_BLACK : kMuted, fill);
    tft.drawString(tabLabel((Tab)i), (int16_t)(r.x + r.w / 2),
                   (int16_t)(r.y + r.h / 2), 1);
  }
}

void StatsScreen::drawContent() const {
  TFT_eSPI& tft = _display.tft();
  tft.fillRoundRect(_content.x, _content.y, _content.w, _content.h, 4, kPanelBg);
  tft.drawRoundRect(_content.x, _content.y, _content.w, _content.h, 4,
                    TFT_DARKGREY);

  switch (_tab) {
    case Tab::Solo:
      drawSoloTab();
      break;
    case Tab::Played:
      drawRankTab(gameStats().data().rankPlayed, "No ranks played yet");
      break;
    case Tab::LostTo:
      drawRankTab(gameStats().data().rankLostTo, "No losses recorded yet");
      break;
    case Tab::Multi:
      drawMultiTab();
      break;
    default:
      break;
  }
}

void StatsScreen::drawSoloTab() const {
  TFT_eSPI& tft = _display.tft();
  const GameStats::Data& d = gameStats().data();
  const int16_t cx = (int16_t)(_content.x + _content.w / 2);
  const int16_t y0 = (int16_t)(_content.y + 28);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(kMuted, kPanelBg);
  tft.drawString("Solo Career", cx, (int16_t)(_content.y + 10), 2);

  char line[40];
  tft.setTextColor(kAccent, kPanelBg);
  snprintf(line, sizeof(line), "Wins   %lu", (unsigned long)d.soloWins);
  tft.drawString(line, cx, y0, 4);

  tft.setTextColor(kInk, kPanelBg);
  snprintf(line, sizeof(line), "Losses %lu", (unsigned long)d.soloLosses);
  tft.drawString(line, cx, (int16_t)(y0 + 40), 4);

  const uint32_t total = d.soloWins + d.soloLosses;
  tft.setTextColor(kMuted, kPanelBg);
  if (total == 0) {
    tft.drawString("Play a solo game to start tracking", cx,
                   (int16_t)(y0 + 90), 1);
  } else {
    const uint32_t pct = (d.soloWins * 100UL) / total;
    snprintf(line, sizeof(line), "Win rate %lu%%  (%lu games)",
             (unsigned long)pct, (unsigned long)total);
    tft.drawString(line, cx, (int16_t)(y0 + 90), 2);
  }
}

void StatsScreen::drawRankTab(const uint32_t* counts,
                              const char* emptyMsg) const {
  TFT_eSPI& tft = _display.tft();
  uint32_t total = 0;
  uint32_t maxCount = 0;
  for (uint8_t r = 1; r <= 13; r++) {
    total += counts[r];
    if (counts[r] > maxCount) {
      maxCount = counts[r];
    }
  }

  if (total == 0) {
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(kMuted, kPanelBg);
    tft.drawString(emptyMsg, (int16_t)(_content.x + _content.w / 2),
                   (int16_t)(_content.y + _content.h / 2), 2);
    return;
  }

  // Two columns of ranks: A-7 left, 8-K right.
  const int16_t col0 = (int16_t)(_content.x + 10);
  const int16_t col1 = (int16_t)(_content.x + _content.w / 2 + 4);
  const int16_t barMax = (int16_t)(_content.w / 2 - 48);
  const int16_t rowH = 16;
  const int16_t y0 = (int16_t)(_content.y + 8);

  for (uint8_t i = 0; i < 13; i++) {
    const uint8_t rank = (uint8_t)(i + 1);
    const bool right = i >= 7;
    const uint8_t row = right ? (uint8_t)(i - 7) : i;
    const int16_t x = right ? col1 : col0;
    const int16_t y = (int16_t)(y0 + row * rowH);
    const uint32_t n = counts[rank];

    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(kInk, kPanelBg);
    tft.drawString(GameStats::rankLabel(rank), x, y, 1);

    char num[12];
    snprintf(num, sizeof(num), "%lu", (unsigned long)n);
    tft.setTextDatum(TR_DATUM);
    tft.setTextColor(kMuted, kPanelBg);
    tft.drawString(num, (int16_t)(x + 22 + barMax + 18), y, 1);

    const int16_t barW =
        (maxCount > 0) ? (int16_t)((n * (uint32_t)barMax) / maxCount) : 0;
    if (barW > 0) {
      tft.fillRect((int16_t)(x + 18), (int16_t)(y + 3), barW, 8, kAccent);
    }
  }
}

void StatsScreen::drawMultiTab() const {
  TFT_eSPI& tft = _display.tft();
  const GameStats::Data& d = gameStats().data();
  const int16_t left = (int16_t)(_content.x + 10);
  int16_t y = (int16_t)(_content.y + 8);

  char line[48];
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(kAccent, kPanelBg);
  snprintf(line, sizeof(line), "MP  %luW / %luL", (unsigned long)d.mpWins,
           (unsigned long)d.mpLosses);
  tft.drawString(line, left, y, 2);
  y = (int16_t)(y + 22);

  tft.setTextColor(kMuted, kPanelBg);
  tft.drawString("Opponents", left, y, 1);
  y = (int16_t)(y + 14);

  if (d.opponentCount == 0) {
    tft.setTextColor(kMuted, kPanelBg);
    tft.drawString("No multiplayer history yet", left, y, 2);
    return;
  }

  const uint8_t maxRows = 6;
  uint8_t shown = 0;
  for (uint8_t i = 0; i < d.opponentCount && shown < maxRows; i++) {
    const GameStats::OpponentRecord& op = d.opponents[i];
    if (!op.name[0]) {
      continue;
    }
    tft.setTextColor(kInk, kPanelBg);
    tft.setTextDatum(TL_DATUM);
    tft.drawString(op.name, left, y, 1);

    snprintf(line, sizeof(line), "%uW-%uL", op.wins, op.losses);
    tft.setTextDatum(TR_DATUM);
    tft.setTextColor(kMuted, kPanelBg);
    tft.drawString(line, (int16_t)(_content.x + _content.w - 10), y, 1);
    y = (int16_t)(y + 14);
    shown++;
  }

  if (d.opponentCount > maxRows) {
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(kMuted, kPanelBg);
    snprintf(line, sizeof(line), "+%u more", d.opponentCount - maxRows);
    tft.drawString(line, left, y, 1);
  }
}

StatsAction StatsScreen::onTap(int16_t x, int16_t y) {
  if (_backButton.contains(x, y)) {
    _resetArmed = false;
    return StatsAction::Back;
  }

  if (_resetButton.contains(x, y)) {
    if (!_resetArmed) {
      _resetArmed = true;
      drawFooterButtons();
      return StatsAction::None;
    }
    gameStats().reset();
    _resetArmed = false;
    draw();
    return StatsAction::None;
  }

  for (uint8_t i = 0; i < (uint8_t)Tab::Count; i++) {
    if (_tabs[i].contains(x, y)) {
      _resetArmed = false;
      if (_tab != (Tab)i) {
        _tab = (Tab)i;
        draw();
      } else {
        drawFooterButtons();
      }
      return StatsAction::None;
    }
  }

  if (_resetArmed) {
    _resetArmed = false;
    drawFooterButtons();
  }
  return StatsAction::None;
}
