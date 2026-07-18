#include "AIBrain.h"

#include <Arduino.h>

bool AIBrain::hasTrump(const Player& player, uint8_t clockPos) {
  return player.countDenomination(clockPos) > 0;
}

uint8_t AIBrain::highestDenomination(const Player& player) {
  uint8_t best = 0;
  for (uint8_t i = 0; i < player.handSize(); i++) {
    const uint8_t v = player.handCard(i).value();
    if (v > best) {
      best = v;
    }
  }
  return best;
}

int16_t AIBrain::scoreDenomination(uint8_t denom, const Player& player,
                                   const Clock& clock,
                                   const MoneyManager& money,
                                   AIArchetype archetype) {
  int16_t score = 0;
  const uint8_t count = player.countDenomination(denom);
  if (count == 0) {
    return -1000;
  }

  const uint8_t clockPos = clock.position();

  if (denom == clockPos) {
    score += 60;
  }

  switch (archetype) {
    case AIArchetype::Gambler:
      score += (int16_t)denom * 5;
      if (denom == 1) score += 30;
      break;

    case AIArchetype::Calculator:
      if (denom == 1) {
        score += 50;
      } else {
        score += (int16_t)denom * 3;
      }
      if (count >= 2) score += 20;
      break;

    case AIArchetype::Speedster:
      score += (int16_t)denom * 6;
      break;

    case AIArchetype::Blocker:
      if (denom == 1) {
        score += 15;
      } else {
        score += (int16_t)(14 - denom) * 2;
      }
      break;

    case AIArchetype::Maniac:
      score += (int16_t)denom * 3;
      break;

    default:
      if (denom == 1) {
        score += 40;
      } else {
        score += (int16_t)denom * 3;
      }
      break;
  }

  if (count >= 2) {
    score += 15;
  }

  const uint8_t cwPos = clock.newPosition(denom, true);
  const uint8_t ccwPos = clock.newPosition(denom, false);
  const uint8_t cwCoins = clock.coinsAt(cwPos);
  const uint8_t ccwCoins = clock.coinsAt(ccwPos);

  if (archetype == AIArchetype::Maniac) {
    score += (int16_t)(cwCoins + ccwCoins) * 20;
  } else {
    if (cwCoins > 0 || ccwCoins > 0) {
      score += 25;
    }
  }

  return score;
}

AIPlay AIBrain::selectBlocker(const Player& player, const Clock& clock,
                              const MoneyManager& money) {
  AIPlay defensive;
  int16_t bestDefScore = -1;

  for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
    if (clock.coinsAt(pos) < 2) {
      continue;
    }
    const uint8_t count = player.countDenomination(pos);
    if (count > 0) {
      const int16_t s = (int16_t)(clock.coinsAt(pos) * 10 + count * 5);
      if (s > bestDefScore) {
        bestDefScore = s;
        defensive.denomination = pos;
        defensive.quantity = count;
      }
    }
  }

  if (defensive.denomination != 0) {
    return defensive;
  }

  AIPlay best;
  int16_t bestScore = -9999;
  for (uint8_t i = 0; i < player.handSize(); i++) {
    const uint8_t denom = player.handCard(i).value();
    if (denom == best.denomination) continue;
    const int16_t score =
        scoreDenomination(denom, player, clock, money, AIArchetype::Blocker);
    if (score > bestScore) {
      bestScore = score;
      best.denomination = denom;
      best.quantity = player.countDenomination(denom);
    }
  }
  return best;
}

AIPlay AIBrain::selectSpeedster(const Player& player, const Clock& clock,
                                const MoneyManager& money) {
  AIPlay best;
  int16_t bestScore = -9999;

  for (uint8_t i = 0; i < player.handSize(); i++) {
    const uint8_t denom = player.handCard(i).value();
    if (denom == best.denomination) continue;

    int16_t score =
        scoreDenomination(denom, player, clock, money, AIArchetype::Speedster);

    const uint8_t count = player.countDenomination(denom);
    if (count >= 2) score += 20;
    if (count >= 3) score += 15;

    if (score > bestScore) {
      bestScore = score;
      best.denomination = denom;
      best.quantity = (count > 3) ? 3 : count;
    }
  }
  return best;
}

