#include "Player.h"

#include <string.h>

const char* archetypeName(AIArchetype a) {
  switch (a) {
    case AIArchetype::Calculator:  return "Calc";
    case AIArchetype::Gambler:     return "Gambler";
    case AIArchetype::Opportunist: return "Opport";
    case AIArchetype::Blocker:     return "Blocker";
    case AIArchetype::Speedster:   return "Speed";
    case AIArchetype::Maniac:      return "Maniac";
    default:                       return "AI";
  }
}

void Player::setName(const char* name, bool isAI) {
  _isAI = isAI;
  if (!name) {
    _name[0] = '\0';
    return;
  }
  strncpy(_name, name, kMaxNameLen - 1);
  _name[kMaxNameLen - 1] = '\0';
}

void Player::reset() {
  _handCount = 0;
}

const Card& Player::handCard(uint8_t index) const {
  static const Card kInvalid;
  if (index >= _handCount) {
    return kInvalid;
  }
  return _hand[index];
}

bool Player::addCard(const Card& card) {
  if (_handCount >= kMaxHand || !card.isValid()) {
    return false;
  }
  _hand[_handCount++] = card;
  return true;
}

bool Player::addCards(const Card* cards, uint8_t count) {
  if (!cards) {
    return false;
  }
  for (uint8_t i = 0; i < count; i++) {
    if (!addCard(cards[i])) {
      return false;
    }
  }
  return true;
}

bool Player::removeCard(const Card& card) {
  for (uint8_t i = 0; i < _handCount; i++) {
    if (_hand[i] == card) {
      for (uint8_t j = i + 1; j < _handCount; j++) {
        _hand[j - 1] = _hand[j];
      }
      _handCount--;
      return true;
    }
  }
  return false;
}

bool Player::removeCards(const Card* cards, uint8_t count) {
  if (!cards) {
    return false;
  }
  for (uint8_t i = 0; i < count; i++) {
    if (!removeCard(cards[i])) {
      return false;
    }
  }
  return true;
}

uint8_t Player::countDenomination(uint8_t value) const {
  uint8_t total = 0;
  for (uint8_t i = 0; i < _handCount; i++) {
    if (_hand[i].value() == value) {
      total++;
    }
  }
  return total;
}

uint8_t Player::takeDenomination(uint8_t value, uint8_t count, Card* out,
                               uint8_t outMax) {
  if (!out || count == 0 || outMax == 0) {
    return 0;
  }

  uint8_t taken = 0;
  for (uint8_t i = 0; i < _handCount && taken < count && taken < outMax;) {
    if (_hand[i].value() != value) {
      i++;
      continue;
    }
    out[taken++] = _hand[i];
    for (uint8_t j = i + 1; j < _handCount; j++) {
      _hand[j - 1] = _hand[j];
    }
    _handCount--;
  }
  return taken;
}
