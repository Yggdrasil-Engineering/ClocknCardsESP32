#include "MainMenuScreen.h"

#include "SpriteAssets.h"
#include "config.h"

namespace {

constexpr uint16_t kBtnFill = 0x10A2;      // deep navy panel
constexpr uint16_t kBtnFillHot = 0x2124;   // lifted on press
constexpr uint16_t kTitleInk = 0xFEA0;     // warm gold
constexpr uint16_t kSubtitleInk = 0xC618;  // light grey
constexpr uint16_t kScrim = 0x0841;        // soft dark band behind title

}  // namespace

struct MenuButtonDef {
  const char* line1;
  const char* line2;
  MenuIconId icon;
  uint16_t borderColor;
};

static const MenuButtonDef kButtonDefs[MENU_BUTTON_COUNT] = {
    {"Solo", "Game", ICON_SOLO, 0x5ACB},      // soft blue
    {"Host", "Game", ICON_HOST, 0xFD20},      // amber
    {"Join", "Game", ICON_JOIN, 0x07E0},      // green
    {"Settings", nullptr, ICON_SETTINGS, 0xC618},  // silver
};

static const char* kMenuLabels[MENU_BUTTON_COUNT] = {
    "Solo Game",
    "Host Game",
    "Join Game",
    "Settings",
};

void MainMenuScreen::layoutButtons() {
  // Must run after display.begin() — width() is wrong before TFT init.
  const int16_t screenW = _display.width();
  const int16_t glowPad = 2;
  const int16_t gapX = 10;
  const int16_t gapY = 10;
  const int16_t btnH = 50;
  const int16_t startY = 58;

  const int16_t btnW = (screenW - glowPad * 2 - gapX) / 2;
  const int16_t gridW = btnW * 2 + gapX;
  const int16_t originX = (screenW - gridW) / 2;

  const int16_t xs[MENU_BUTTON_COUNT] = {
      originX,
      originX + btnW + gapX,
      originX,
      originX + btnW + gapX,
  };
  const int16_t ys[MENU_BUTTON_COUNT] = {
      startY,
      startY,
      startY + btnH + gapY,
      startY + btnH + gapY,
  };

  for (uint8_t i = 0; i < MENU_BUTTON_COUNT; i++) {
    _buttons[i].x = xs[i];
    _buttons[i].y = ys[i];
    _buttons[i].w = btnW;
    _buttons[i].h = btnH;
  }

  _footerY = ys[3] + btnH + 14;

  const int16_t screenH = _display.height();
  _statsButton = {(int16_t)(screenW - 36), (int16_t)(screenH - 30), 28, 24};
}

const char* MainMenuScreen::buttonLabel(MenuButtonId id) const {
  if (id >= MENU_BUTTON_COUNT) {
    return "";
  }
  return kMenuLabels[id];
}

bool MainMenuScreen::hitTestStats(int16_t x, int16_t y) const {
  return _statsButton.contains(x, y);
}

void MainMenuScreen::restoreBehind(const UiRect& rect, int16_t pad) const {
  TFT_eSPI& tft = _display.tft();
  const int16_t x = (int16_t)(rect.x - pad);
  const int16_t y = (int16_t)(rect.y - pad);
  const int16_t w = (int16_t)(rect.w + pad * 2);
  const int16_t h = (int16_t)(rect.h + pad * 2);
  if (!sprites().restoreBackground(tft, x, y, w, h)) {
    tft.fillRect(x, y, w, h, TFT_BLACK);
  }
}

void MainMenuScreen::drawStatsButton() const {
  TFT_eSPI& tft = _display.tft();
  tft.fillRoundRect(_statsButton.x, _statsButton.y, _statsButton.w,
                    _statsButton.h, 4, kBtnFill);
  tft.drawRoundRect(_statsButton.x, _statsButton.y, _statsButton.w,
                    _statsButton.h, 4, kTitleInk);
  tft.setTextDatum(MC_DATUM);
  // Transparent text bg so the panel fill shows through cleanly.
  tft.setTextColor(kTitleInk);
  tft.drawString("S", (int16_t)(_statsButton.x + _statsButton.w / 2),
                 (int16_t)(_statsButton.y + _statsButton.h / 2), 2);
  tft.setTextDatum(TL_DATUM);
}

