#include "MoneyManager.h"

#include "GameState.h"

void MoneyManager::initializeWallets(Player* players, uint8_t playerCount) {
  _boardCoinPool = 0;
  _expectedTotal = 0;

  for (uint8_t i = 0; i < playerCount; i++) {
    players[i].setWallet(kInitialWallet);
    _expectedTotal += kInitialWallet;
  }
}

void MoneyManager::resetWallets(Player* players, uint8_t playerCount) {
  initializeWallets(players, playerCount);
}

void MoneyManager::setCoinValue(uint16_t value) {
  if (value > 0) {
    _coinValue = value;
  }
}

void MoneyManager::chargeCardPlay(Player* players, uint8_t playerCount,
                                  const ShowdownPlay* plays,
                                  uint8_t playCount) {
  if (!players || !plays) {
    return;
  }

  for (uint8_t i = 0; i < playCount; i++) {
    if (plays[i].cardCount == 0 ||
        plays[i].playerIndex >= playerCount) {
      continue;
    }

    Player& player = players[plays[i].playerIndex];
    const uint32_t cost = (uint32_t)plays[i].cardCount * _coinValue;

    if (player.wallet() >= cost) {
      player.setWallet(player.wallet() - cost);
      _boardCoinPool += cost;
    } else if (player.wallet() > 0) {
      const uint32_t available = player.wallet();
      _boardCoinPool += available;
      player.setWallet(0);
    }
  }
}

uint32_t MoneyManager::calculateBindPayout(uint8_t bindLevel,
                                         uint8_t chargeLevel,
                                         uint16_t currentRound) const {
  if (bindLevel < 1 || bindLevel > 4) {
    return 0;
  }

  uint32_t payout = 15U * bindLevel;

  for (uint8_t charge = 1; charge <= chargeLevel; charge++) {
    const uint16_t roundBonus =
        (currentRound < 5) ? (uint16_t)(5 - currentRound) : 0;
    const uint32_t chargeIncrease =
        (15U * bindLevel) + ((uint32_t)bindLevel * roundBonus);
    payout += chargeIncrease;
  }

  return payout;
}

uint32_t MoneyManager::planBindTransfers(const Player* players,
                                         uint8_t playerCount,
                                         uint8_t winnerIndex,
                                         uint32_t bindPayout,
                                         uint32_t* outTransfers) const {
  if (!players || !outTransfers || winnerIndex >= playerCount) {
    return 0;
  }

  for (uint8_t i = 0; i < playerCount; i++) {
    outTransfers[i] = 0;
  }

  uint8_t otherCount = 0;
  for (uint8_t i = 0; i < playerCount; i++) {
    if (i != winnerIndex) {
      otherCount++;
    }
  }
  if (otherCount == 0 || bindPayout == 0) {
    return 0;
  }

  const uint32_t payoutPerPlayer = bindPayout / otherCount;
  uint32_t remainingPayout = bindPayout;
  uint32_t collected = 0;
  uint8_t otherSeen = 0;

  for (uint8_t i = 0; i < playerCount; i++) {
    if (i == winnerIndex) {
      continue;
    }

    uint32_t transferAmount = payoutPerPlayer;
    if (otherSeen + 1 == otherCount) {
      transferAmount = remainingPayout;
    }

    const uint32_t actual =
        (players[i].wallet() < transferAmount) ? players[i].wallet()
                                               : transferAmount;
    outTransfers[i] = actual;
    collected += actual;
    remainingPayout -= actual;
    otherSeen++;
  }

  return collected;
}

uint32_t MoneyManager::estimateClockoutPayout(const Player* players,
                                              uint8_t playerCount,
                                              uint8_t winnerIndex,
                                              uint8_t bindLevel,
                                              uint8_t chargeLevel,
                                              uint16_t currentRound) const {
  if (!players || winnerIndex >= playerCount || bindLevel < 1 ||
      bindLevel > 4) {
    return _boardCoinPool;
  }

  uint32_t transfers[GameState::kMaxPlayers];
  const uint32_t bindPayout =
      calculateBindPayout(bindLevel, chargeLevel, currentRound);
  const uint32_t fromOthers =
      planBindTransfers(players, playerCount, winnerIndex, bindPayout,
                        transfers);
  return fromOthers + _boardCoinPool;
}

