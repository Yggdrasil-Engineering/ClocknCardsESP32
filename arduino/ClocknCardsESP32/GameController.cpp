#include "GameController.h"

#include <Arduino.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "AIBrain.h"
#include "ClockScreen.h"
#include "PlayLog.h"
#include "SerialLog.h"

namespace {

void printCardShort(const Card& card) {
  char buf[12];
  card.toShortString(buf, sizeof(buf));
  CB_SERIAL_PRINT(buf);
}

}  // namespace

uint8_t GameController::parseDenomination(const char* str) {
  if (!str || !*str) {
    return 0;
  }

  if (str[0] == '1' && str[1] == '0') {
    return 10;
  }

  const char c = (char)tolower((unsigned char)str[0]);
  switch (c) {
    case 'a':
      return 1;
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
      return (uint8_t)(c - '0');
    case 't':
      return 10;
    case 'j':
      return 11;
    case 'q':
      return 12;
    case 'k':
      return 13;
    default: {
      const int value = atoi(str);
      if (value >= 1 && value <= 13) {
        return (uint8_t)value;
      }
      return 0;
    }
  }
}

bool GameController::startGame(uint32_t seed) {
  _phase = ControllerPhase::Idle;
  _displayRound = 0;
  _winnerIndex = -1;
  _winningCard = Card();
  _lastTied = false;
  _pendingAfterReveal = PendingAfterReveal::None;
  _events.reset();

  _state.initializeGame(seed);

  GameEvent start;
  start.type = GameEventType::GameStart;
  start.round = 0;
  _events.emit(start);

  CB_SERIAL_PRINTLN("=== Game started ===");
  CB_SERIAL_PRINTLN("You are P1. AI opponents auto-pass.");
  CB_SERIAL_PRINTLN("Commands: play <rank> <qty> | pass | dir cw|ccw | clockout yes|no | status | hand");
  CB_SERIAL_PRINTLN("Events log with [EVT] prefix — see: events summary");

  return startNextRound();
}

bool GameController::startNextRound() {
  if (_state.gameEnded()) {
    _phase = ControllerPhase::Finished;
    return false;
  }

  _state.clock().commitPendingCoins();

  MoneyManager& money = _state.money();
  Player* players = _state.players();

  if (money.isPlayerBankrupt(players[kHumanIndex])) {
    CB_SERIAL_PRINTLN("You are bankrupt — game over.");
    _state.markGameEnded();
    _phase = ControllerPhase::Finished;

    int8_t richest = -1;
    uint32_t maxWallet = 0;
    for (uint8_t i = 0; i < _state.playerCount(); i++) {
      if (!money.isPlayerBankrupt(players[i]) &&
          players[i].wallet() > maxWallet) {
        maxWallet = players[i].wallet();
        richest = (int8_t)i;
      }
    }

    if (richest >= 0) {
      money.settleBoardPoolTo(players, _state.playerCount(), (uint8_t)richest);
      _state.clock().clearAllCoins();
    }
    emitGameEnd("bankruptcy", richest);
    return false;
  }

  _displayRound++;
  _state.dealUpToFive();

  GameEvent round;
  round.type = GameEventType::RoundStart;
  round.round = _displayRound;
  _events.emit(round);

  CB_SERIAL_PRINTLN();
  printRoundHeader();
  printHand();

  _phase = ControllerPhase::AwaitingPlay;
  CB_SERIAL_PRINTLN("Your turn — play <rank> <qty> or pass");
  return true;
}

void GameController::printRoundHeader() const {
  CB_SERIAL_PRINT("--- Round ");
  CB_SERIAL_PRINT(_displayRound);
  CB_SERIAL_PRINT(" (state round ");
  CB_SERIAL_PRINT(_state.currentRound());
  CB_SERIAL_PRINT(") | Clock ");
  CB_SERIAL_PRINT(_state.clock().position());
  CB_SERIAL_PRINT(" | Deck ");
  CB_SERIAL_PRINT(_state.deck().remaining());
  CB_SERIAL_PRINTLN(" ---");
}

