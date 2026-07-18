#include "SerialConsole.h"

#include "UiBridge.h"
#include "WiFiNetworkManager.h"

#include "config.h"

#include <Arduino.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace {

char* trim(char* s) {
  while (*s && isspace((unsigned char)*s)) {
    s++;
  }
  if (*s == 0) {
    return s;
  }
  char* end = s + strlen(s) - 1;
  while (end > s && isspace((unsigned char)*end)) {
    *end-- = '\0';
  }
  return s;
}

#if CLOCKN_CARDS_SERIAL_CLI
void printCard(const Card& card) {
  char buf[12];
  card.toShortString(buf, sizeof(buf));
  Serial.print(buf);
}
#endif

}  // namespace

void SerialConsole::begin() {
  _lineLen = 0;
  showdownReset();
#if CLOCKN_CARDS_SERIAL_CLI
  Serial.println(F("Serial ready"));
#endif
}

void SerialConsole::poll() {
#if CLOCKN_CARDS_SERIAL_CLI
  while (Serial.available() > 0) {
    const char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (_lineLen > 0) {
        _lineBuf[_lineLen] = '\0';
        handleLine(_lineBuf);
        _lineLen = 0;
      }
      continue;
    }

    if (_lineLen < sizeof(_lineBuf) - 1) {
      _lineBuf[_lineLen++] = c;
    }
  }
#endif
}

