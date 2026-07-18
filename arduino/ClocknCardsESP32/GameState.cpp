#include "GameState.h"

#include "config.h"

#include <Arduino.h>

GameState::GameState() {
  setupDefaultPlayers();
}

Player& GameState::player(uint8_t index) {
  static Player kFallback;
  if (index >= _playerCount) {
    return kFallback;
  }
  return _players[index];
}

const Player& GameState::player(uint8_t index) const {
  return const_cast<GameState*>(this)->player(index);
}

void GameState::setupDefaultPlayers() {
  _playerCount = kMaxPlayers;
  _players[0].setName("P1", false);
  _players[1].setName("P2", true);
  _players[2].setName("P3", true);
  _players[3].setName("P4", true);
}

void GameState::setPlayerCount(uint8_t count) {
  if (count < 2) {
    count = 2;
  }
  if (count > kMaxPlayers) {
    count = kMaxPlayers;
  }
  _playerCount = count;
}

bool GameState::initializeGame(uint32_t seed) {
  _seed = seed;
  if (seed != 0) {
    randomSeed(seed);
  }

  _deck.reset();
  _clock.reset();
  _currentRound = 0;
  _gameEnded = false;

  for (uint8_t i = 0; i < _playerCount; i++) {
    _players[i].reset();
  }

  for (uint8_t i = 1; i < _playerCount; i++) {
    _players[i].setArchetype(
        (AIArchetype)(random((long)AIArchetype::Count)));
  }

  _hasOpeningCard = false;
  _openingCard = Card();

  _money.initializeWallets(_players, _playerCount);

  dealInitialHands();
  placeInitialCard();

  _initialized = true;
  return true;
}

void GameState::dealInitialHands() {
  for (uint8_t i = 0; i < _playerCount; i++) {
    Card dealt[kInitialHandSize];
    const uint8_t got = _deck.dealCards(dealt, kInitialHandSize);
    _players[i].addCards(dealt, got);
  }
}

void GameState::placeInitialCard() {
  Card initial;
  if (!_deck.deal(initial)) {
    return;
  }
  _openingCard = initial;
  _hasOpeningCard = true;
  _clock.moveHand(initial.value(), true);
}

#if CLOCKN_CARDS_SERIAL_CLI
void GameState::printStateDump() const {
  Serial.println('{');

  Serial.print("  \"round\": ");
  Serial.println(_currentRound);

  Serial.print("  \"seed\": ");
  Serial.println(_seed);

  Serial.print("  \"buyIn\": ");
  Serial.println(_initialBuyIn);

  Serial.print("  \"gameEnded\": ");
  Serial.println(_gameEnded ? "true" : "false");

  Serial.println("  \"players\": [");
  for (uint8_t i = 0; i < _playerCount; i++) {
    const Player& p = _players[i];
    Serial.print("    {\"name\":\"");
    Serial.print(p.name());
    Serial.print("\",\"isAI\":");
    Serial.print(p.isAI() ? "true" : "false");
    Serial.print(",\"wallet\":");
    Serial.print(p.wallet());
    Serial.print(",\"handSize\":");
    Serial.print(p.handSize());
    Serial.print(",\"hand\":");

    Serial.print('[');
    for (uint8_t c = 0; c < p.handSize(); c++) {
      if (c > 0) {
        Serial.print(',');
      }
      char buf[12];
      p.handCard(c).toShortString(buf, sizeof(buf));
      Serial.print('"');
      Serial.print(buf);
      Serial.print('"');
    }
    Serial.print(']');

    Serial.print(i + 1 < _playerCount ? "},\n" : "}\n");
  }
  Serial.println("  ],");

  Serial.println("  \"openingCard\": ");
  if (_hasOpeningCard) {
    char buf[12];
    _openingCard.toShortString(buf, sizeof(buf));
    Serial.print("    \"");
    Serial.print(buf);
    Serial.println('\"');
  } else {
    Serial.println("    null");
  }

  Serial.println("  \"clock\": {");
  Serial.print("    \"position\": ");
  Serial.println(_clock.position());
  Serial.print("    \"chargeCount\": ");
  Serial.println(_clock.chargeCount());
  Serial.print("    \"canClockout\": ");
  Serial.println(_clock.canClockout() ? "true" : "false");
  Serial.print("    \"payoutMultiplier\": ");
  Serial.println(_clock.payoutMultiplier());
  Serial.print("    \"totalBoardCoins\": ");
  Serial.println(_clock.totalBoardCoins());
  Serial.println("  },");

  Serial.println("  \"money\": {");
  Serial.print("    \"boardPool\": ");
  Serial.print(_money.boardCoinPool());
  Serial.println(',');
  Serial.print("    \"coinValue\": ");
  Serial.print(_money.coinValue());
  Serial.println(',');
  Serial.print("    \"total\": ");
  Serial.println(_money.getTotalMoney(_players, _playerCount));
  Serial.println("  },");

  Serial.println("  \"deck\": {");
  Serial.print("    \"remaining\": ");
  Serial.print(_deck.remaining());
  Serial.println(',');
  Serial.print("    \"isEmpty\": ");
  Serial.println(_deck.isEmpty() ? "true" : "false");
  Serial.println("  }");

  Serial.println('}');
}
#else
void GameState::printStateDump() const {}
#endif

void GameState::dealPlayerUpTo(uint8_t playerIndex, uint8_t targetSize) {
  if (playerIndex >= _playerCount) {
    return;
  }

  Player& p = _players[playerIndex];
  while (p.handSize() < targetSize && !_deck.isEmpty()) {
    Card card;
    if (!_deck.deal(card)) {
      break;
    }
    p.addCard(card);
  }
}

void GameState::dealUpToFive() {
  if (_deck.remaining() < _playerCount) {
    Card inHands[kMaxPlayers * Player::kMaxHand];
    uint8_t total = 0;
    for (uint8_t i = 0; i < _playerCount; i++) {
      const Player& p = _players[i];
      for (uint8_t c = 0; c < p.handSize(); c++) {
        inHands[total++] = p.handCard(c);
      }
    }

    Serial.print("Deck low — reshuffling (excluding ");
    Serial.print(total);
    Serial.println(" cards in player hands)");
    _deck.resetExcluding(inHands, total);
  }

  for (uint8_t i = 0; i < _playerCount; i++) {
    dealPlayerUpTo(i, kInitialHandSize);
  }
}

bool GameState::verifyCardIntegrity(bool& duplicateFound,
                                    uint8_t& totalCards) const {
  bool seen[4][14] = {};
  duplicateFound = false;
  totalCards = 0;

  auto track = [&](const Card& card) -> bool {
    if (!card.isValid()) {
      return false;
    }

    const uint8_t suit = (uint8_t)card.suit();
    const uint8_t value = card.value();
    if (seen[suit][value]) {
      duplicateFound = true;
      return false;
    }

    seen[suit][value] = true;
    totalCards++;
    return true;
  };

  for (uint8_t i = 0; i < _playerCount; i++) {
    const Player& p = _players[i];
    for (uint8_t c = 0; c < p.handSize(); c++) {
      if (!track(p.handCard(c))) {
        if (!duplicateFound) {
          return false;
        }
      }
    }
  }

  if (_hasOpeningCard && !track(_openingCard)) {
    return false;
  }

  for (uint8_t i = 0; i < _deck.remaining(); i++) {
    if (!track(_deck.cardAt(i))) {
      return false;
    }
  }

  return !duplicateFound && totalCards == Deck::kMaxCards;
}