uint32_t MoneyManager::executeClockout(Player* players, uint8_t playerCount,
                                       uint8_t winnerIndex, uint8_t bindLevel,
                                       uint8_t chargeLevel,
                                       uint16_t currentRound) {
  if (!players || winnerIndex >= playerCount) {
    return 0;
  }

  uint32_t totalPayout = 0;
  Player& winner = players[winnerIndex];

  if (bindLevel >= 1 && bindLevel <= 4) {
    uint32_t transfers[GameState::kMaxPlayers];
    const uint32_t bindPayout =
        calculateBindPayout(bindLevel, chargeLevel, currentRound);
    planBindTransfers(players, playerCount, winnerIndex, bindPayout,
                      transfers);

    for (uint8_t i = 0; i < playerCount; i++) {
      if (transfers[i] == 0) {
        continue;
      }
      players[i].setWallet(players[i].wallet() - transfers[i]);
      winner.setWallet(winner.wallet() + transfers[i]);
      totalPayout += transfers[i];
    }
  }

  if (_boardCoinPool > 0) {
    winner.setWallet(winner.wallet() + _boardCoinPool);
    totalPayout += _boardCoinPool;
    _boardCoinPool = 0;
  }

  return totalPayout;
}

uint32_t MoneyManager::settleBoardPoolTo(Player* players, uint8_t playerCount,
                                         uint8_t winnerIndex) {
  if (!players || winnerIndex >= playerCount || _boardCoinPool == 0) {
    return 0;
  }

  const uint32_t swept = _boardCoinPool;
  players[winnerIndex].setWallet(players[winnerIndex].wallet() + swept);
  _boardCoinPool = 0;
  return swept;
}

uint32_t MoneyManager::getTotalMoney(const Player* players,
                                     uint8_t playerCount) const {
  uint32_t total = _boardCoinPool;
  if (!players) {
    return total;
  }

  for (uint8_t i = 0; i < playerCount; i++) {
    total += players[i].wallet();
  }
  return total;
}

bool MoneyManager::validateZeroSum(const Player* players,
                                   uint8_t playerCount) const {
  return getTotalMoney(players, playerCount) == _expectedTotal;
}

uint8_t MoneyManager::bankruptCount(const Player* players,
                                    uint8_t playerCount) const {
  uint8_t count = 0;
  if (!players) {
    return 0;
  }

  for (uint8_t i = 0; i < playerCount; i++) {
    if (isPlayerBankrupt(players[i])) {
      count++;
    }
  }
  return count;
}

BankruptcyResult MoneyManager::getBankruptcyGameEnd(
    const Player* players, uint8_t playerCount) const {
  BankruptcyResult result;
  if (!players) {
    return result;
  }

  const uint8_t bankrupt = bankruptCount(players, playerCount);
  if (bankrupt == 0) {
    return result;
  }

  uint8_t solvent = 0;
  int8_t lastSolvent = -1;
  int8_t lastBankrupt = -1;

  for (uint8_t i = 0; i < playerCount; i++) {
    if (isPlayerBankrupt(players[i])) {
      lastBankrupt = (int8_t)i;
    } else {
      solvent++;
      lastSolvent = (int8_t)i;
    }
  }

  if (solvent == 1) {
    result.shouldEnd = true;
    result.winnerIndex = lastSolvent;
    result.loserIndex =
        (bankrupt == 1) ? lastBankrupt : -1;
    return result;
  }

  if (solvent == 0) {
    result.shouldEnd = true;
    result.winnerIndex = -1;
    result.loserIndex = -1;
  }

  return result;
}

bool MoneyManager::isPlayerBankrupt(const Player& player) const {
  return player.wallet() == 0;
}

bool MoneyManager::canPlayerPlay(const Player& player) const {
  return player.wallet() > 0;
}