void SerialConsole::handleLine(char* line) {
#if !CLOCKN_CARDS_SERIAL_CLI
  (void)line;
#else
  line = trim(line);
  if (*line == '\0') {
    return;
  }

  char* arg = strchr(line, ' ');
  if (arg) {
    *arg = '\0';
    arg = trim(arg + 1);
    if (*arg == '\0') {
      arg = nullptr;
    }
  }

  char* cmd = line;
  for (char* p = cmd; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  // All serial commands gated — see CLOCKN_CARDS_SERIAL_CLI in config.h
  if (strcmp(cmd, "help") == 0) {
    printHelp();
  } else if (strcmp(cmd, "deck") == 0) {
    cmdDeck(arg);
  } else if (strcmp(cmd, "clock") == 0) {
    cmdClock(arg);
  } else if (strcmp(cmd, "state") == 0) {
    cmdState(arg);
  } else if (strcmp(cmd, "showdown") == 0) {
    cmdShowdown(arg);
  } else if (strcmp(cmd, "money") == 0) {
    cmdMoney(arg);
  } else if (strcmp(cmd, "game") == 0) {
    cmdGame(arg);
  } else if (strcmp(cmd, "play") == 0) {
    cmdPlay(arg);
  } else if (strcmp(cmd, "pass") == 0) {
    _controller.submitPass();
  } else if (strcmp(cmd, "dir") == 0) {
    cmdDir(arg);
  } else if (strcmp(cmd, "clockout") == 0) {
    cmdClockout(arg);
  } else if (strcmp(cmd, "status") == 0) {
    _controller.printStatus();
  } else if (strcmp(cmd, "hand") == 0) {
    _controller.printHand();
  } else if (strcmp(cmd, "events") == 0) {
    cmdEvents(arg);
  } else if (strcmp(cmd, "ui") == 0) {
    cmdUi(arg);
  } else if (strcmp(cmd, "net") == 0) {
    cmdNet(arg);
  } else {
    Serial.print(F("Unknown: "));
    Serial.println(cmd);
  }
#endif
}

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::printHelp() const {
  Serial.println();
  Serial.println("Deck commands:");
  Serial.println("  deck shuffle");
  Serial.println("  deck deal <n>");
  Serial.println("  deck count");
  Serial.println("  deck reset");
  Serial.println("  deck verify");
  Serial.println();
  Serial.println("Clock commands:");
  Serial.println("  clock pos");
  Serial.println("  clock move <steps> cw|ccw");
  Serial.println("  clock bind <pos> <coins>");
  Serial.println("  clock bindings");
  Serial.println("  clock reset");
  Serial.println();
  Serial.println("State commands:");
  Serial.println("  state init [seed]");
  Serial.println("  state dump");
  Serial.println("  state verify");
  Serial.println();
  Serial.println("Showdown commands:");
  Serial.println("  showdown reset");
  Serial.println("  showdown clock <pos>");
  Serial.println("  showdown clear");
  Serial.println("  showdown play <player> <card> [card...]");
  Serial.println("  showdown judge");
  Serial.println("  showdown resolve [cw|ccw]");
  Serial.println("  showdown test higher|trump|ace|ace-king|tie|all");
  Serial.println("  Card format: Kc 7s Ah 10d  (rank + suit)");
  Serial.println();
  Serial.println("Money commands:");
  Serial.println("  money wallets");
  Serial.println("  money reset");
  Serial.println("  money charge <player> <cards>");
  Serial.println("  money set <player> <amount>");
  Serial.println("  money payout <bind> <charge> <round>");
  Serial.println("  money clockout <winner> <bind> <charge> <round>");
  Serial.println("  money board");
  Serial.println("  money bankrupt");
  Serial.println("  money zerosum");
  Serial.println("  money test charge|payout|bankrupt|clockout|all");
  Serial.println();
  Serial.println("Game commands:");
  Serial.println("  game start [seed]");
  Serial.println("  play <rank> <qty>   (e.g. play 7 2)");
  Serial.println("  pass");
  Serial.println("  dir cw | dir ccw");
  Serial.println("  clockout yes | clockout no");
  Serial.println("  status | hand");
  Serial.println();
  Serial.println("Event commands:");
  Serial.println("  events summary");
  Serial.println("  events last [n]");
  Serial.println("  events on | events off");
  Serial.println("  events clear");
  Serial.println();
  Serial.println("UI commands:");
  Serial.println("  ui clock");
  Serial.println("  ui menu");
  Serial.println();
  Serial.println("Network commands:");
  Serial.println("  net host");
  Serial.println("  net join <ssid>");
  Serial.println("  net scan");
  Serial.println("  net stop");
  Serial.println("  net status");
  Serial.println("  net send <json>");
  Serial.println("  net log on|off");
  Serial.println();
}
#else
void SerialConsole::printHelp() const {
  (void)0;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdDeck(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: deck shuffle | deal <n> | count | reset | verify");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  Deck& deck = _game.deck();

  if (strcmp(sub, "shuffle") == 0) {
    deck.shuffle();
    Serial.print("Deck shuffled (");
    Serial.print(deck.remaining());
    Serial.println(" cards)");
    return;
  }

  if (strcmp(sub, "count") == 0) {
    Serial.println(deck.remaining());
    return;
  }

  if (strcmp(sub, "reset") == 0) {
    deck.reset();
    Serial.println("Deck reset and shuffled");
    return;
  }

  if (strcmp(sub, "verify") == 0) {
    const uint8_t remaining = deck.remaining();
    const bool unique = deck.verifyUnique();

    Serial.print("verify: ");
    Serial.print(remaining);
    Serial.print(" cards, ");
    Serial.println(unique ? "all unique" : "DUPLICATE found");

    if (remaining == Deck::kMaxCards && unique) {
      Serial.println("verify: full 52-card deck PASS");
    }
    return;
  }

  if (strcmp(sub, "deal") == 0) {
    char* countStr = strtok(nullptr, " ");
    if (!countStr) {
      Serial.println("Usage: deck deal <n>");
      return;
    }

    const int count = atoi(countStr);
    if (count <= 0 || count > Deck::kMaxCards) {
      Serial.println("deal count must be 1-52");
      return;
    }

    Card dealt[Deck::kMaxCards];
    const uint8_t got = deck.dealCards(dealt, (uint8_t)count);

    Serial.print("Dealt ");
    Serial.print(got);
    Serial.print(got == 1 ? " card: " : " cards: ");
    for (uint8_t i = 0; i < got; i++) {
      if (i > 0) {
        Serial.print(' ');
      }
      printCard(dealt[i]);
    }
    Serial.println();
    Serial.print("Remaining: ");
    Serial.println(deck.remaining());
    return;
  }

  Serial.println("Usage: deck shuffle | deal <n> | count | reset | verify");
}
#else
void SerialConsole::cmdDeck(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdState(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: state init [seed] | dump | verify");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(sub, "init") == 0) {
    char* seedStr = strtok(nullptr, " ");
    uint32_t seed = 0;
    if (seedStr && *seedStr) {
      seed = (uint32_t)strtoul(seedStr, nullptr, 10);
    }

    _game.initializeGame(seed);
    Serial.print("Game initialized (4 players, seed=");
    Serial.print(seed);
    Serial.println(')');

    for (uint8_t i = 0; i < _game.playerCount(); i++) {
      const Player& p = _game.player(i);
      Serial.print("  ");
      Serial.print(p.name());
      Serial.print(": ");
      Serial.print(p.handSize());
      Serial.println(" cards");
    }

    Serial.print("Clock position: ");
    Serial.println(_game.clock().position());
    if (_game.hasOpeningCard()) {
      Serial.print("Opening card: ");
      char buf[12];
      _game.openingCard().toShortString(buf, sizeof(buf));
      Serial.println(buf);
    }
    Serial.print("Deck remaining: ");
    Serial.println(_game.deck().remaining());
    return;
  }

  if (!_game.isInitialized()) {
    Serial.println("Run 'state init' first");
    return;
  }

  if (strcmp(sub, "dump") == 0) {
    _game.printStateDump();
    return;
  }

  if (strcmp(sub, "verify") == 0) {
    bool pass = true;

    for (uint8_t i = 0; i < _game.playerCount(); i++) {
      if (_game.player(i).handSize() != GameState::kInitialHandSize) {
        Serial.print("verify: ");
        Serial.print(_game.player(i).name());
        Serial.print(" has ");
        Serial.print(_game.player(i).handSize());
        Serial.println(" cards (expected 5)");
        pass = false;
      }
    }

    bool duplicateFound = false;
    uint8_t totalCards = 0;
    const bool integrity = _game.verifyCardIntegrity(duplicateFound, totalCards);

    if (duplicateFound) {
      Serial.println(
          "verify: same suit+rank appears twice (impossible in one deck)");
      pass = false;
    } else if (totalCards != Deck::kMaxCards) {
      Serial.print("verify: card count ");
      Serial.print(totalCards);
      Serial.println("/52 (hands + opening card + deck)");
      pass = false;
    } else {
      Serial.println("verify: all 52 unique cards accounted for");
    }

    if (integrity && pass) {
      Serial.println("verify: PASS");
    } else {
      Serial.println("verify: FAIL");
    }
    return;
  }

  Serial.println("Usage: state init [seed] | dump | verify");
}
#else
void SerialConsole::cmdState(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdClock(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: clock pos | move <steps> cw|ccw | bind <pos> <coins>");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  Clock& clock = _game.clock();

  if (strcmp(sub, "pos") == 0) {
    Serial.print("Position: ");
    Serial.print(clock.position());
    Serial.print("  Charge: ");
    Serial.print(clock.chargeCount());
    Serial.print("  Clockout: ");
    Serial.println(clock.canClockout() ? "yes" : "no");
    return;
  }

  if (strcmp(sub, "reset") == 0) {
    clock.reset();
    uiRequestClockRedraw();
    Serial.println("Clock reset (position 13, no bindings)");
    return;
  }

  if (strcmp(sub, "bindings") == 0) {
    bool any = false;
    for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
      const uint8_t coins = clock.coinsAt(pos);
      if (coins > 0) {
        if (!any) {
          Serial.println("Bindings:");
          any = true;
        }
        Serial.print("  ");
        Serial.print(pos);
        Serial.print(": ");
        Serial.println(coins);
      }
    }
    if (!any) {
      Serial.println("No bindings");
    }
    return;
  }

  if (strcmp(sub, "move") == 0) {
    char* stepsStr = strtok(nullptr, " ");
    char* dirStr = strtok(nullptr, " ");
    if (!stepsStr || !dirStr) {
      Serial.println("Usage: clock move <steps> cw|ccw");
      return;
    }

    const int steps = atoi(stepsStr);
    if (steps <= 0 || steps > 52) {
      Serial.println("steps must be 1-52");
      return;
    }

    bool clockwise = true;
    if (strcmp(dirStr, "cw") == 0 || strcmp(dirStr, "clockwise") == 0) {
      clockwise = true;
    } else if (strcmp(dirStr, "ccw") == 0 ||
               strcmp(dirStr, "counterclockwise") == 0 ||
               strcmp(dirStr, "counter-clockwise") == 0) {
      clockwise = false;
    } else {
      Serial.println("direction must be cw or ccw");
      return;
    }

    const uint8_t oldPos = clock.position();
    const bool charged = clock.moveHand((uint8_t)steps, clockwise);
    Serial.print("Moved ");
    Serial.print(oldPos);
    Serial.print(" -> ");
    Serial.print(clock.position());
    Serial.print(charged ? "  CHARGED (count " : "  (charge ");
    Serial.print(clock.chargeCount());
    Serial.println(charged ? ")" : " unchanged)");
    uiRequestClockRedraw();
    return;
  }

  if (strcmp(sub, "bind") == 0) {
    char* posStr = strtok(nullptr, " ");
    char* coinsStr = strtok(nullptr, " ");
    if (!posStr || !coinsStr) {
      Serial.println("Usage: clock bind <pos> <coins>");
      return;
    }

    const int pos = atoi(posStr);
    const int coins = atoi(coinsStr);
    if (pos < 1 || pos > Clock::kPositions) {
      Serial.println("position must be 1-13");
      return;
    }
    if (coins <= 0) {
      Serial.println("coins must be positive");
      return;
    }

    const uint8_t before = clock.coinsAt((uint8_t)pos);
    if (!clock.bindCoins((uint8_t)pos, (uint8_t)coins)) {
      Serial.print("bind failed (max ");
      Serial.print(Clock::kMaxCoinsPerPosition);
      Serial.print(" per position, currently ");
      Serial.print(before);
      Serial.println(")");
      return;
    }

    Serial.print("Bound ");
    Serial.print(coins);
    Serial.print(" at position ");
    Serial.print(pos);
    Serial.print(" (total ");
    Serial.print(clock.coinsAt((uint8_t)pos));
    Serial.println(")");
    uiRequestClockRedraw();
    return;
  }

  Serial.println("Usage: clock pos | move <steps> cw|ccw | bind <pos> <coins>");
}
#else
void SerialConsole::cmdClock(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdUi(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: ui clock | ui menu");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(sub, "clock") == 0) {
    uiSetMode(UiScreenMode::ClockView);
    Serial.println("UI: clock view");
    return;
  }

  if (strcmp(sub, "menu") == 0) {
    uiSetMode(UiScreenMode::MainMenu);
    Serial.println("UI: main menu");
    return;
  }

  Serial.println("Usage: ui clock | ui menu");
}
#else
void SerialConsole::cmdUi(char* arg) {
  (void)arg;
}
#endif

void SerialConsole::showdownReset() {
  _showdownClock.reset();
  showdownClearPlays();
}

void SerialConsole::showdownClearPlays() {
  _showdownPlayCount = 0;
  for (uint8_t i = 0; i < GameState::kMaxPlayers; i++) {
    _showdownPlays[i] = ShowdownPlay{};
  }
}

#if CLOCKN_CARDS_SERIAL_CLI
ShowdownPlay* SerialConsole::showdownFindPlay(uint8_t playerIndex) {
  for (uint8_t i = 0; i < _showdownPlayCount; i++) {
    if (_showdownPlays[i].playerIndex == playerIndex) {
      return &_showdownPlays[i];
    }
  }

  if (_showdownPlayCount >= GameState::kMaxPlayers) {
    return nullptr;
  }

  _showdownPlays[_showdownPlayCount].playerIndex = playerIndex;
  _showdownPlays[_showdownPlayCount].cardCount = 0;
  return &_showdownPlays[_showdownPlayCount++];
}
#else
ShowdownPlay* SerialConsole::showdownFindPlay(uint8_t playerIndex) {
  (void)playerIndex;
  return nullptr;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::showdownPrintHighCard(const HighCardResult& result) const {
  Serial.print("Clock position: ");
  Serial.println(_showdownClock.position());

  if (!result.valid) {
    Serial.println("Result: no cards played");
    return;
  }

  if (result.tied) {
    Serial.print("Result: TIE  high card ");
    printCard(result.winningCard);
    Serial.println();
    return;
  }

  Serial.print("Winner: P");
  Serial.print(result.winnerIndex);
  Serial.print("  high card ");
  printCard(result.winningCard);
  Serial.println();
}
#else
void SerialConsole::showdownPrintHighCard(const HighCardResult& result) const {
  (void)result;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::showdownPrintResolve(const ShowdownResolveResult& result,
                                         bool clockwise) const {
  showdownPrintHighCard(result.highCard);

  Serial.print("Direction: ");
  Serial.println(clockwise ? "cw" : "ccw");
  Serial.print("Clock: ");
  Serial.print(result.oldClockPosition);
  Serial.print(" -> ");
  Serial.println(result.newClockPosition);
  Serial.print("Moved: ");
  Serial.println(result.clockMoved ? "yes" : "no");
  Serial.print("Charged: ");
  Serial.println(result.clockCharged ? "yes" : "no");
}
#else
void SerialConsole::showdownPrintResolve(const ShowdownResolveResult& result,
                                         bool clockwise) const {
  (void)result;
  (void)clockwise;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::showdownRunTest(const char* name) {
  struct TestCase {
    const char* name;
    uint8_t clockPos;
    ShowdownPlay plays[2];
    uint8_t playCount;
    int8_t expectWinner;
    bool expectTie;
    bool expectMoved;
    bool expectCharged;
    uint8_t expectNewPos;
  };

  auto makePlay = [](uint8_t player, uint8_t value, Suit suit) {
    ShowdownPlay play;
    play.playerIndex = player;
    play.cards[0] = Card(value, suit);
    play.cardCount = 1;
    return play;
  };

  const TestCase cases[] = {
      {"higher",
       13,
       {makePlay(0, 13, Suit::Clubs), makePlay(1, 7, Suit::Spades)},
       2,
       0,
       false,
       false,
       true,
       13},
      {"trump",
       7,
       {makePlay(0, 7, Suit::Spades), makePlay(1, 13, Suit::Clubs)},
       2,
       0,
       false,
       true,
       true,
       1},
      {"ace",
       7,
       {makePlay(0, 1, Suit::Spades), makePlay(1, 7, Suit::Hearts)},
       2,
       0,
       false,
       true,
       false,
       8},
      {"ace-king",
       13,
       {makePlay(0, 1, Suit::Spades), makePlay(1, 13, Suit::Clubs)},
       2,
       0,
       false,
       true,
       true,
       1},
      {"tie",
       5,
       {makePlay(0, 7, Suit::Spades), makePlay(1, 7, Suit::Hearts)},
       2,
       -1,
       true,
       false,
       true,
       5},
  };

  auto runOne = [&](const TestCase& test) {
    showdownReset();
    _showdownClock.setPosition(test.clockPos);

    const uint8_t chargeBefore = _showdownClock.chargeCount();
    const ShowdownResolveResult result = GameEngine::resolveShowdown(
        _showdownClock, test.plays, test.playCount, true);

    bool pass = true;

    if (test.expectTie != result.highCard.tied) {
      pass = false;
    }
    if (!test.expectTie && result.highCard.winnerIndex != test.expectWinner) {
      pass = false;
    }
    if (result.clockMoved != test.expectMoved) {
      pass = false;
    }
    if (result.clockCharged != test.expectCharged) {
      pass = false;
    }
    if (test.expectMoved && result.newClockPosition != test.expectNewPos) {
      pass = false;
    }
    if (test.expectTie &&
        _showdownClock.chargeCount() != chargeBefore + 1) {
      pass = false;
    }

    Serial.print("test ");
    Serial.print(test.name);
    Serial.print(": ");
    Serial.println(pass ? "PASS" : "FAIL");

    if (!pass) {
      showdownPrintResolve(result, true);
    }
  };

  if (strcmp(name, "all") == 0) {
    for (uint8_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
      runOne(cases[i]);
    }
    return;
  }

  for (uint8_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    if (strcmp(name, cases[i].name) == 0) {
      runOne(cases[i]);
      return;
    }
  }

  Serial.println("Unknown test. Use: higher | trump | ace | tie | all");
}
#else
void SerialConsole::showdownRunTest(const char* name) {
  (void)name;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdShowdown(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: showdown reset | clock <pos> | play | judge | resolve");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(sub, "reset") == 0) {
    showdownReset();
    Serial.println("Showdown sandbox reset (clock at 13)");
    return;
  }

  if (strcmp(sub, "clear") == 0) {
    showdownClearPlays();
    Serial.println("Showdown plays cleared");
    return;
  }

  if (strcmp(sub, "clock") == 0) {
    char* posStr = strtok(nullptr, " ");
    if (!posStr) {
      Serial.println("Usage: showdown clock <pos>");
      return;
    }

    const int pos = atoi(posStr);
    if (pos < 1 || pos > Clock::kPositions) {
      Serial.println("position must be 1-13");
      return;
    }

    _showdownClock.setPosition((uint8_t)pos);
    Serial.print("Showdown clock set to ");
    Serial.println(pos);
    return;
  }

  if (strcmp(sub, "play") == 0) {
    char* playerStr = strtok(nullptr, " ");
    if (!playerStr) {
      Serial.println("Usage: showdown play <player> <card> [card...]");
      return;
    }

    const int playerIndex = atoi(playerStr);
    if (playerIndex < 0 ||
        playerIndex >= (int)GameState::kMaxPlayers) {
      Serial.println("player must be 0-3");
      return;
    }

    ShowdownPlay* play = showdownFindPlay((uint8_t)playerIndex);
    if (!play) {
      Serial.println("Too many showdown plays");
      return;
    }

    char* cardStr = nullptr;
    while ((cardStr = strtok(nullptr, " ")) != nullptr) {
      if (play->cardCount >= 4) {
        Serial.println("Max 4 cards per player in showdown");
        return;
      }

      Card card;
      if (!GameEngine::parseCard(cardStr, card)) {
        Serial.print("Invalid card: ");
        Serial.println(cardStr);
        return;
      }

      play->cards[play->cardCount++] = card;
    }

    if (play->cardCount == 0) {
      Serial.println("No cards specified");
      return;
    }

    Serial.print("P");
    Serial.print(playerIndex);
    Serial.print(" plays: ");
    for (uint8_t i = 0; i < play->cardCount; i++) {
      if (i > 0) {
        Serial.print(' ');
      }
      printCard(play->cards[i]);
    }
    Serial.println();
    return;
  }

  if (strcmp(sub, "judge") == 0) {
    const HighCardResult result =
        GameEngine::determineHighCard(_showdownClock, _showdownPlays,
                                      _showdownPlayCount);
    showdownPrintHighCard(result);
    return;
  }

  if (strcmp(sub, "resolve") == 0) {
    char* dirStr = strtok(nullptr, " ");
    bool clockwise = true;
    if (dirStr) {
      if (strcmp(dirStr, "ccw") == 0 ||
          strcmp(dirStr, "counterclockwise") == 0) {
        clockwise = false;
      } else if (strcmp(dirStr, "cw") != 0 &&
                 strcmp(dirStr, "clockwise") != 0) {
        Serial.println("direction must be cw or ccw");
        return;
      }
    }

    if (_showdownPlayCount == 0) {
      Serial.println("No plays queued — use showdown play first");
      return;
    }

    const ShowdownResolveResult result = GameEngine::resolveShowdown(
        _showdownClock, _showdownPlays, _showdownPlayCount, clockwise);
    showdownPrintResolve(result, clockwise);
    return;
  }

  if (strcmp(sub, "test") == 0) {
    char* testName = strtok(nullptr, " ");
    if (!testName) {
      Serial.println("Usage: showdown test higher|trump|ace|tie|all");
      return;
    }
    showdownRunTest(testName);
    return;
  }

  Serial.println("Usage: showdown reset | clock | play | judge | resolve | test");
}
#else
void SerialConsole::cmdShowdown(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::moneyPrintWallets() const {
  const MoneyManager& money = _game.money();
  const Player* players = _game.players();
  const uint8_t count = _game.playerCount();

  Serial.print("Board pool: ");
  Serial.println(money.boardCoinPool());
  Serial.print("Total money: ");
  Serial.println(money.getTotalMoney(players, count));

  for (uint8_t i = 0; i < count; i++) {
    Serial.print("  P");
    Serial.print(i);
    Serial.print(" ");
    Serial.print(players[i].name());
    Serial.print(": $");
    Serial.print(players[i].wallet());
    if (money.isPlayerBankrupt(players[i])) {
      Serial.println(" (bankrupt)");
    } else {
      Serial.println();
    }
  }

  Serial.print("Zero-sum: ");
  Serial.println(money.validateZeroSum(players, count) ? "ok" : "FAIL");
}
#else
void SerialConsole::moneyPrintWallets() const {
  (void)0;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::moneyRunTest(const char* name) {
  MoneyManager& money = _game.money();
  Player* players = _game.players();
  const uint8_t count = _game.playerCount();

  auto resetMoney = [&]() {
    money.resetWallets(players, count);
  };

  if (strcmp(name, "charge") == 0 || strcmp(name, "all") == 0) {
    resetMoney();
    ShowdownPlay play;
    play.playerIndex = 0;
    play.cards[0] = Card(7, Suit::Spades);
    play.cards[1] = Card(7, Suit::Hearts);
    play.cardCount = 2;

    money.chargeCardPlay(players, count, &play, 1);

    const uint32_t expectedWallet = MoneyManager::kInitialWallet - 2 * money.coinValue();
    const bool pass = players[0].wallet() == expectedWallet &&
                      money.boardCoinPool() == 2 * money.coinValue() &&
                      money.validateZeroSum(players, count);

    Serial.print("test charge: ");
    Serial.println(pass ? "PASS" : "FAIL");
    if (!pass) {
      moneyPrintWallets();
    }
  }

  if (strcmp(name, "payout") == 0 || strcmp(name, "all") == 0) {
    const uint32_t p20 = money.calculateBindPayout(2, 0, 1);
    const uint32_t p11 = money.calculateBindPayout(1, 1, 1);
    const bool pass = (p20 == 30) && (p11 == 34);

    Serial.print("test payout: ");
    Serial.print(pass ? "PASS" : "FAIL");
    Serial.print("  (2,0,1)=");
    Serial.print(p20);
    Serial.print(" expect 30  (1,1,1)=");
    Serial.print(p11);
    Serial.println(" expect 34");
  }

  if (strcmp(name, "bankrupt") == 0 || strcmp(name, "all") == 0) {
    resetMoney();
    players[2].setWallet(0);

    ShowdownPlay play;
    play.playerIndex = 2;
    play.cards[0] = Card(3, Suit::Clubs);
    play.cardCount = 1;

    const uint32_t poolBefore = money.boardCoinPool();
    money.chargeCardPlay(players, count, &play, 1);

    const bool pass = money.isPlayerBankrupt(players[2]) &&
                      !money.canPlayerPlay(players[2]) &&
                      players[2].wallet() == 0 &&
                      money.boardCoinPool() == poolBefore;

    Serial.print("test bankrupt: ");
    Serial.println(pass ? "PASS" : "FAIL");
  }

  if (strcmp(name, "clockout") == 0 || strcmp(name, "all") == 0) {
    resetMoney();
    ShowdownPlay play;
    play.playerIndex = 0;
    play.cards[0] = Card(5, Suit::Spades);
    play.cardCount = 1;
    money.chargeCardPlay(players, count, &play, 1);

    const uint32_t totalBefore = money.getTotalMoney(players, count);
    const uint32_t payout =
        money.executeClockout(players, count, 0, 2, 0, 1);

    const bool pass = payout > 0 && money.boardCoinPool() == 0 &&
                      money.getTotalMoney(players, count) == totalBefore &&
                      money.validateZeroSum(players, count);

    Serial.print("test clockout: ");
    Serial.print(pass ? "PASS" : "FAIL");
    Serial.print("  payout=");
    Serial.println(payout);
  }

  if (strcmp(name, "charge") != 0 && strcmp(name, "payout") != 0 &&
      strcmp(name, "bankrupt") != 0 && strcmp(name, "clockout") != 0 &&
      strcmp(name, "all") != 0) {
    Serial.println("Unknown test. Use: charge | payout | bankrupt | clockout | all");
  }
}
#else
void SerialConsole::moneyRunTest(const char* name) {
  (void)name;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdMoney(char* arg) {
  Player* players = _game.players();
  const uint8_t count = _game.playerCount();
  MoneyManager& money = _game.money();

  if (!arg || *arg == '\0') {
    Serial.println("Usage: money wallets | charge | payout | clockout | ...");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(sub, "wallets") == 0) {
    Serial.print("Board pool: ");
    Serial.println(money.boardCoinPool());
    Serial.print("Coin value: ");
    Serial.println(money.coinValue());
    Serial.print("Total money: ");
    Serial.println(money.getTotalMoney(players, count));

    for (uint8_t i = 0; i < count; i++) {
      Serial.print("  P");
      Serial.print(i);
      Serial.print(" ");
      Serial.print(players[i].name());
      Serial.print(": $");
      Serial.print(players[i].wallet());
      if (money.isPlayerBankrupt(players[i])) {
        Serial.print(" (bankrupt)");
      }
      Serial.println();
    }
    return;
  }

  if (strcmp(sub, "reset") == 0) {
    money.resetWallets(players, count);
    Serial.println("Wallets reset to $1000 each, board pool cleared");
    return;
  }

  if (strcmp(sub, "board") == 0) {
    Serial.print("Board pool: ");
    Serial.println(money.boardCoinPool());
    return;
  }

  if (strcmp(sub, "zerosum") == 0) {
    Serial.print("Total: ");
    Serial.print(money.getTotalMoney(players, count));
    Serial.print("  Expected: ");
    Serial.print(money.expectedTotal());
    Serial.print("  ");
    Serial.println(money.validateZeroSum(players, count) ? "PASS" : "FAIL");
    return;
  }

  if (strcmp(sub, "bankrupt") == 0) {
    Serial.print("Bankrupt players: ");
    Serial.println(money.bankruptCount(players, count));

    const BankruptcyResult end = money.getBankruptcyGameEnd(players, count);
    if (end.shouldEnd) {
      Serial.print("Game would end. Winner: P");
      Serial.println(end.winnerIndex);
    } else {
      Serial.println("Game continues");
    }
    return;
  }

  if (strcmp(sub, "set") == 0) {
    char* playerStr = strtok(nullptr, " ");
    char* amountStr = strtok(nullptr, " ");
    if (!playerStr || !amountStr) {
      Serial.println("Usage: money set <player> <amount>");
      return;
    }

    const int playerIndex = atoi(playerStr);
    if (playerIndex < 0 || playerIndex >= (int)count) {
      Serial.println("player must be 0-3");
      return;
    }

    players[playerIndex].setWallet((uint32_t)strtoul(amountStr, nullptr, 10));
    Serial.print("P");
    Serial.print(playerIndex);
    Serial.print(" wallet set to $");
    Serial.println(players[playerIndex].wallet());
    return;
  }

  if (strcmp(sub, "charge") == 0) {
    char* playerStr = strtok(nullptr, " ");
    char* cardsStr = strtok(nullptr, " ");
    if (!playerStr || !cardsStr) {
      Serial.println("Usage: money charge <player> <cards>");
      return;
    }

    const int playerIndex = atoi(playerStr);
    const int cardCount = atoi(cardsStr);
    if (playerIndex < 0 || playerIndex >= (int)count) {
      Serial.println("player must be 0-3");
      return;
    }
    if (cardCount <= 0 || cardCount > 4) {
      Serial.println("cards must be 1-4");
      return;
    }

    if (!money.canPlayerPlay(players[playerIndex])) {
      Serial.println("Player is bankrupt — charge skipped");
      return;
    }

    ShowdownPlay play;
    play.playerIndex = (uint8_t)playerIndex;
    play.cardCount = (uint8_t)cardCount;
    for (uint8_t i = 0; i < play.cardCount; i++) {
      play.cards[i] = Card(7, Suit::Spades);
    }

    const uint32_t before = players[playerIndex].wallet();
    money.chargeCardPlay(players, count, &play, 1);

    Serial.print("P");
    Serial.print(playerIndex);
    Serial.print(" $");
    Serial.print(before);
    Serial.print(" -> $");
    Serial.println(players[playerIndex].wallet());
    Serial.print("Board pool: ");
    Serial.println(money.boardCoinPool());
    return;
  }

  if (strcmp(sub, "payout") == 0) {
    char* bindStr = strtok(nullptr, " ");
    char* chargeStr = strtok(nullptr, " ");
    char* roundStr = strtok(nullptr, " ");
    if (!bindStr || !chargeStr || !roundStr) {
      Serial.println("Usage: money payout <bind> <charge> <round>");
      return;
    }

    const uint32_t payout = money.calculateBindPayout(
        (uint8_t)atoi(bindStr), (uint8_t)atoi(chargeStr),
        (uint16_t)atoi(roundStr));
    Serial.print("Bind payout: $");
    Serial.println(payout);
    return;
  }

  if (strcmp(sub, "clockout") == 0) {
    char* winnerStr = strtok(nullptr, " ");
    char* bindStr = strtok(nullptr, " ");
    char* chargeStr = strtok(nullptr, " ");
    char* roundStr = strtok(nullptr, " ");
    if (!winnerStr || !bindStr || !chargeStr || !roundStr) {
      Serial.println("Usage: money clockout <winner> <bind> <charge> <round>");
      return;
    }

    const int winnerIndex = atoi(winnerStr);
    if (winnerIndex < 0 || winnerIndex >= (int)count) {
      Serial.println("winner must be 0-3");
      return;
    }

    const uint32_t payout = money.executeClockout(
        players, count, (uint8_t)winnerIndex, (uint8_t)atoi(bindStr),
        (uint8_t)atoi(chargeStr), (uint16_t)atoi(roundStr));

    Serial.print("Clockout payout: $");
    Serial.println(payout);
    moneyPrintWallets();
    return;
  }

  if (strcmp(sub, "test") == 0) {
    char* testName = strtok(nullptr, " ");
    if (!testName) {
      Serial.println("Usage: money test charge|payout|bankrupt|clockout|all");
      return;
    }
    moneyRunTest(testName);
    return;
  }

  Serial.println("Usage: money wallets | reset | charge | payout | clockout | test");
}
#else
void SerialConsole::cmdMoney(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdGame(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: game start [seed]");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(sub, "start") == 0) {
    char* seedStr = strtok(nullptr, " ");
    uint32_t seed = 0;
    if (seedStr && *seedStr) {
      seed = (uint32_t)strtoul(seedStr, nullptr, 10);
    }
    _controller.startGame(seed);
    uiRequestClockRedraw();
    return;
  }

  Serial.println("Usage: game start [seed]");
}
#else
void SerialConsole::cmdGame(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdPlay(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: play <rank> <qty>");
    return;
  }

  char* denomStr = strtok(arg, " ");
  char* qtyStr = strtok(nullptr, " ");
  if (!denomStr || !qtyStr) {
    Serial.println("Usage: play <rank> <qty>");
    return;
  }

  const uint8_t denom = GameController::parseDenomination(denomStr);
  const int qty = atoi(qtyStr);
  if (denom < 1 || qty <= 0 || qty > 4) {
    Serial.println("rank 1-13 (or A/K/Q/J), qty 1-4");
    return;
  }

  _controller.submitPlay(denom, (uint8_t)qty);
  uiRequestClockRedraw();
}
#else
void SerialConsole::cmdPlay(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdDir(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: dir cw | dir ccw");
    return;
  }

  for (char* p = arg; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(arg, "cw") == 0 || strcmp(arg, "clockwise") == 0) {
    _controller.submitDirection(true);
    uiRequestClockRedraw();
  } else if (strcmp(arg, "ccw") == 0 ||
             strcmp(arg, "counterclockwise") == 0) {
    _controller.submitDirection(false);
    uiRequestClockRedraw();
  } else {
    Serial.println("Usage: dir cw | dir ccw");
  }
}
#else
void SerialConsole::cmdDir(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdEvents(char* arg) {
  GameEvents& events = _controller.events();

  if (!arg || *arg == '\0') {
    events.printSummary();
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) {
    return;
  }

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(sub, "summary") == 0) {
    events.printSummary();
    return;
  }

  if (strcmp(sub, "last") == 0) {
    char* countStr = strtok(nullptr, " ");
    uint8_t count = 10;
    if (countStr && *countStr) {
      const int n = atoi(countStr);
      if (n > 0 && n <= GameEvents::kHistorySize) {
        count = (uint8_t)n;
      }
    }
    events.printLast(count);
    return;
  }

  if (strcmp(sub, "on") == 0) {
    events.setSerialLog(true);
    Serial.println("Event serial logging ON");
    return;
  }

  if (strcmp(sub, "off") == 0) {
    events.setSerialLog(false);
    Serial.println("Event serial logging OFF");
    return;
  }

  if (strcmp(sub, "clear") == 0) {
    events.reset();
    Serial.println("Event history cleared");
    return;
  }

  Serial.println("Usage: events summary | last [n] | on | off | clear");
}
#else
void SerialConsole::cmdEvents(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdClockout(char* arg) {
  if (!arg || *arg == '\0') {
    Serial.println("Usage: clockout yes | clockout no");
    return;
  }

  for (char* p = arg; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(arg, "yes") == 0 || strcmp(arg, "y") == 0) {
    _controller.submitClockout(true);
    uiRequestClockRedraw();
  } else if (strcmp(arg, "no") == 0 || strcmp(arg, "n") == 0) {
    _controller.submitClockout(false);
    uiRequestClockRedraw();
  } else {
    Serial.println("Usage: clockout yes | clockout no");
  }
}
#else
void SerialConsole::cmdClockout(char* arg) {
  (void)arg;
}
#endif

#if CLOCKN_CARDS_SERIAL_CLI
void SerialConsole::cmdNet(char* arg) {
  if (!_net) {
    Serial.println("Network manager not available");
    return;
  }

  if (!arg || *arg == '\0') {
    Serial.println("Usage: net host|join|stop|status|send|log");
    return;
  }

  char* sub = strtok(arg, " ");
  if (!sub) return;

  for (char* p = sub; *p; p++) {
    *p = (char)tolower((unsigned char)*p);
  }

  if (strcmp(sub, "host") == 0) {
    _net->startHost();
    return;
  }

  if (strcmp(sub, "join") == 0) {
    char* ssid = strtok(nullptr, " ");
    if (!ssid) {
      Serial.println("Usage: net join <ssid>");
      return;
    }
    _net->startClient(ssid);
    return;
  }

  if (strcmp(sub, "scan") == 0) {
    WiFiNetworkManager::HostInfo hosts[WiFiNetworkManager::kMaxScanResults];
    uint8_t count = _net->scanForHosts(hosts, WiFiNetworkManager::kMaxScanResults);
    if (count == 0) {
      Serial.println("No Clockn' Cards hosts found");
    }
    return;
  }

  if (strcmp(sub, "stop") == 0) {
    _net->stop();
    return;
  }

  if (strcmp(sub, "status") == 0) {
    Serial.print("[NET] Role: ");
    switch (_net->role()) {
      case NetRole::None:
        Serial.println("none");
        break;
      case NetRole::Host:
        Serial.print("host  SSID: ");
        Serial.print(_net->ssid());
        Serial.print("  IP: ");
        Serial.print(_net->hostIP());
        Serial.print("  Clients: ");
        Serial.println(_net->clientCount());
        for (uint8_t i = 0; i < WiFiNetworkManager::kMaxClients; i++) {
          if (_net->isClientConnected(i)) {
            Serial.print("  slot ");
            Serial.print(i);
            Serial.println(": connected");
          }
        }
        break;
      case NetRole::Client:
        Serial.print("client  SSID: ");
        Serial.print(_net->ssid());
        Serial.print("  State: ");
        switch (_net->state()) {
          case NetState::ClientConnecting:
            Serial.println("connecting...");
            break;
          case NetState::Connected:
            Serial.println("connected");
            break;
          case NetState::Disconnected:
            Serial.println("disconnected");
            break;
          default:
            Serial.println("idle");
            break;
        }
        break;
    }
    return;
  }

  if (strcmp(sub, "send") == 0) {
    char* json = strtok(nullptr, "");
    if (!json || *json == '\0') {
      Serial.println("Usage: net send <json>");
      return;
    }
    json = trim(json);
    uint16_t len = (uint16_t)strlen(json);

    if (_net->role() == NetRole::Host) {
      _net->broadcast(json, len);
      Serial.print("[NET] broadcast: ");
      Serial.println(json);
    } else if (_net->role() == NetRole::Client) {
      _net->sendToHost(json, len);
      Serial.print("[NET] sent to host: ");
      Serial.println(json);
    } else {
      Serial.println("Not connected");
    }
    return;
  }

  if (strcmp(sub, "log") == 0) {
    char* onOff = strtok(nullptr, " ");
    if (!onOff) {
      Serial.println("Usage: net log on|off");
      return;
    }
    for (char* p = onOff; *p; p++) {
      *p = (char)tolower((unsigned char)*p);
    }
    if (strcmp(onOff, "on") == 0) {
      _net->setSerialLog(true);
      Serial.println("[NET] Serial logging ON");
    } else if (strcmp(onOff, "off") == 0) {
      _net->setSerialLog(false);
      Serial.println("[NET] Serial logging OFF");
    } else {
      Serial.println("Usage: net log on|off");
    }
    return;
  }

  Serial.println("Usage: net host|join|stop|status|send|log");
}
#else
void SerialConsole::cmdNet(char* arg) {
  (void)arg;
}
#endif
