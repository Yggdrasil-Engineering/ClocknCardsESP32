#pragma once

#include <TFT_eSPI.h>

enum class KeyboardResult : uint8_t {
  None,
  Done,
  Cancel,
};

class TouchKeyboard {
 public:
  static constexpr uint8_t kMaxInputLen = 11;

  explicit TouchKeyboard(TFT_eSPI& tft) : _tft(tft) {}

  void begin(const char* initialText);
  void draw();
  KeyboardResult onTap(int16_t x, int16_t y);

  const char* text() const { return _text; }

 private:
  void drawTextField();
  void drawKey(int16_t x, int16_t y, int16_t w, int16_t h,
               const char* label, uint16_t bg, uint16_t border);
  void drawShiftKey();
  void appendChar(char c);
  void backspace();

  TFT_eSPI& _tft;
  char _text[kMaxInputLen + 1] = {};
  uint8_t _textLen = 0;
  bool _shift = true;
};
