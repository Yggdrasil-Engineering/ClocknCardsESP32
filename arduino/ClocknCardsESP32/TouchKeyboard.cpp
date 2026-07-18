#include "TouchKeyboard.h"

#include <string.h>

static const char kRow1[] = "QWERTYUIOP";
static const char kRow2[] = "ASDFGHJKL";
static const char kRow3[] = "ZXCVBNM";

static constexpr int16_t kKeyW = 28;
static constexpr int16_t kKeyH = 28;
static constexpr int16_t kGap = 2;
static constexpr int16_t kStride = kKeyW + kGap;

static constexpr int16_t kTfX = 20;
static constexpr int16_t kTfY = 36;
static constexpr int16_t kTfW = 280;
static constexpr int16_t kTfH = 32;

static constexpr int16_t kRow1Y = 78;
static constexpr int16_t kRow2Y = 110;
static constexpr int16_t kRow3Y = 142;
static constexpr int16_t kCtrlY = 182;
static constexpr int16_t kCtrlH = 34;

static constexpr int16_t kRow1X = 11;
static constexpr int16_t kRow2X = 11;

// Row 3: [shift(42)] gap [Z X C V B N M]
static constexpr int16_t kShiftX = 11;
static constexpr int16_t kShiftW = 42;
static constexpr int16_t kRow3X = kShiftX + kShiftW + kGap;

static constexpr int16_t kCancelX = 14;
static constexpr int16_t kCancelW = 80;
static constexpr int16_t kSpaceX = 100;
static constexpr int16_t kSpaceW = 120;
static constexpr int16_t kDoneX = 226;
static constexpr int16_t kDoneW = 80;

void TouchKeyboard::begin(const char* initialText) {
  _textLen = 0;
  _text[0] = '\0';
  _shift = true;
  if (initialText) {
    strncpy(_text, initialText, kMaxInputLen);
    _text[kMaxInputLen] = '\0';
    _textLen = (uint8_t)strlen(_text);
  }
}

void TouchKeyboard::drawKey(int16_t x, int16_t y, int16_t w, int16_t h,
                            const char* label, uint16_t bg, uint16_t border) {
  _tft.fillRoundRect(x, y, w, h, 4, bg);
  _tft.drawRoundRect(x, y, w, h, 4, border);
  _tft.setTextDatum(MC_DATUM);
  _tft.setTextColor(TFT_WHITE, bg);
  _tft.drawString(label, (int16_t)(x + w / 2), (int16_t)(y + h / 2), 2);
}

void TouchKeyboard::drawShiftKey() {
  uint16_t bg = _shift ? 0x0320 : 0x2104;
  uint16_t border = _shift ? TFT_GREEN : 0x6B6D;
  drawKey(kShiftX, kRow3Y, kShiftW, kKeyH, _shift ? "^AB" : "^ab", bg, border);
}

void TouchKeyboard::drawTextField() {
  _tft.fillRoundRect(kTfX, kTfY, kTfW, kTfH, 6, 0x0841);
  _tft.drawRoundRect(kTfX, kTfY, kTfW, kTfH, 6, TFT_WHITE);

  _tft.setTextDatum(MC_DATUM);
  char display[kMaxInputLen + 2];
  if (_textLen > 0) {
    if (_textLen < kMaxInputLen) {
      snprintf(display, sizeof(display), "%s_", _text);
    } else {
      strncpy(display, _text, sizeof(display) - 1);
      display[sizeof(display) - 1] = '\0';
    }
    _tft.setTextColor(TFT_WHITE, 0x0841);
  } else {
    strcpy(display, "_");
    _tft.setTextColor(TFT_DARKGREY, 0x0841);
  }
  _tft.drawString(display, (int16_t)(kTfX + kTfW / 2),
                  (int16_t)(kTfY + kTfH / 2), 4);
  _tft.setTextDatum(TL_DATUM);
}

