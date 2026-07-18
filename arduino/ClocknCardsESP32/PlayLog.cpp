#include "PlayLog.h"

#include <stdio.h>
#include <string.h>

#include "GameEngine.h"

namespace PlayLog {

static void formatLine(char* buf, size_t len, uint8_t playerIndex,
                       uint8_t localIndex, const char* name,
                       const Entry& entry) {
  const char* who = (playerIndex == localIndex) ? "You" : name;

  if (entry.bankrupt || entry.cardCount == 0) {
    snprintf(buf, len, "%s: bankrupt", who);
    return;
  }

  char cardStr[6];
  entry.card.toAsciiString(cardStr, sizeof(cardStr));
  snprintf(buf, len, "%s: %ux %s", who, entry.cardCount, cardStr);
}

void buildField(const Entry entries[GameState::kMaxPlayers], char* out,
                size_t outLen) {
  if (!out || outLen == 0) {
    return;
  }

  out[0] = '\0';
  size_t pos = 0;

  for (uint8_t i = 0; i < GameState::kMaxPlayers; i++) {
    if (i > 0) {
      if (pos + 1 >= outLen) break;
      out[pos++] = '|';
      out[pos] = '\0';
    }

    char slot[10];
    if (entries[i].bankrupt || entries[i].cardCount == 0) {
      strncpy(slot, "BK", sizeof(slot));
    } else {
      char cardStr[6];
      entries[i].card.toAsciiString(cardStr, sizeof(cardStr));
      snprintf(slot, sizeof(slot), "%u;%s", entries[i].cardCount, cardStr);
    }

    const size_t slen = strlen(slot);
    if (pos + slen >= outLen) break;
    memcpy(out + pos, slot, slen + 1);
    pos += slen;
  }
}

void addRound(ClockScreen& screen, const GameState& state, uint8_t localIndex,
              const Entry entries[GameState::kMaxPlayers]) {
  char line[ClockScreen::kLogLineLen];

  for (uint8_t i = 0; i < GameState::kMaxPlayers; i++) {
    formatLine(line, sizeof(line), i, localIndex,
               state.player(i).name(), entries[i]);
    screen.addLogLine(line);
  }
}

void addFromField(ClockScreen& screen, const GameState& state,
                  uint8_t localIndex, const char* field) {
  if (!field || !field[0]) {
    return;
  }

  Entry entries[GameState::kMaxPlayers] = {};
  char buf[48];
  strncpy(buf, field, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';

  char* tok = buf;
  for (uint8_t i = 0; i < GameState::kMaxPlayers; i++) {
    char* next = strchr(tok, '|');
    if (next) {
      *next = '\0';
    }

    if (strcmp(tok, "BK") == 0) {
      entries[i].bankrupt = true;
    } else {
      char* semi = strchr(tok, ';');
      if (semi) {
        *semi = '\0';
        uint8_t qty = (uint8_t)atoi(tok);
        const char* cardPart = semi + 1;
        Card card;
        if (qty > 0 && GameEngine::parseCard(cardPart, card)) {
          entries[i].cardCount = qty;
          entries[i].card = card;
        }
      }
    }

    if (!next) {
      break;
    }
    tok = next + 1;
  }

  addRound(screen, state, localIndex, entries);
}

}  // namespace PlayLog
