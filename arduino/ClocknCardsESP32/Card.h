#pragma once

#include <stddef.h>
#include <stdint.h>

enum class Suit : uint8_t {
  Spades = 0,
  Hearts,
  Diamonds,
  Clubs,
};

class Card {
 public:
  Card() : _value(0), _suit(Suit::Spades) {}
  Card(uint8_t value, Suit suit) : _value(value), _suit(suit) {}

  uint8_t value() const { return _value; }
  Suit suit() const { return _suit; }
  bool isValid() const { return _value >= 1 && _value <= 13; }

  const char* suitSymbol() const;
  void toShortString(char* buf, size_t len) const;
  void toAsciiString(char* buf, size_t len) const;

  bool isAce() const { return _value == 1; }
  bool isClockMatch(uint8_t clockPosition) const {
    return _value == clockPosition;
  }

  int8_t compareValue(const Card& other, uint8_t clockPosition) const;

  bool operator==(const Card& other) const {
    return _value == other._value && _suit == other._suit;
  }

 private:
  uint8_t _value;
  Suit _suit;
};
