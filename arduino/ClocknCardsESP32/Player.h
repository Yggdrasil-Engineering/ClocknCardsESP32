#pragma once

#include "Card.h"

enum class AIArchetype : uint8_t {
  Calculator = 0,
  Gambler,
  Opportunist,
  Blocker,
  Speedster,
  Maniac,
  Count
};

const char* archetypeName(AIArchetype a);

class Player {
 public:
  static constexpr uint8_t kMaxHand = 8;
  static constexpr uint8_t kMaxNameLen = 12;

  Player() { reset(); }

  void setName(const char* name, bool isAI = false);
  void reset();

  const char* name() const { return _name; }
  bool isAI() const { return _isAI; }

  AIArchetype archetype() const { return _archetype; }
  void setArchetype(AIArchetype a) { _archetype = a; }

  uint32_t wallet() const { return _wallet; }
  void setWallet(uint32_t amount) { _wallet = amount; }

  uint8_t handSize() const { return _handCount; }
  const Card& handCard(uint8_t index) const;
  bool addCard(const Card& card);
  bool addCards(const Card* cards, uint8_t count);
  bool removeCard(const Card& card);
  bool removeCards(const Card* cards, uint8_t count);

  void clearHand() { _handCount = 0; }
  uint8_t countDenomination(uint8_t value) const;
  uint8_t takeDenomination(uint8_t value, uint8_t count, Card* out,
                          uint8_t outMax);

 private:
  char _name[kMaxNameLen] = {};
  bool _isAI = false;
  AIArchetype _archetype = AIArchetype::Calculator;
  uint32_t _wallet = 0;
  Card _hand[kMaxHand];
  uint8_t _handCount = 0;
};
