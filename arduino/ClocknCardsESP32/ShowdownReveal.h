#pragma once

#include <stdint.h>

#include <TFT_eSPI.h>

#include "Card.h"
#include "GameEngine.h"
#include "GameState.h"

struct ShowdownRevealPlay {
  uint8_t playerIndex = 0;
  Card card;
  uint8_t cardCount = 0;
  char label[12] = {};
};

// Showdown intermission: cards slide in, winner rises / losers drop
// (tied cards hold while losers drop), then a win-reason banner.
// Animation uses dirty-rect erases (same idea as the clock-hand well)
// so the stage is not full-cleared every frame.
class ShowdownReveal {
 public:
  static constexpr uint8_t kMaxSlots = GameState::kMaxPlayers;

  bool active() const { return _phase != Phase::Idle && _phase != Phase::Done; }
  bool done() const { return _phase == Phase::Done; }

  void begin(TFT_eSPI& tft, const ShowdownRevealPlay* plays, uint8_t playCount,
             int8_t winnerIndex, bool tied, const Card& winningCard,
             uint8_t clockPosition, uint8_t localPlayerIndex);

  static uint8_t playsFromField(const char* field, const GameState& state,
                                uint8_t localIndex, ShowdownRevealPlay* out,
                                uint8_t maxOut);

  // Advance animation. Returns true while still running.
  bool tick();
  void cancel();

 private:
  enum class Phase : uint8_t {
    Idle = 0,
    SlideIn,
    Hold,
    Separate,
    Banner,
    Done,
  };

  struct Slot {
    ShowdownRevealPlay play;
    bool stays = false;
    int16_t midX = 0;
    int16_t midY = 0;
    int16_t endX = 0;
    int16_t endY = 0;
    int16_t drawX = 0;
    int16_t drawY = 0;
    int16_t startX = 0;
    int16_t startY = 0;
    int16_t prevX = 0;
    int16_t prevY = 0;
    bool hasPrev = false;
    uint8_t alpha = 255;
  };

  void layoutSlots();
  void drawBackdrop() const;
  void eraseSlotFootprint(int16_t x, int16_t y) const;
  void drawSlot(const Slot& slot) const;
  void drawBanner() const;
  void paintSlots();
  static int16_t lerp(int16_t a, int16_t b, uint16_t t, uint16_t dur);
  static uint16_t easeOut(uint16_t t, uint16_t dur);
  const char* bannerText() const;

  TFT_eSPI* _tft = nullptr;
  Phase _phase = Phase::Idle;
  Slot _slots[kMaxSlots];
  uint8_t _slotCount = 0;
  int8_t _winnerIndex = -1;
  bool _tied = false;
  bool _bannerDrawn = false;
  WinReason _reason = WinReason::None;
  uint8_t _localPlayerIndex = 0;
  uint32_t _phaseStartMs = 0;
};
