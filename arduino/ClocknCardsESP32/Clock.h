#pragma once

#include <stdint.h>

class Clock {
 public:
  static constexpr uint8_t kPositions = 13;
  static constexpr uint8_t kMaxCoinsPerPosition = 4;

  Clock() { reset(); }

  void reset();
  void setPosition(uint8_t position);

  uint8_t position() const { return _position; }
  uint8_t chargeCount() const { return _chargeCount; }

  bool moveHand(uint8_t steps, bool clockwise = true);
  bool bindCoins(uint8_t position, uint8_t coinCount);
  bool stageCoins(uint8_t position, uint8_t coinCount);
  void commitPendingCoins();

  uint8_t boundCoinsAt(uint8_t position) const;
  uint8_t pendingCoinsAt(uint8_t position) const;
  uint8_t coinsAt(uint8_t position) const;
  uint8_t boundCoinsAtCurrentPosition() const { return boundCoinsAt(_position); }
  uint8_t coinsAtCurrentPosition() const { return coinsAt(_position); }

  bool canClockout() const { return boundCoinsAtCurrentPosition() > 0; }
  uint8_t payoutMultiplier() const;

  uint8_t totalBoardCoins() const;
  void applyCoinTotals(const char* totals13);
  uint8_t newPosition(uint8_t steps, bool clockwise) const;

  void forceCharge() { _chargeCount++; }
  void setChargeCount(uint8_t count) { _chargeCount = count; }
  void clearAllCoins();

 private:
  bool hasCharged(uint8_t oldPos, uint8_t newPos, uint8_t steps,
                  bool clockwise) const;

  uint8_t _position = 13;
  uint8_t _chargeCount = 0;
  uint8_t _coins[kPositions] = {};
  uint8_t _pending[kPositions] = {};
};
