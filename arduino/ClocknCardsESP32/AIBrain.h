#pragma once

#include <stdint.h>

#include "Card.h"
#include "Clock.h"
#include "MoneyManager.h"
#include "Player.h"
#include "UserSettings.h"

struct AIPlay {
  uint8_t denomination = 0;
  uint8_t quantity = 0;

  AIPlay() = default;
  AIPlay(uint8_t denom, uint8_t qty)
      : denomination(denom), quantity(qty) {}
};

class AIBrain {
 public:
  static AIPlay selectCards(const Player& player, const Clock& clock,
                            const MoneyManager& money);

  static bool chooseDirection(const Player& player, uint8_t cardValue,
                              const Clock& clock);

  static bool decideClockout(const Player& player, const Clock& clock,
                             const MoneyManager& money,
                             uint16_t currentRound);

  static AIPlay applyDifficulty(const AIPlay& optimal, const Player& player,
                                AIDifficulty difficulty);
  static bool applyDirectionDifficulty(bool optimalCW, AIDifficulty difficulty);
  static bool applyClockoutDifficulty(bool optimalDecision,
                                      AIDifficulty difficulty);

 private:
  static bool hasTrump(const Player& player, uint8_t clockPos);
  static uint8_t highestDenomination(const Player& player);
  static int16_t scoreDenomination(uint8_t denom, const Player& player,
                                   const Clock& clock,
                                   const MoneyManager& money,
                                   AIArchetype archetype);
  static AIPlay selectBlocker(const Player& player, const Clock& clock,
                              const MoneyManager& money);
  static AIPlay selectSpeedster(const Player& player, const Clock& clock,
                                const MoneyManager& money);
  static AIPlay selectManiac(const Player& player, const Clock& clock,
                             const MoneyManager& money);
};