void GameController::printHand() const {
  const Player& human = _state.player(kHumanIndex);
  CB_SERIAL_PRINT("Your hand (");
  CB_SERIAL_PRINT(human.handSize());
  CB_SERIAL_PRINT(") $");
  CB_SERIAL_PRINTLN(human.wallet());

  for (uint8_t i = 0; i < human.handSize(); i++) {
    if (i > 0) {
      CB_SERIAL_PRINT(' ');
    }
    printCardShort(human.handCard(i));
  }
  CB_SERIAL_PRINTLN();
}

void GameController::printStatus() const {
  CB_SERIAL_PRINTLN();
  CB_SERIAL_PRINT("Phase: ");
  switch (_phase) {
    case ControllerPhase::Idle:
      CB_SERIAL_PRINTLN("idle");
      break;
    case ControllerPhase::AwaitingPlay:
      CB_SERIAL_PRINTLN("awaiting play");
      break;
    case ControllerPhase::AwaitingReveal:
      CB_SERIAL_PRINTLN("awaiting reveal");
      break;
    case ControllerPhase::AwaitingDirection:
      CB_SERIAL_PRINTLN("awaiting direction");
      break;
    case ControllerPhase::AwaitingClockout:
      CB_SERIAL_PRINTLN("awaiting clockout");
      break;
    case ControllerPhase::Finished:
      CB_SERIAL_PRINTLN("finished");
      break;
  }

  CB_SERIAL_PRINT("Game ended: ");
  CB_SERIAL_PRINTLN(_state.gameEnded() ? "yes" : "no");
  printRoundHeader();

  MoneyManager& money = _state.money();
  const Player* players = _state.players();
  for (uint8_t i = 0; i < _state.playerCount(); i++) {
    CB_SERIAL_PRINT("  P");
    CB_SERIAL_PRINT(i);
    CB_SERIAL_PRINT(' ');
    CB_SERIAL_PRINT(players[i].name());
    CB_SERIAL_PRINT(" $");
    CB_SERIAL_PRINT(players[i].wallet());
    CB_SERIAL_PRINT(" (");
    CB_SERIAL_PRINT(players[i].handSize());
    CB_SERIAL_PRINT(" cards)");
    if (money.isPlayerBankrupt(players[i])) {
      CB_SERIAL_PRINT(" BANKRUPT");
    }
    CB_SERIAL_PRINTLN();
  }

  CB_SERIAL_PRINT("Board pool: $");
  CB_SERIAL_PRINTLN(money.boardCoinPool());
  CB_SERIAL_PRINT("Clock pos ");
  CB_SERIAL_PRINT(_state.clock().position());
  CB_SERIAL_PRINT(" charge ");
  CB_SERIAL_PRINTLN(_state.clock().chargeCount());
}