AIPlay AIBrain::selectManiac(const Player& player, const Clock& clock,
                             const MoneyManager& money) {
  AIPlay coinPlay;
  int16_t bestCoinScore = -1;

  for (uint8_t i = 0; i < player.handSize(); i++) {
    const uint8_t denom = player.handCard(i).value();
    if (denom == coinPlay.denomination) continue;

    const uint8_t cwPos = clock.newPosition(denom, true);
    const uint8_t ccwPos = clock.newPosition(denom, false);
    const int16_t coinScore =
        (int16_t)(clock.coinsAt(cwPos) + clock.coinsAt(ccwPos)) * 10;

    if (coinScore > bestCoinScore) {
      bestCoinScore = coinScore;
      coinPlay.denomination = denom;
      coinPlay.quantity = player.countDenomination(denom);
    }
  }

  if (coinPlay.denomination != 0 && bestCoinScore > 0) {
    return coinPlay;
  }

  AIPlay best;
  int16_t bestScore = -9999;
  for (uint8_t i = 0; i < player.handSize(); i++) {
    const uint8_t denom = player.handCard(i).value();
    if (denom == best.denomination) continue;
    const int16_t score =
        scoreDenomination(denom, player, clock, money, AIArchetype::Maniac);
    if (score > bestScore) {
      bestScore = score;
      best.denomination = denom;
      best.quantity = player.countDenomination(denom);
    }
  }
  return best;
}

AIPlay AIBrain::selectCards(const Player& player, const Clock& clock,
                            const MoneyManager& money) {
  const AIArchetype arch = player.archetype();

  if (!money.canPlayerPlay(player)) {
    return AIPlay{};
  }

  switch (arch) {
    case AIArchetype::Blocker:
      return selectBlocker(player, clock, money);

    case AIArchetype::Speedster:
      return selectSpeedster(player, clock, money);

    case AIArchetype::Maniac:
      return selectManiac(player, clock, money);

    default:
      break;
  }

  AIPlay best;
  int16_t bestScore = -9999;

  for (uint8_t i = 0; i < player.handSize(); i++) {
    const uint8_t denom = player.handCard(i).value();
    if (denom == best.denomination) continue;

    const int16_t score = scoreDenomination(denom, player, clock, money, arch);
    if (score > bestScore) {
      bestScore = score;
      best.denomination = denom;
      best.quantity = player.countDenomination(denom);
    }
  }

  if (best.denomination == 0) {
    return AIPlay{};
  }

  return best;
}

bool AIBrain::chooseDirection(const Player& player, uint8_t cardValue,
                              const Clock& clock) {
  const AIArchetype arch = player.archetype();

  const uint8_t cwPos = clock.newPosition(cardValue, true);
  const uint8_t ccwPos = clock.newPosition(cardValue, false);
  const uint8_t cwCoins = clock.boundCoinsAt(cwPos);
  const uint8_t ccwCoins = clock.boundCoinsAt(ccwPos);

  if (arch == AIArchetype::Blocker) {
    if (cwCoins != ccwCoins) {
      return cwCoins < ccwCoins;
    }
    return (random(2) == 0);
  }

  if (arch == AIArchetype::Maniac) {
    if (cwCoins > 0 || ccwCoins > 0) {
      return cwCoins >= ccwCoins;
    }
    int16_t cwFut = 0;
    int16_t ccwFut = 0;
    for (uint8_t i = 0; i < player.handSize(); i++) {
      const uint8_t v = player.handCard(i).value();
      cwFut += clock.coinsAt(clock.newPosition(v, true));
      ccwFut += clock.coinsAt(clock.newPosition(v, false));
    }
    if (cwFut != ccwFut) return cwFut >= ccwFut;
    return (random(2) == 0);
  }

  if (cwCoins != ccwCoins) {
    return cwCoins >= ccwCoins;
  }

  int16_t cwFuture = 0;
  int16_t ccwFuture = 0;
  for (uint8_t i = 0; i < player.handSize(); i++) {
    const uint8_t v = player.handCard(i).value();
    cwFuture += clock.coinsAt(clock.newPosition(v, true));
    ccwFuture += clock.coinsAt(clock.newPosition(v, false));
  }

  if (cwFuture != ccwFuture) {
    return cwFuture >= ccwFuture;
  }

  bool cw = (random(2) == 0);

  if (arch == AIArchetype::Gambler && random(5) == 0) {
    cw = !cw;
  }

  return cw;
}

