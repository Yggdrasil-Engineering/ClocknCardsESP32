#include "Card.h"

#include <stdio.h>

const char* Card::suitSymbol() const {
  switch (_suit) {
    case Suit::Spades:
      return "\xE2\x99\xA0";  // ♠
    case Suit::Hearts:
      return "\xE2\x99\xA5";  // ♥
    case Suit::Diamonds:
      return "\xE2\x99\xA6";  // ♦
    case Suit::Clubs:
      return "\xE2\x99\xA3";  // ♣
    default:
      return "?";
  }
}

void Card::toShortString(char* buf, size_t len) const {
  if (!buf || len == 0) {
    return;
  }

  if (!isValid()) {
    snprintf(buf, len, "--");
    return;
  }

  char rank = 0;
  switch (_value) {
    case 1:
      rank = 'A';
      break;
    case 11:
      rank = 'J';
      break;
    case 12:
      rank = 'Q';
      break;
    case 13:
      rank = 'K';
      break;
    default:
      snprintf(buf, len, "%u%s", _value, suitSymbol());
      return;
  }

  snprintf(buf, len, "%c%s", rank, suitSymbol());
}

void Card::toAsciiString(char* buf, size_t len) const {
  if (!buf || len == 0) {
    return;
  }

  if (!isValid()) {
    snprintf(buf, len, "--");
    return;
  }

  static const char kRankChars[] = " A23456789TJQK";
  static const char kSuitChars[] = "shdc";

  uint8_t pos = 0;
  if (_value == 10) {
    if (len < 3) {
      buf[0] = '\0';
      return;
    }
    buf[pos++] = '1';
    buf[pos++] = '0';
  } else if (_value >= 1 && _value <= 13) {
    if (len < 2) {
      buf[0] = '\0';
      return;
    }
    buf[pos++] = kRankChars[_value];
  } else {
    snprintf(buf, len, "--");
    return;
  }

  if (pos + 1 >= len) {
    buf[0] = '\0';
    return;
  }

  buf[pos++] = kSuitChars[(uint8_t)_suit & 3];
  buf[pos] = '\0';
}

int8_t Card::compareValue(const Card& other, uint8_t clockPosition) const {
  if (isAce() && !other.isAce()) {
    return 1;
  }
  if (other.isAce() && !isAce()) {
    return -1;
  }
  if (isAce() && other.isAce()) {
    return 0;
  }

  const bool thisClockMatch = isClockMatch(clockPosition);
  const bool otherClockMatch = other.isClockMatch(clockPosition);

  if (thisClockMatch && !otherClockMatch) {
    return 1;
  }
  if (otherClockMatch && !thisClockMatch) {
    return -1;
  }

  if (_value > other._value) {
    return 1;
  }
  if (_value < other._value) {
    return -1;
  }
  return 0;
}