void GameController::collectAiPlays(PlayerPlay* plays, uint8_t& playCount) {
  for (uint8_t i = 1; i < _state.playerCount(); i++) {
    const uint8_t aiIndex = (uint8_t)(i - 1);

    GameEvent thinkStart;
    thinkStart.type = GameEventType::AiThinking;
    thinkStart.round = _displayRound;
    thinkStart.aiIndex = aiIndex;
    thinkStart.boolValue = true;
    _events.emit(thinkStart);

    Player& aiPlayer = _state.player(i);
    plays[playCount].playerIndex = i;
    plays[playCount].cardCount = 0;

    const bool bankrupt = !_state.money().canPlayerPlay(aiPlayer);
    if (!bankrupt) {
      const AIPlay rawPlay =
          AIBrain::selectCards(aiPlayer, _state.clock(), _state.money());
      const AIPlay aiPlay =
          AIBrain::applyDifficulty(rawPlay, aiPlayer, _aiDifficulty);

      if (aiPlay.denomination != 0 && aiPlay.quantity > 0) {
        for (uint8_t h = 0;
             h < aiPlayer.handSize() && plays[playCount].cardCount < aiPlay.quantity;
             h++) {
          if (aiPlayer.handCard(h).value() == aiPlay.denomination) {
            plays[playCount].cards[plays[playCount].cardCount++] =
                aiPlayer.handCard(h);
          }
        }
      }
    }

    GameEvent thinkEnd;
    thinkEnd.type = GameEventType::AiThinking;
    thinkEnd.round = _displayRound;
    thinkEnd.aiIndex = aiIndex;
    thinkEnd.boolValue = false;
    _events.emit(thinkEnd);

    emitCardsPlayed(i, plays[playCount].cardCount, bankrupt);

    CB_SERIAL_PRINT("  ");
    CB_SERIAL_PRINT(aiPlayer.name());
    if (bankrupt) {
      CB_SERIAL_PRINTLN(" bankrupt (skip)");
    } else if (plays[playCount].cardCount == 0) {
      CB_SERIAL_PRINTLN(" passes");
    } else {
      CB_SERIAL_PRINT(" plays ");
      CB_SERIAL_PRINT(plays[playCount].cardCount);
      CB_SERIAL_PRINT("x ");
      printCardShort(plays[playCount].cards[0]);
      CB_SERIAL_PRINTLN();
    }

    playCount++;
  }
}

void GameController::storeRoundLog(const PlayerPlay* plays, uint8_t playCount) {
  _roundLogCount = playCount;
  for (uint8_t i = 0; i < playCount; i++) {
    _roundLog[i] = plays[i];
    _roundLogBankrupt[i] = _state.money().isPlayerBankrupt(
        _state.player(plays[i].playerIndex));
  }
}

void GameController::writeRoundPlaysToLog(ClockScreen& screen,
                                          uint8_t localIndex) const {
  PlayLog::Entry entries[GameState::kMaxPlayers] = {};
  for (uint8_t i = 0; i < _roundLogCount; i++) {
    const uint8_t idx = _roundLog[i].playerIndex;
    if (idx >= GameState::kMaxPlayers) {
      continue;
    }
    entries[idx].cardCount = _roundLog[i].cardCount;
    entries[idx].bankrupt = _roundLogBankrupt[i];
    if (_roundLog[i].cardCount > 0) {
      entries[idx].card = _roundLog[i].cards[0];
    }
  }
  PlayLog::addRound(screen, _state, localIndex, entries);
}

bool GameController::roundLogPlay(uint8_t i, uint8_t& playerIndex, Card& card,
                                  uint8_t& cardCount) const {
  if (i >= _roundLogCount) {
    return false;
  }
  playerIndex = _roundLog[i].playerIndex;
  cardCount = _roundLog[i].cardCount;
  card = (cardCount > 0) ? _roundLog[i].cards[0] : Card();
  return true;
}

void GameController::toShowdownPlays(const PlayerPlay* in, uint8_t inCount,
                                     ShowdownPlay* out) {
  for (uint8_t i = 0; i < inCount; i++) {
    out[i].playerIndex = in[i].playerIndex;
    out[i].cardCount = in[i].cardCount;
    for (uint8_t c = 0; c < in[i].cardCount; c++) {
      out[i].cards[c] = in[i].cards[c];
    }
  }
}

