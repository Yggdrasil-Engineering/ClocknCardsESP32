#pragma once

#include "Card.h"

class Deck {
 public:
  static constexpr uint8_t kMaxCards = 52;

  Deck() { initialize(); }

  void initialize();
  void shuffle();
  void reset();
  void resetExcluding(const Card* exclude, uint8_t excludeCount);

  bool deal(Card& out);
  uint8_t dealCards(Card* out, uint8_t count);

  uint8_t remaining() const { return _count; }
  void setRemaining(uint8_t count) { _count = count; }
  void setRemainingCount(uint8_t count) {
    _count = count;
    _knownContents = false;
  }
  void markContentsUnknown() { _knownContents = false; }
  bool hasKnownContents() const { return _knownContents; }
  bool isEmpty() const { return _count == 0; }

  bool peekTop(Card& out) const;
  const Card& cardAt(uint8_t index) const;
  bool verifyUnique() const;

 private:
  Card _cards[kMaxCards];
  uint8_t _count = 0;
  bool _knownContents = true;
};