bool MainMenuScreen::hitTest(int16_t x, int16_t y, MenuButtonId& out) const {
  for (uint8_t i = 0; i < MENU_BUTTON_COUNT; i++) {
    const MenuButtonId id = buttonFromIndex(i);
    if (_buttons[id].contains(x, y)) {
      out = id;
      return true;
    }
  }
  return false;
}

void MainMenuScreen::drawButton(MenuButtonId id, uint8_t highlight) {
  if (id >= MENU_BUTTON_COUNT) {
    return;
  }

  // Erase glow halo + button before redraw (needed on bitmap backgrounds).
  restoreBehind(_buttons[id], 3);

  const MenuButtonDef& def = kButtonDefs[id];
  const uint16_t fill = (highlight > 40) ? kBtnFillHot : kBtnFill;
  _display.drawMenuButton(_buttons[id], def.line1, def.line2, def.icon, fill,
                          def.borderColor, TFT_WHITE, 2, highlight);
}

void MainMenuScreen::drawTitle() const {
  TFT_eSPI& tft = _display.tft();
  const int16_t w = _display.width();
  const int16_t cx = (int16_t)(w / 2);

  // Dark title plate — keeps CLOCKN' CARDS readable on busy scene art.
  tft.fillRect(0, 0, w, 50, kScrim);
  tft.drawFastHLine(0, 50, w, kTitleInk);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(kTitleInk);
  tft.drawString("CLOCKN' CARDS", cx, 6, 4);
  tft.setTextColor(kSubtitleInk);
  tft.drawString(CLOCKN_CARDS_VERSION, cx, 32, 1);
  tft.setTextDatum(TL_DATUM);
}

void MainMenuScreen::animateHighlights(bool down, MenuButtonId hotButton) {
  const unsigned long now = millis();
  if (_lastAnimMs == 0) {
    _lastAnimMs = now;
    return;
  }

  unsigned long dt = now - _lastAnimMs;
  _lastAnimMs = now;
  if (dt > 50) {
    dt = 50;
  }

#ifndef HIGHLIGHT_RAMP_MS
#define HIGHLIGHT_RAMP_MS 140
#endif

  const uint16_t step = (uint16_t)255 * dt / HIGHLIGHT_RAMP_MS;

  for (uint8_t i = 0; i < MENU_BUTTON_COUNT; i++) {
    const MenuButtonId id = buttonFromIndex(i);
    const uint8_t target = (down && hotButton == id) ? 255 : 0;
    const uint8_t prev = _highlight[i];

    if (_highlight[i] < target) {
      const uint16_t next = (uint16_t)_highlight[i] + step;
      _highlight[i] = (next >= target) ? target : (uint8_t)next;
    } else if (_highlight[i] > target) {
      _highlight[i] = (step >= _highlight[i]) ? 0
                                              : (uint8_t)(_highlight[i] - step);
    }

    if (_highlight[i] != prev) {
      drawButton(id, _highlight[i]);
    }
  }
}

void MainMenuScreen::updateTouch(bool down, int16_t x, int16_t y) {
  MenuButtonId hotButton = MENU_BUTTON_COUNT;
  if (down) {
    hitTest(x, y, hotButton);
  }
  animateHighlights(down, hotButton);
}

void MainMenuScreen::draw() {
  layoutButtons();

  for (uint8_t i = 0; i < MENU_BUTTON_COUNT; i++) {
    _highlight[i] = 0;
  }
  _lastAnimMs = 0;

  TFT_eSPI& tft = _display.tft();
  if (!sprites().drawBackground(tft, _display.width(), _display.height())) {
    _display.fillBackground(TFT_BLACK);
  }

  drawTitle();

  for (uint8_t i = 0; i < MENU_BUTTON_COUNT; i++) {
    drawButton(buttonFromIndex(i), 0);
  }

  // Footer hint — transparent text over art / soft restore strip.
  restoreBehind({0, (int16_t)(_footerY - 2), _display.width(), 20}, 0);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(kSubtitleInk);
  tft.drawString("Choose an option", (int16_t)(_display.width() / 2), _footerY,
                 2);
  tft.setTextDatum(TL_DATUM);

  drawStatsButton();
}