bool GameController::resolvePlays(const PlayerPlay* plays, uint8_t playCount) {
  storeRoundLog(plays, playCount);

  bool anyCards = false;
  for (uint8_t i = 0; i < playCount; i++) {
    if (plays[i].cardCount > 0) {
      anyCards = true;
      break;
    }
  }

  if (!anyCards) {
    GameEvent skipped;
    skipped.type = GameEventType::RoundSkipped;
    skipped.round = _displayRound;
    _events.emit(skipped);
    CB_SERIAL_PRINTLN("No cards played this round.");
    return false;
  }

  _state.incrementRound();

  ShowdownPlay showdownPlays[GameState::kMaxPlayers];
  toShowdownPlays(plays, playCount, showdownPlays);

  Clock& clock = _state.clock();
  MoneyManager& money = _state.money();
  Player* players = _state.players();

  const HighCardResult result =
      GameEngine::determineHighCard(clock, showdownPlays, playCount);

  money.chargeCardPlay(players, _state.playerCount(), showdownPlays,
                       playCount);
  GameEngine::stagePlayedCards(clock, showdownPlays, playCount);

  for (uint8_t i = 0; i < playCount; i++) {
    if (plays[i].cardCount > 0) {
      players[plays[i].playerIndex].removeCards(plays[i].cards,
                                                plays[i].cardCount);
    }
  }

  _lastTied = result.tied;
  _winnerIndex = result.winnerIndex;
  _winningCard = result.winningCard;

  CB_SERIAL_PRINTLN("Showdown:");
  if (result.tied) {
    CB_SERIAL_PRINT("  TIE — high ");
    printCardShort(result.winningCard);
    CB_SERIAL_PRINTLN();
  } else if (result.winnerIndex >= 0) {
    CB_SERIAL_PRINT("  Winner P");
    CB_SERIAL_PRINT(result.winnerIndex + 1);
    CB_SERIAL_PRINT(" with ");
    printCardShort(result.winningCard);
    CB_SERIAL_PRINTLN();
  }

  if (result.tied) {
    _pendingAfterReveal = PendingAfterReveal::TieCharge;
  } else if (result.winnerIndex == (int8_t)kHumanIndex) {
    _pendingAfterReveal = PendingAfterReveal::HumanDirection;
  } else if (result.winnerIndex >= 0) {
    _pendingAfterReveal = PendingAfterReveal::AiDirection;
  } else {
    _pendingAfterReveal = PendingAfterReveal::None;
  }
  _phase = ControllerPhase::AwaitingReveal;

  emitRoundResult();
  emitWalletUpdated();
  emitCoinsUpdated();
  return true;
}

void GameController::emitCardsPlayed(uint8_t playerIndex, uint8_t cardCount,
                                     bool bankrupt) {
  GameEvent event;
  event.type = GameEventType::CardsPlayed;
  event.round = _displayRound;
  event.playerIndex = playerIndex;
  event.cardCount = cardCount;
  event.boolValue = bankrupt;
  _events.emit(event);
}

void GameController::emitRoundResult() {
  GameEvent event;
  event.type = GameEventType::RoundResult;
  event.round = _displayRound;
  event.tied = _lastTied;
  event.winnerIndex = _winnerIndex;
  if (_winningCard.isValid()) {
    event.winCardValue = _winningCard.value();
    event.winCardSuit = (uint8_t)_winningCard.suit();
  }
  _events.emit(event);
}

void GameController::emitWalletUpdated() {
  GameEvent event;
  event.type = GameEventType::WalletUpdated;
  event.round = _displayRound;
  event.amount = _state.money().boardCoinPool();
  _events.emit(event);
}

void GameController::emitCoinsUpdated() {
  GameEvent event;
  event.type = GameEventType::CoinsUpdated;
  event.round = _displayRound;
  event.amount = _state.clock().totalBoardCoins();
  _events.emit(event);
}

void GameController::emitClockMoved(uint8_t oldPos, uint8_t newPos, bool charged,
                                    bool tie, bool clockwise) {
  GameEvent event;
  event.type = GameEventType::ClockMoved;
  event.round = _displayRound;
  event.oldClockPos = oldPos;
  event.newClockPos = newPos;
  event.clockCharged = charged;
  event.tied = tie;
  event.clockwise = clockwise;
  _events.emit(event);
}

