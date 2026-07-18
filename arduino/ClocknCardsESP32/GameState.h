#pragma once

#include <stdint.h>

#include "Clock.h"
#include "Deck.h"
#include "MoneyManager.h"
#include "Player.h"

class GameState {
 public:
  static constexpr uint8_t kMaxPlayers = 4;
  static constexpr uint8_t kInitialHandSize = 5;
  static constexpr uint16_t kDefaultBuyIn = 100;

  GameState();

  bool initializeGame(uint32_t seed = 0);
  bool isInitialized() const { return _initialized; }

  uint16_t currentRound() const { return _currentRound; }
  bool gameEnded() const { return _gameEnded; }
  uint8_t playerCount() const { return _playerCount; }
  void setPlayerCount(uint8_t count);

  Player& player(uint8_t index);
  const Player& player(uint8_t index) const;
  Player* players() { return _players; }
  const Player* players() const { return _players; }
  Deck& deck() { return _deck; }
  const Deck& deck() const { return _deck; }
  Clock& clock() { return _clock; }
  const Clock& clock() const { return _clock; }
  MoneyManager& money() { return _money; }
  const MoneyManager& money() const { return _money; }

  const Card& openingCard() const { return _openingCard; }
  bool hasOpeningCard() const { return _hasOpeningCard; }

  void printStateDump() const;
  bool verifyCardIntegrity(bool& duplicateFound, uint8_t& totalCards) const;

  void dealUpToFive();
  void incrementRound() { _currentRound++; }
  void markGameEnded() { _gameEnded = true; }

 private:
  void setupDefaultPlayers();
  void dealInitialHands();
  void placeInitialCard();
  void dealPlayerUpTo(uint8_t playerIndex, uint8_t targetSize);

  Player _players[kMaxPlayers];
  uint8_t _playerCount = 0;
  Deck _deck;
  Clock _clock;
  MoneyManager _money;
  uint16_t _currentRound = 0;
  uint16_t _initialBuyIn = kDefaultBuyIn;
  bool _gameEnded = false;
  bool _initialized = false;
  uint32_t _seed = 0;
  Card _openingCard;
  bool _hasOpeningCard = false;
};
