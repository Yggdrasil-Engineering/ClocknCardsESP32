#pragma once

#include "Card.h"
#include "Clock.h"
#include "Player.h"

struct ShowdownPlay {
  uint8_t playerIndex = 0;
  Card cards[4];
  uint8_t cardCount = 0;
};

struct HighCardResult {
  int8_t winnerIndex = -1;
  Card winningCard;
  bool tied = false;
  bool valid = false;
};

enum class WinReason : uint8_t {
  None = 0,
  Highest,
  Trump,
  AceHigh,
  Tie,
};

struct ShowdownResolveResult {
  HighCardResult highCard;
  uint8_t oldClockPosition = 0;
  uint8_t newClockPosition = 0;
  bool clockMoved = false;
  bool clockCharged = false;
};

class GameEngine {
 public:
  static bool parseCard(const char* str, Card& out);

  static Card highCardFromPlay(const ShowdownPlay& play, uint8_t clockPosition);
  static HighCardResult determineHighCard(const Clock& clock,
                                            const ShowdownPlay* plays,
                                            uint8_t playCount);
  static ShowdownResolveResult resolveShowdown(Clock& clock,
                                               const ShowdownPlay* plays,
                                               uint8_t playCount,
                                               bool clockwise);

  static void stagePlayedCards(Clock& clock, const ShowdownPlay* plays,
                               uint8_t playCount);

  // Classify why the high card won (or Tie). Uses clock position at showdown.
  static WinReason classifyWinReason(const HighCardResult& result,
                                     uint8_t clockPosition);
};