void GameController::emitGameEnd(const char* reason, int8_t winnerIndex) {
  GameEvent event;
  event.type = GameEventType::GameEnd;
  event.round = _displayRound;
  event.winnerIndex = winnerIndex;
  if (reason) {
    strncpy(event.reason, reason, sizeof(event.reason) - 1);
  }
  _events.emit(event);
}

void GameController::emitClockoutWin(int8_t winnerIndex, uint32_t payout) {
  GameEvent event;
  event.type = GameEventType::ClockoutWin;
  event.round = _displayRound;
  event.winnerIndex = winnerIndex;
  event.amount = payout;
  _events.emit(event);
}

void GameController::applyDirection(bool clockwise) {
  if (!_winningCard.isValid()) {
    return;
  }

  Clock& clock = _state.clock();
  const uint8_t oldPos = clock.position();
  const bool charged =
      clock.moveHand(_winningCard.value(), clockwise);

  CB_SERIAL_PRINT("Clock ");
  CB_SERIAL_PRINT(oldPos);
  CB_SERIAL_PRINT(" -> ");
  CB_SERIAL_PRINT(clock.position());
  CB_SERIAL_PRINT(clockwise ? " (cw)" : " (ccw)");
  CB_SERIAL_PRINTLN(charged ? " CHARGED" : "");

  emitClockMoved(oldPos, clock.position(), charged, false, clockwise);
}

void GameController::applyTieCharge() {
  const uint8_t pos = _state.clock().position();
  _state.clock().forceCharge();
  CB_SERIAL_PRINTLN("Tie — clock holds, charge forced");
  emitClockMoved(pos, pos, true, true, true);
}

bool GameController::handleClockoutPrompt() {
  if (_lastTied || _winnerIndex < 0) {
    return false;
  }

  if (_winnerIndex != (int8_t)kHumanIndex) {
    CB_SERIAL_PRINTLN("AI won — no clockout prompt");
    return false;
  }

  const uint8_t pos = _state.clock().position();
  const uint8_t coins = _state.clock().boundCoinsAt(pos);
  if (coins == 0) {
    return false;
  }

  const uint32_t payout = _state.money().estimateClockoutPayout(
      _state.players(), _state.playerCount(), kHumanIndex, coins,
      _state.clock().chargeCount(), _state.currentRound());

  CB_SERIAL_PRINT("Clockout available at ");
  CB_SERIAL_PRINT(pos);
  CB_SERIAL_PRINT(" (");
  CB_SERIAL_PRINT(coins);
  CB_SERIAL_PRINT(" coins, est. $");
  CB_SERIAL_PRINT(payout);
  CB_SERIAL_PRINTLN(") — clockout yes|no");

  GameEvent prompt;
  prompt.type = GameEventType::ClockoutPrompt;
  prompt.round = _displayRound;
  prompt.newClockPos = pos;
  prompt.bindCoins = coins;
  prompt.amount = payout;
  _events.emit(prompt);

  _phase = ControllerPhase::AwaitingClockout;
  return true;
}

bool GameController::handleAiClockout() {
  if (_lastTied || _winnerIndex < 0) {
    return false;
  }
  if (_winnerIndex == (int8_t)kHumanIndex) {
    return handleClockoutPrompt();
  }

  const uint8_t pos = _state.clock().position();
  const uint8_t coins = _state.clock().boundCoinsAt(pos);
  if (coins == 0) {
    return false;
  }

  const bool rawClockout =
      AIBrain::decideClockout(_state.player((uint8_t)_winnerIndex),
                              _state.clock(), _state.money(),
                              _state.currentRound());
  const bool wantClockout =
      AIBrain::applyClockoutDifficulty(rawClockout, _aiDifficulty);
  if (!wantClockout) {
    CB_SERIAL_PRINT("  AI declines clockout at ");
    CB_SERIAL_PRINTLN(pos);
    return false;
  }

  const uint32_t payout = _state.money().executeClockout(
      _state.players(), _state.playerCount(), (uint8_t)_winnerIndex,
      coins, _state.clock().chargeCount(), _state.currentRound());

  _state.clock().clearAllCoins();

  CB_SERIAL_PRINT("AI CLOCKOUT! P");
  CB_SERIAL_PRINT(_winnerIndex + 1);
  CB_SERIAL_PRINT(" wins $");
  CB_SERIAL_PRINTLN(payout);

  emitWalletUpdated();
  emitCoinsUpdated();

  if (checkBankruptcyEnd("clockout")) {
    return true;
  }

  emitClockoutWin(_winnerIndex, payout);
  return false;
}