void TouchKeyboard::draw() {
  _tft.fillScreen(TFT_BLACK);

  _tft.setTextDatum(TC_DATUM);
  _tft.setTextColor(TFT_ORANGE, TFT_BLACK);
  _tft.drawString("ENTER NAME", 160, 8, 4);
  _tft.setTextDatum(TL_DATUM);

  drawTextField();

  char label[2] = {0, 0};

  // Row 1: QWERTYUIOP
  for (uint8_t i = 0; i < 10; i++) {
    int16_t x = (int16_t)(kRow1X + i * kStride);
    label[0] = kRow1[i];
    drawKey(x, kRow1Y, kKeyW, kKeyH, label, 0x2104, 0x6B6D);
  }

  // Row 2: ASDFGHJKL + backspace
  for (uint8_t i = 0; i < 9; i++) {
    int16_t x = (int16_t)(kRow2X + i * kStride);
    label[0] = kRow2[i];
    drawKey(x, kRow2Y, kKeyW, kKeyH, label, 0x2104, 0x6B6D);
  }
  drawKey((int16_t)(kRow2X + 9 * kStride), kRow2Y, kKeyW, kKeyH,
          "<", 0x4000, 0xF800);

  // Row 3: shift + ZXCVBNM
  drawShiftKey();
  for (uint8_t i = 0; i < 7; i++) {
    int16_t x = (int16_t)(kRow3X + i * kStride);
    label[0] = kRow3[i];
    drawKey(x, kRow3Y, kKeyW, kKeyH, label, 0x2104, 0x6B6D);
  }

  // Control row
  drawKey(kCancelX, kCtrlY, kCancelW, kCtrlH, "CANCEL", 0x2104, TFT_RED);
  drawKey(kSpaceX, kCtrlY, kSpaceW, kCtrlH, "SPACE", 0x2104, 0x6B6D);
  drawKey(kDoneX, kCtrlY, kDoneW, kCtrlH, "DONE", 0x2104, TFT_GREEN);
}

void TouchKeyboard::appendChar(char c) {
  if (_textLen >= kMaxInputLen) return;
  if (!_shift && c >= 'A' && c <= 'Z') {
    c = (char)(c - 'A' + 'a');
  }
  _text[_textLen++] = c;
  _text[_textLen] = '\0';
}

void TouchKeyboard::backspace() {
  if (_textLen > 0) {
    _textLen--;
    _text[_textLen] = '\0';
  }
}

KeyboardResult TouchKeyboard::onTap(int16_t x, int16_t y) {
  // Row 1: QWERTYUIOP
  if (y >= kRow1Y && y < kRow1Y + kKeyH) {
    int16_t col = (int16_t)((x - kRow1X) / kStride);
    if (col >= 0 && col < 10 && x >= kRow1X) {
      appendChar(kRow1[col]);
      drawTextField();
      return KeyboardResult::None;
    }
  }

  // Row 2: ASDFGHJKL + backspace
  if (y >= kRow2Y && y < kRow2Y + kKeyH) {
    int16_t col = (int16_t)((x - kRow2X) / kStride);
    if (col >= 0 && col < 9 && x >= kRow2X) {
      appendChar(kRow2[col]);
      drawTextField();
      return KeyboardResult::None;
    }
    if (col == 9 && x >= kRow2X) {
      backspace();
      drawTextField();
      return KeyboardResult::None;
    }
  }

  // Row 3: shift + ZXCVBNM
  if (y >= kRow3Y && y < kRow3Y + kKeyH) {
    if (x >= kShiftX && x < kShiftX + kShiftW) {
      _shift = !_shift;
      drawShiftKey();
      return KeyboardResult::None;
    }
    int16_t col = (int16_t)((x - kRow3X) / kStride);
    if (col >= 0 && col < 7 && x >= kRow3X) {
      appendChar(kRow3[col]);
      drawTextField();
      return KeyboardResult::None;
    }
  }

  // Control row
  if (y >= kCtrlY && y < kCtrlY + kCtrlH) {
    if (x >= kCancelX && x < kCancelX + kCancelW) {
      return KeyboardResult::Cancel;
    }
    if (x >= kSpaceX && x < kSpaceX + kSpaceW) {
      appendChar(' ');
      drawTextField();
      return KeyboardResult::None;
    }
    if (x >= kDoneX && x < kDoneX + kDoneW) {
      // Trim leading/trailing spaces
      uint8_t start = 0;
      while (start < _textLen && _text[start] == ' ') start++;
      uint8_t end = _textLen;
      while (end > start && _text[end - 1] == ' ') end--;
      if (start >= end) return KeyboardResult::None;
      if (start > 0) {
        memmove(_text, _text + start, end - start);
      }
      _textLen = (uint8_t)(end - start);
      _text[_textLen] = '\0';
      return KeyboardResult::Done;
    }
  }

  return KeyboardResult::None;
}