bool AIBrain::decideClockout(const Player& player, const Clock& clock,
                             const MoneyManager& money,
                             uint16_t currentRound) {
  const uint8_t pos = clock.position();
  const uint8_t coins = clock.boundCoinsAt(pos);
  if (coins == 0) {
    return false;
  }

  const AIArchetype arch = player.archetype();
  // Heuristic only — prompt/result use estimateClockoutPayout (wallet-capped).
  const uint32_t payout =
      money.calculateBindPayout(coins, clock.chargeCount(), currentRound) +
      money.boardCoinPool();
  const uint8_t charges = clock.chargeCount();

  switch (arch) {
    case AIArchetype::Maniac:
      return true;

    case AIArchetype::Speedster:
      if (currentRound >= 8) return true;
      return coins >= 2;

    case AIArchetype::Blocker:
      return coins >= 2;

    case AIArchetype::Gambler:
      if (coins < 3 && charges < 2) return false;
      if (coins >= 4 || charges >= 3) return (random(5) < 4);
      return (random(10) < 3);

    case AIArchetype::Opportunist:
      if (currentRound >= 12) return true;
      if (currentRound < 4) return coins >= 4;
      if (currentRound >= 8) return coins >= 2;
      return coins >= 3;

    case AIArchetype::Calculator:
    default: {
      if (payout >= 300) return true;
      if (coins >= 3) return true;
      if (charges >= 2 && coins >= 2) return true;
      const uint8_t threshold = (charges > 0) ? 2 : 3;
      return coins >= threshold;
    }
  }
}

// --- Difficulty filter ---

AIPlay AIBrain::applyDifficulty(const AIPlay& optimal, const Player& player,
                                AIDifficulty difficulty) {
  if (difficulty == AIDifficulty::Hard) return optimal;
  if (player.handSize() == 0) return optimal;

  const uint8_t threshold = (difficulty == AIDifficulty::Easy) ? 35 : 15;
  if ((uint8_t)(random(100)) >= threshold) return optimal;

  const uint8_t randIdx = (uint8_t)random(player.handSize());
  const uint8_t denom = player.handCard(randIdx).value();
  const uint8_t count = player.countDenomination(denom);
  return AIPlay{denom, count};
}

bool AIBrain::applyDirectionDifficulty(bool optimalCW, AIDifficulty difficulty) {
  if (difficulty == AIDifficulty::Hard) return optimalCW;

  const uint8_t threshold = (difficulty == AIDifficulty::Easy) ? 30 : 15;
  if ((uint8_t)(random(100)) < threshold) return !optimalCW;
  return optimalCW;
}

bool AIBrain::applyClockoutDifficulty(bool optimalDecision,
                                      AIDifficulty difficulty) {
  if (difficulty == AIDifficulty::Hard) return optimalDecision;

  const uint8_t threshold = (difficulty == AIDifficulty::Easy) ? 25 : 12;
  if ((uint8_t)(random(100)) < threshold) return !optimalDecision;
  return optimalDecision;
}