void GameController::finishRoundAndAdvance() {
  if (checkBankruptcyEnd()) {
    return;
  }
  startNextRound();
}

bool GameController::checkBankruptcyEnd(const char* reason) {
  const BankruptcyResult end =
      _state.money().getBankruptcyGameEnd(_state.players(),
                                          _state.playerCount());
  if (!end.shouldEnd) {
    return false;
  }

  _state.markGameEnded();
  _phase = ControllerPhase::Finished;

  if (end.winnerIndex >= 0) {
    _state.money().settleBoardPoolTo(_state.players(), _state.playerCount(),
                                     (uint8_t)end.winnerIndex);
    _state.clock().clearAllCoins();

    CB_SERIAL_PRINT("Game over — P");
    CB_SERIAL_PRINT(end.winnerIndex + 1);
    CB_SERIAL_PRINT(" wins (bankruptcy). Wallet $");
    CB_SERIAL_PRINTLN(_state.player((uint8_t)end.winnerIndex).wallet());
    if (!_state.money().validateZeroSum(_state.players(),
                                        _state.playerCount())) {
      CB_SERIAL_PRINT("WARNING: money total $");
      CB_SERIAL_PRINT(_state.money().getTotalMoney(_state.players(),
                                                _state.playerCount()));
      CB_SERIAL_PRINT(" != expected $");
      CB_SERIAL_PRINTLN(_state.money().expectedTotal());
    }
    emitGameEnd(reason ? reason : "bankruptcy", end.winnerIndex);
  } else {
    CB_SERIAL_PRINTLN("Game over — all players bankrupt");
    emitGameEnd(reason ? reason : "bankruptcy", -1);
  }
  return true;
}

bool GameController::submitPlay(uint8_t denomination, uint8_t quantity) {
  if (_phase != ControllerPhase::AwaitingPlay) {
    CB_SERIAL_PRINTLN("Not waiting for a play");
    return false;
  }

  if (denomination < 1 || denomination > 13 || quantity == 0 || quantity > 4) {
    CB_SERIAL_PRINTLN("Use play <rank 1-13> <qty 1-4>");
    return false;
  }

  Player& human = _state.player(kHumanIndex);
  if (!_state.money().canPlayerPlay(human)) {
    CB_SERIAL_PRINTLN("You are bankrupt");
    return checkBankruptcyEnd();
  }

  PlayerPlay plays[GameState::kMaxPlayers];
  uint8_t playCount = 0;

  plays[0].playerIndex = kHumanIndex;
  plays[0].cardCount = 0;
  for (uint8_t i = 0; i < human.handSize() && plays[0].cardCount < quantity &&
                      plays[0].cardCount < 4;
       i++) {
    const Card& card = human.handCard(i);
    if (card.value() == denomination) {
      plays[0].cards[plays[0].cardCount++] = card;
    }
  }

  if (plays[0].cardCount == 0) {
    CB_SERIAL_PRINTLN("You don't have those cards");
    return false;
  }

  CB_SERIAL_PRINT("You play ");
  for (uint8_t i = 0; i < plays[0].cardCount; i++) {
    if (i > 0) {
      CB_SERIAL_PRINT(' ');
    }
    printCardShort(plays[0].cards[i]);
  }
  CB_SERIAL_PRINTLN();
  emitCardsPlayed(kHumanIndex, plays[0].cardCount);

  playCount = 1;
  collectAiPlays(plays, playCount);

  if (!resolvePlays(plays, playCount)) {
    finishRoundAndAdvance();
    return true;
  }

  return true;
}

