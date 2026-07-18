#pragma once

#include <stdint.h>

#include "GameEngine.h"
#include "Player.h"

struct BankruptcyResult {
  bool shouldEnd = false;
  int8_t winnerIndex = -1;
  int8_t loserIndex = -1;
};

class MoneyManager {
 public:
  static constexpr uint32_t kInitialWallet = 1000;
  static constexpr uint16_t kDefaultCoinValue = 50;

  void initializeWallets(Player* players, uint8_t playerCount);
  void resetWallets(Player* players, uint8_t playerCount);

  uint16_t coinValue() const { return _coinValue; }
  void setCoinValue(uint16_t value);
  uint32_t boardCoinPool() const { return _boardCoinPool; }
  void setBoardCoinPool(uint32_t pool) { _boardCoinPool = pool; }
  uint32_t expectedTotal() const { return _expectedTotal; }

  void chargeCardPlay(Player* players, uint8_t playerCount,
                      const ShowdownPlay* plays, uint8_t playCount);
  uint32_t calculateBindPayout(uint8_t bindLevel, uint8_t chargeLevel,
                               uint16_t currentRound) const;
  // What the winner will actually receive (bind take capped by opponent
  // wallets + board pool). Use this for prompts so they match results.
  uint32_t estimateClockoutPayout(const Player* players, uint8_t playerCount,
                                  uint8_t winnerIndex, uint8_t bindLevel,
                                  uint8_t chargeLevel,
                                  uint16_t currentRound) const;
  uint32_t executeClockout(Player* players, uint8_t playerCount,
                           uint8_t winnerIndex, uint8_t bindLevel,
                           uint8_t chargeLevel, uint16_t currentRound);
  // Move any stranded board-pool money to the winner (bankruptcy game end).
  uint32_t settleBoardPoolTo(Player* players, uint8_t playerCount,
                             uint8_t winnerIndex);
  uint32_t getTotalMoney(const Player* players, uint8_t playerCount) const;
  bool validateZeroSum(const Player* players, uint8_t playerCount) const;

  uint8_t bankruptCount(const Player* players, uint8_t playerCount) const;
  BankruptcyResult getBankruptcyGameEnd(const Player* players,
                                        uint8_t playerCount) const;
  bool isPlayerBankrupt(const Player& player) const;
  bool canPlayerPlay(const Player& player) const;

 private:
  // Shared bind-collection plan used by estimate + execute.
  uint32_t planBindTransfers(const Player* players, uint8_t playerCount,
                             uint8_t winnerIndex, uint32_t bindPayout,
                             uint32_t* outTransfers) const;

  uint32_t _boardCoinPool = 0;
  uint16_t _coinValue = kDefaultCoinValue;
  uint32_t _expectedTotal = 0;
};
