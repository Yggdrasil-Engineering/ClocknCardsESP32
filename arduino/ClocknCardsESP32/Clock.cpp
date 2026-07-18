#include "Clock.h"

void Clock::reset() {
  _position = 13;
  _chargeCount = 0;
  for (uint8_t i = 0; i < kPositions; i++) {
    _coins[i] = 0;
    _pending[i] = 0;
  }
}

void Clock::setPosition(uint8_t position) {
  if (position >= 1 && position <= kPositions) {
    _position = position;
  }
}

uint8_t Clock::newPosition(uint8_t steps, bool clockwise) const {
  if (clockwise) {
    return ((uint16_t)(_position + steps - 1) % kPositions) + 1;
  }
  return ((int16_t)(_position - steps - 1 + kPositions * 2) % kPositions) + 1;
}

bool Clock::moveHand(uint8_t steps, bool clockwise) {
  const uint8_t oldPosition = _position;
  _position = newPosition(steps, clockwise);

  const bool charged = hasCharged(oldPosition, _position, steps, clockwise);
  if (charged) {
    _chargeCount++;
  }
  return charged;
}

bool Clock::hasCharged(uint8_t oldPos, uint8_t newPos, uint8_t steps,
                       bool clockwise) const {
  (void)newPos;

  if (steps >= kPositions) {
    return true;
  }

  if (clockwise) {
    return (uint16_t)oldPos + steps > kPositions;
  }
  return (int16_t)oldPos - (int16_t)steps < 1;
}

bool Clock::bindCoins(uint8_t position, uint8_t coinCount) {
  if (position < 1 || position > kPositions || coinCount == 0) {
    return false;
  }

  const uint8_t idx = position - 1;
  const uint16_t newTotal = (uint16_t)_coins[idx] + coinCount;
  if (newTotal > kMaxCoinsPerPosition) {
    return false;
  }

  _coins[idx] = (uint8_t)newTotal;
  return true;
}

bool Clock::stageCoins(uint8_t position, uint8_t coinCount) {
  if (position < 1 || position > kPositions || coinCount == 0) {
    return false;
  }

  const uint8_t idx = position - 1;
  const uint16_t newTotal =
      (uint16_t)_coins[idx] + (uint16_t)_pending[idx] + coinCount;
  if (newTotal > kMaxCoinsPerPosition) {
    return false;
  }

  _pending[idx] = (uint8_t)(_pending[idx] + coinCount);
  return true;
}

void Clock::commitPendingCoins() {
  for (uint8_t i = 0; i < kPositions; i++) {
    if (_pending[i] == 0) {
      continue;
    }
    _coins[i] = (uint8_t)(_coins[i] + _pending[i]);
    _pending[i] = 0;
  }
}

uint8_t Clock::boundCoinsAt(uint8_t position) const {
  if (position < 1 || position > kPositions) {
    return 0;
  }
  return _coins[position - 1];
}

uint8_t Clock::pendingCoinsAt(uint8_t position) const {
  if (position < 1 || position > kPositions) {
    return 0;
  }
  return _pending[position - 1];
}

uint8_t Clock::coinsAt(uint8_t position) const {
  if (position < 1 || position > kPositions) {
    return 0;
  }
  const uint8_t idx = position - 1;
  return (uint8_t)(_coins[idx] + _pending[idx]);
}

uint8_t Clock::payoutMultiplier() const {
  const uint8_t coins = boundCoinsAtCurrentPosition();
  return coins > 0 ? coins : 1;
}

void Clock::clearAllCoins() {
  for (uint8_t i = 0; i < kPositions; i++) {
    _coins[i] = 0;
    _pending[i] = 0;
  }
  _chargeCount = 0;
}

uint8_t Clock::totalBoardCoins() const {
  uint8_t total = 0;
  for (uint8_t i = 0; i < kPositions; i++) {
    total = (uint8_t)(total + _coins[i] + _pending[i]);
  }
  return total;
}

void Clock::applyCoinTotals(const char* totals13) {
  if (!totals13) {
    return;
  }

  for (uint8_t i = 0; i < kPositions; i++) {
    const char ch = totals13[i];
    if (ch < '0' || ch > '4') {
      _pending[i] = 0;
      continue;
    }

    const uint8_t total = (uint8_t)(ch - '0');
    if (total >= _coins[i]) {
      _pending[i] = (uint8_t)(total - _coins[i]);
    } else {
      _coins[i] = total;
      _pending[i] = 0;
    }
  }
}
