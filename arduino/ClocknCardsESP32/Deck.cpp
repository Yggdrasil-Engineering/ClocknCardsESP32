#include "Deck.h"

#include <Arduino.h>

namespace {

constexpr Suit kSuits[] = {Suit::Spades, Suit::Hearts, Suit::Diamonds,
                           Suit::Clubs};

}  // namespace

void Deck::initialize() {
  _count = 0;
  _knownContents = true;
  for (uint8_t s = 0; s < 4; s++) {
    for (uint8_t value = 1; value <= 13; value++) {
      _cards[_count++] = Card(value, kSuits[s]);
    }
  }
}

void Deck::shuffle() {
  for (int i = _count - 1; i > 0; i--) {
    const int j = random(i + 1);
    const Card tmp = _cards[i];
    _cards[i] = _cards[j];
    _cards[j] = tmp;
  }
}

void Deck::reset() {
  initialize();
  shuffle();
}

void Deck::resetExcluding(const Card* exclude, uint8_t excludeCount) {
  initialize();

  uint8_t writeIdx = 0;
  for (uint8_t i = 0; i < _count; i++) {
    bool excluded = false;
    for (uint8_t e = 0; e < excludeCount; e++) {
      if (_cards[i] == exclude[e]) {
        excluded = true;
        break;
      }
    }
    if (!excluded) {
      _cards[writeIdx++] = _cards[i];
    }
  }
  _count = writeIdx;

  shuffle();
}

bool Deck::deal(Card& out) {
  if (_count == 0) {
    out = Card();
    return false;
  }
  out = _cards[--_count];
  return true;
}

uint8_t Deck::dealCards(Card* out, uint8_t count) {
  if (!out || count == 0) {
    return 0;
  }

  uint8_t dealt = 0;
  while (dealt < count && _count > 0) {
    if (!deal(out[dealt])) {
      break;
    }
    dealt++;
  }
  return dealt;
}

bool Deck::peekTop(Card& out) const {
  if (_count == 0) {
    out = Card();
    return false;
  }
  out = _cards[_count - 1];
  return true;
}

const Card& Deck::cardAt(uint8_t index) const {
  static const Card kInvalid;
  if (index >= _count) {
    return kInvalid;
  }
  return _cards[index];
}

bool Deck::verifyUnique() const {
  bool seen[4][14] = {};

  for (uint8_t i = 0; i < _count; i++) {
    const Card& card = _cards[i];
    if (!card.isValid()) {
      return false;
    }

    const uint8_t suit = (uint8_t)card.suit();
    const uint8_t value = card.value();
    if (seen[suit][value]) {
      return false;
    }
    seen[suit][value] = true;
  }

  return true;
}