bool GameController::submitPass() {
  if (_phase != ControllerPhase::AwaitingPlay) {
    CB_SERIAL_PRINTLN("Not waiting for a play");
    return false;
  }

  PlayerPlay plays[GameState::kMaxPlayers];
  uint8_t playCount = 0;

  plays[0].playerIndex = kHumanIndex;
  plays[0].cardCount = 0;
  CB_SERIAL_PRINTLN("You pass");
  emitCardsPlayed(kHumanIndex, 0);
  playCount = 1;

  collectAiPlays(plays, playCount);

  if (!resolvePlays(plays, playCount)) {
    finishRoundAndAdvance();
    return true;
  }

  return true;
}

bool GameController::continueAfterReveal() {
  if (_phase != ControllerPhase::AwaitingReveal) {
    return false;
  }

  const PendingAfterReveal pending = _pendingAfterReveal;
  _pendingAfterReveal = PendingAfterReveal::None;

  switch (pending) {
    case PendingAfterReveal::TieCharge:
      applyTieCharge();
      finishRoundAndAdvance();
      return true;

    case PendingAfterReveal::HumanDirection:
      _phase = ControllerPhase::AwaitingDirection;
      CB_SERIAL_PRINTLN("You won! dir cw|ccw");
      return true;

    case PendingAfterReveal::AiDirection: {
      const bool rawCw = AIBrain::chooseDirection(
          _state.player((uint8_t)_winnerIndex), _winningCard.value(),
          _state.clock());
      const bool cw = AIBrain::applyDirectionDifficulty(rawCw, _aiDifficulty);
      CB_SERIAL_PRINT("AI chooses direction: ");
      CB_SERIAL_PRINTLN(cw ? "cw" : "ccw");
      applyDirection(cw);

      if (handleAiClockout()) {
        return true;
      }

      finishRoundAndAdvance();
      return true;
    }

    default:
      finishRoundAndAdvance();
      return true;
  }
}

bool GameController::submitDirection(bool clockwise) {
  if (_phase != ControllerPhase::AwaitingDirection) {
    CB_SERIAL_PRINTLN("Not waiting for direction");
    return false;
  }

  applyDirection(clockwise);

  if (handleClockoutPrompt()) {
    return true;
  }

  finishRoundAndAdvance();
  return true;
}

bool GameController::submitClockout(bool yes) {
  if (_phase != ControllerPhase::AwaitingClockout) {
    CB_SERIAL_PRINTLN("Not waiting for clockout decision");
    return false;
  }

  GameEvent decision;
  decision.type = GameEventType::ClockoutDecision;
  decision.round = _displayRound;
  decision.boolValue = yes;
  _events.emit(decision);

  if (!yes) {
    CB_SERIAL_PRINTLN("Continuing game");
    finishRoundAndAdvance();
    return true;
  }

  const uint8_t pos = _state.clock().position();
  const uint8_t bindLevel = _state.clock().boundCoinsAt(pos);
  const uint32_t payout = _state.money().executeClockout(
      _state.players(), _state.playerCount(), kHumanIndex, bindLevel,
      _state.clock().chargeCount(), _state.currentRound());

  _state.clock().clearAllCoins();

  CB_SERIAL_PRINT("CLOCKOUT! P1 wins $");
  CB_SERIAL_PRINTLN(payout);
  CB_SERIAL_PRINT("Wallet $");
  CB_SERIAL_PRINTLN(_state.player(kHumanIndex).wallet());

  emitWalletUpdated();
  emitCoinsUpdated();

  if (checkBankruptcyEnd("clockout")) {
    return true;
  }

  emitClockoutWin((int8_t)kHumanIndex, payout);
  finishRoundAndAdvance();
  return true;
}
