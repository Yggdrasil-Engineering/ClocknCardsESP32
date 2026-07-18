#include "GameEngine.h"

#include <ctype.h>
#include <string.h>

bool GameEngine::parseCard(const char* str, Card& out) {
  if (!str || !*str) {
    return false;
  }

  const char* p = str;
  uint8_t value = 0;

  if ((p[0] == '1') && (p[1] == '0')) {
    value = 10;
    p += 2;
  } else {
    const char rank = (char)tolower((unsigned char)*p++);
    switch (rank) {
      case 'a':
        value = 1;
        break;
      case '2':
      case '3':
      case '4':
      case '5':
      case '6':
      case '7':
      case '8':
      case '9':
        value = (uint8_t)(rank - '0');
        break;
      case 't':
        value = 10;
        break;
      case 'j':
        value = 11;
        break;
      case 'q':
        value = 12;
        break;
      case 'k':
        value = 13;
        break;
      default:
        return false;
    }
  }

  if (!*p) {
    return false;
  }

  const char suitCh = (char)tolower((unsigned char)*p);
  Suit suit;
  switch (suitCh) {
    case 's':
      suit = Suit::Spades;
      break;
    case 'h':
      suit = Suit::Hearts;
      break;
    case 'd':
      suit = Suit::Diamonds;
      break;
    case 'c':
      suit = Suit::Clubs;
      break;
    default:
      return false;
  }

  out = Card(value, suit);
  return out.isValid();
}

Card GameEngine::highCardFromPlay(const ShowdownPlay& play, uint8_t clockPosition) {
  Card highest;
  bool hasHighest = false;

  for (uint8_t i = 0; i < play.cardCount; i++) {
    if (!play.cards[i].isValid()) {
      continue;
    }
    if (!hasHighest ||
        play.cards[i].compareValue(highest, clockPosition) > 0) {
      highest = play.cards[i];
      hasHighest = true;
    }
  }

  return highest;
}

HighCardResult GameEngine::determineHighCard(const Clock& clock,
                                             const ShowdownPlay* plays,
                                             uint8_t playCount) {
  HighCardResult result;
  if (!plays || playCount == 0) {
    result.tied = true;
    return result;
  }

  const uint8_t clockPosition = clock.position();
  Card highestCard;
  bool hasHighest = false;
  int8_t winnerIndex = -1;
  bool tied = false;

  for (uint8_t i = 0; i < playCount; i++) {
    if (plays[i].cardCount == 0) {
      continue;
    }

    const Card current = highCardFromPlay(plays[i], clockPosition);
    if (!current.isValid()) {
      continue;
    }

    if (!hasHighest) {
      highestCard = current;
      winnerIndex = (int8_t)plays[i].playerIndex;
      hasHighest = true;
      tied = false;
      continue;
    }

    const int8_t cmp = current.compareValue(highestCard, clockPosition);
    if (cmp > 0) {
      highestCard = current;
      winnerIndex = (int8_t)plays[i].playerIndex;
      tied = false;
    } else if (cmp == 0) {
      tied = true;
    }
  }

  if (!hasHighest) {
    result.tied = true;
    return result;
  }

  result.valid = true;
  result.winningCard = highestCard;
  result.winnerIndex = tied ? -1 : winnerIndex;
  result.tied = tied;
  return result;
}

WinReason GameEngine::classifyWinReason(const HighCardResult& result,
                                        uint8_t clockPosition) {
  if (!result.valid) {
    return WinReason::None;
  }
  if (result.tied) {
    return WinReason::Tie;
  }
  if (!result.winningCard.isValid()) {
    return WinReason::None;
  }
  // Ace beats trump and king — call it out first.
  if (result.winningCard.isAce()) {
    return WinReason::AceHigh;
  }
  if (result.winningCard.isClockMatch(clockPosition)) {
    return WinReason::Trump;
  }
  return WinReason::Highest;
}

void GameEngine::stagePlayedCards(Clock& clock, const ShowdownPlay* plays,
                                  uint8_t playCount) {
  if (!plays) {
    return;
  }

  for (uint8_t i = 0; i < playCount; i++) {
    for (uint8_t c = 0; c < plays[i].cardCount; c++) {
      if (plays[i].cards[c].isValid()) {
        clock.stageCoins(plays[i].cards[c].value(), 1);
      }
    }
  }
}

ShowdownResolveResult GameEngine::resolveShowdown(Clock& clock,
                                                  const ShowdownPlay* plays,
                                                  uint8_t playCount,
                                                  bool clockwise) {
  ShowdownResolveResult result;
  result.oldClockPosition = clock.position();

  result.highCard = determineHighCard(clock, plays, playCount);
  stagePlayedCards(clock, plays, playCount);

  if (result.highCard.valid && !result.highCard.tied &&
      result.highCard.winnerIndex >= 0) {
    result.clockCharged =
        clock.moveHand(result.highCard.winningCard.value(), clockwise);
    result.clockMoved = result.oldClockPosition != clock.position();
  } else if (result.highCard.valid) {
    clock.forceCharge();
    result.clockCharged = true;
    result.clockMoved = false;
  }

  result.newClockPosition = clock.position();
  return result;
}
