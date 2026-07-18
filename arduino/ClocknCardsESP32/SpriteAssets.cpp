#include "SpriteAssets.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Card.h"
#include "GameState.h"
#include "SdAssetLoader.h"
#include "config.h"
#include "SerialLog.h"

namespace {

SpriteAssets g_sprites;

const char* sceneBasename(SceneSprite id) {
  switch (id) {
    case SceneSprite::Background:
      return "background";
    case SceneSprite::ClockFace:
      return "clockface";
    case SceneSprite::ClockHand:
      return "clockhand";
    default:
      return nullptr;
  }
}

bool sceneUsesChroma(SceneSprite id) {
  switch (id) {
    case SceneSprite::Background:
      return false;
    case SceneSprite::ClockFace:
    case SceneSprite::ClockHand:
      return true;
    default:
      return false;
  }
}

}  // namespace

SpriteAssets& sprites() { return g_sprites; }

uint8_t SpriteAssets::cardIndex(const Card& card) {
  if (!card.isValid()) {
    return 255;
  }
  return (uint8_t)((card.value() - 1) * 4 + (uint8_t)card.suit());
}

Card SpriteAssets::cardFromIndex(uint8_t index) {
  if (index >= kCardCount) {
    return Card();
  }
  return Card((uint8_t)(index / 4 + 1), (Suit)(index % 4));
}

void SpriteAssets::cardFilename(const Card& card, char* buf, size_t len) {
  if (!buf || len == 0) {
    return;
  }

  char ascii[8];
  card.toAsciiString(ascii, sizeof(ascii));
  snprintf(buf, len, "%s/cards/%s.bmp", SdAssetLoader::kAssetRoot, ascii);
}

void SpriteAssets::sceneFilename(SceneSprite id, char* buf, size_t len) {
  if (!buf || len == 0) {
    return;
  }

  const char* base = sceneBasename(id);
  if (!base) {
    buf[0] = '\0';
    return;
  }

  snprintf(buf, len, "%s/scene/%s.bmp", SdAssetLoader::kAssetRoot, base);
}

void SpriteAssets::freeEntry(Entry& entry) {
  if (entry.pixels) {
    SdAssetLoader::freeRgb565(entry.pixels);
    entry.pixels = nullptr;
  }
  entry.w = 0;
  entry.h = 0;
}

void SpriteAssets::freeSceneEntry(SceneEntry& entry) {
  if (entry.pixels) {
    SdAssetLoader::freeRgb565(entry.pixels);
    entry.pixels = nullptr;
  }
  entry.w = 0;
  entry.h = 0;
  entry.chromaKey = false;
  entry.attempted = false;
}

size_t SpriteAssets::entryBytes(const Entry& entry) const {
  if (!entry.pixels || entry.w <= 0 || entry.h <= 0) {
    return 0;
  }
  return (size_t)entry.w * (size_t)entry.h * sizeof(uint16_t);
}

void SpriteAssets::evictCard(uint8_t index) {
  if (index >= kCardCount || !_cards[index].pixels) {
    return;
  }

  char name[8];
  cardFromIndex(index).toAsciiString(name, sizeof(name));

  _cachedBytes -= entryBytes(_cards[index]);
  freeEntry(_cards[index]);
  if (_loadedCount > 0) {
    _loadedCount--;
  }

  CB_SERIAL_PRINT("Sprites: evict ");
  CB_SERIAL_PRINT(name);
  CB_SERIAL_PRINT(" (");
  CB_SERIAL_PRINT(_loadedCount);
  CB_SERIAL_PRINTLN(" cached)");
}

void SpriteAssets::buildCardPresence(const GameState* state,
                                     uint8_t localPlayerIndex,
                                     CardPresence out[kCardCount]) const {
  for (uint8_t i = 0; i < kCardCount; i++) {
    out[i] = {};
    if (_revealActive && _revealPinned[i]) {
      out[i].inReveal = true;
      out[i].live = true;
    }
  }

  if (!state) {
    return;
  }

  for (uint8_t p = 0; p < state->playerCount(); p++) {
    const Player& player = state->player(p);
    for (uint8_t c = 0; c < player.handSize(); c++) {
      const uint8_t idx = cardIndex(player.handCard(c));
      if (idx >= kCardCount) {
        continue;
      }
      out[idx].live = true;
      if (p == localPlayerIndex) {
        out[idx].inHumanHand = true;
      }
    }
  }

  if (state->hasOpeningCard()) {
    const uint8_t idx = cardIndex(state->openingCard());
    if (idx < kCardCount) {
      out[idx].live = true;
    }
  }

  const Deck& deck = state->deck();
  if (deck.hasKnownContents()) {
    for (uint8_t i = 0; i < deck.remaining(); i++) {
      const uint8_t idx = cardIndex(deck.cardAt(i));
      if (idx < kCardCount) {
        out[idx].live = true;
        out[idx].inDeck = true;
      }
    }
  }
}

bool SpriteAssets::isConservativeDeck(const GameState* state) const {
  if (!state) {
    return false;
  }
  return state->deck().remaining() < state->playerCount();
}

int8_t SpriteAssets::evictionPriority(const CardPresence& presence) const {
  // Local hand + active reveal faces are sacred during showdown.
  if (presence.inHumanHand || presence.inReveal) {
    return -1;
  }
  if (!presence.live) {
    return 3;
  }
  if (presence.live && !presence.inDeck) {
    return 2;
  }
  if (presence.inDeck && _cacheState && isConservativeDeck(_cacheState)) {
    return -1;
  }
  if (presence.inDeck) {
    return 1;
  }
  return -1;
}

int16_t SpriteAssets::findEvictionCandidate(const CardPresence* presence,
                                            int8_t minPriority) const {
  if (!presence) {
    for (uint8_t i = 0; i < kCardCount; i++) {
      if (_cards[i].pixels) {
        return (int16_t)i;
      }
    }
    return -1;
  }

  int16_t best = -1;
  int8_t bestPriority = (int8_t)(minPriority - 1);
  for (uint8_t i = 0; i < kCardCount; i++) {
    if (!_cards[i].pixels) {
      continue;
    }
    const int8_t priority = evictionPriority(presence[i]);
    if (priority > bestPriority) {
      bestPriority = priority;
      best = (int16_t)i;
    }
  }
  return best;
}

int16_t SpriteAssets::pickEvictionVictim(const CardPresence* presence,
                                         uint8_t forIndex) const {
  // Prefer discards (3), then opponent/opening (2), then deck (1).
  int16_t victim = findEvictionCandidate(presence, 1);
  if (victim < 0 && presence && forIndex < kCardCount &&
      (presence[forIndex].inHumanHand || presence[forIndex].inReveal)) {
    // Hand / reveal loads may escalate: still won't touch sacred faces (-1).
    victim = findEvictionCandidate(presence, 2);
  }
  if (victim < 0) {
    victim = findEvictionCandidate(presence, 3);
  }
  return victim;
}

bool SpriteAssets::ensureCardCacheRoom(const CardPresence* presence,
                                       uint8_t forIndex) {
  const size_t estBytes =
      (size_t)kCardW * (size_t)kCardH * sizeof(uint16_t);

  while (_loadedCount >= SPRITE_MAX_CACHED_CARDS ||
         _cachedBytes + estBytes > SPRITE_MAX_CACHE_BYTES) {
    const int16_t victim = pickEvictionVictim(presence, forIndex);
    if (victim < 0) {
      return false;
    }
    evictCard((uint8_t)victim);
  }

  return true;
}

bool SpriteAssets::ensureHeapRoom(const CardPresence* presence,
                                  uint8_t forIndex, size_t needBytes) {
  while (ESP.getFreeHeap() < needBytes) {
    const int16_t victim = pickEvictionVictim(presence, forIndex);
    if (victim < 0) {
      return false;
    }
    evictCard((uint8_t)victim);
  }
  return true;
}

void SpriteAssets::clearRevealPins() {
  _revealActive = false;
  for (uint8_t i = 0; i < kCardCount; i++) {
    _revealPinned[i] = false;
  }
}

void SpriteAssets::clearCardCache() {
  clearRevealPins();
  if (_loadedCount == 0) {
    _cacheState = nullptr;
    _localPlayerIndex = 0;
    return;
  }

  const uint8_t cleared = _loadedCount;
  for (uint8_t i = 0; i < kCardCount; i++) {
    freeEntry(_cards[i]);
  }
  _loadedCount = 0;
  _cachedBytes = 0;
  _cacheState = nullptr;
  _localPlayerIndex = 0;

  CB_SERIAL_PRINT("Sprites: card cache cleared (");
  CB_SERIAL_PRINT(cleared);
  CB_SERIAL_PRINTLN(" evicted)");
}

void SpriteAssets::refreshCardCache(const GameState* state,
                                    uint8_t localPlayerIndex) {
  _cacheState = state;
  _localPlayerIndex = localPlayerIndex;

  CardPresence presence[kCardCount];
  buildCardPresence(state, localPlayerIndex, presence);

  // Discard-pile faces first (same policy as original — don't force a
  // huge heap cushion here; that starved showdown / scene loads).
  for (uint8_t i = 0; i < kCardCount; i++) {
    if (!_cards[i].pixels) {
      continue;
    }
    if (evictionPriority(presence[i]) >= 3) {
      evictCard(i);
    }
  }

  while (_loadedCount > SPRITE_MAX_CACHED_CARDS) {
    const int16_t victim = findEvictionCandidate(presence, 2);
    if (victim < 0) {
      break;
    }
    evictCard((uint8_t)victim);
  }

  preloadHandCards(state, localPlayerIndex);
}

void SpriteAssets::beginRevealCache(const Card* cards, uint8_t count) {
  clearRevealPins();
  if (!cards || count == 0) {
    (void)ensureSceneLoaded(SceneSprite::ClockHand);
    return;
  }

  _revealActive = true;
  for (uint8_t i = 0; i < count; i++) {
    const uint8_t idx = cardIndex(cards[i]);
    if (idx < kCardCount) {
      _revealPinned[idx] = true;
    }
  }

  CardPresence presence[kCardCount];
  buildCardPresence(_cacheState, _localPlayerIndex, presence);

  // Make room: flush discards / opponent faces under the dim curtain.
  for (uint8_t i = 0; i < kCardCount; i++) {
    if (!_cards[i].pixels) {
      continue;
    }
    if (evictionPriority(presence[i]) >= 2) {
      evictCard(i);
    }
  }

  for (uint8_t i = 0; i < count; i++) {
    const uint8_t idx = cardIndex(cards[i]);
    if (idx < kCardCount) {
      // Treat reveal faces like hand loads (softer heap floor + can evict).
      tryLoadCard(idx, cards[i], true);
    }
  }

  (void)ensureSceneLoaded(SceneSprite::ClockHand);
}

void SpriteAssets::endRevealCache() {
  clearRevealPins();

  CardPresence presence[kCardCount];
  buildCardPresence(_cacheState, _localPlayerIndex, presence);

  for (uint8_t i = 0; i < kCardCount; i++) {
    if (!_cards[i].pixels) {
      continue;
    }
    if (evictionPriority(presence[i]) >= 3) {
      evictCard(i);
    }
  }

  preloadHandCards(_cacheState, _localPlayerIndex);
  (void)ensureSceneLoaded(SceneSprite::ClockHand);
}

bool SpriteAssets::tryLoadCard(uint8_t index, const Card& card,
                               bool handPriority) {
  if (index >= kCardCount || _cards[index].pixels || !_sdReady ||
      !card.isValid()) {
    return _cards[index].pixels != nullptr;
  }

  CardPresence presence[kCardCount];
  buildCardPresence(_cacheState, _localPlayerIndex, presence);

  if (!ensureCardCacheRoom(presence, index)) {
    return false;
  }

  const size_t estBytes =
      (size_t)kCardW * (size_t)kCardH * sizeof(uint16_t);
  // Soft floor for all face loads — eviction already ran. The old 64 KB
  // non-hand guard rejected showdown faces once the hand filled the cache.
  const size_t minReserve = SPRITE_MIN_FREE_HEAP_HAND;
  (void)handPriority;
  if (!ensureHeapRoom(presence, index, minReserve + estBytes)) {
    return false;
  }

  if (!loadCardFace(index, card)) {
    return false;
  }

  _loadedCount++;
  logCardLoad(card);
  return true;
}

void SpriteAssets::preloadHandCards(const GameState* state,
                                    uint8_t localPlayerIndex) {
  if (!state || !_sdReady) {
    return;
  }

  const Player& human = state->player(localPlayerIndex);
  for (uint8_t c = 0; c < human.handSize(); c++) {
    const Card& card = human.handCard(c);
    const uint8_t idx = cardIndex(card);
    if (idx < kCardCount) {
      tryLoadCard(idx, card, true);
    }
  }

  if (state->hasOpeningCard()) {
    const Card& opening = state->openingCard();
    const uint8_t idx = cardIndex(opening);
    if (idx < kCardCount) {
      tryLoadCard(idx, opening, false);
    }
  }
}

void SpriteAssets::logCardLoad(const Card& card) {
  char name[8];
  card.toAsciiString(name, sizeof(name));
  CB_SERIAL_PRINT("Sprites: loaded ");
  CB_SERIAL_PRINT(name);
  CB_SERIAL_PRINT(" (");
  CB_SERIAL_PRINT(_loadedCount);
  CB_SERIAL_PRINT(" cached, ");
  CB_SERIAL_PRINT(_cachedBytes);
  CB_SERIAL_PRINTLN(" bytes)");
}

bool SpriteAssets::begin() {
  end();

  _sdReady = sdAssets().begin();
  if (!_sdReady) {
    return false;
  }

  CB_SERIAL_PRINTLN("Sprites: SD ready (assets load on demand)");
  return true;
}

void SpriteAssets::freeBackground() {
  if (_backgroundPixels) {
    SdAssetLoader::freeRgb565(_backgroundPixels);
    _backgroundPixels = nullptr;
  }
  _backgroundCached = false;
  _backgroundDstX = 0;
  _backgroundDstY = 0;
  _backgroundImgW = 0;
  _backgroundImgH = 0;
  _backgroundDisplayW = 0;
  _backgroundDisplayH = 0;
  _backgroundScale = 1;
}

void SpriteAssets::end() {
  clearRevealPins();
  for (uint8_t i = 0; i < kCardCount; i++) {
    freeEntry(_cards[i]);
  }
  for (uint8_t i = 0; i < (uint8_t)SceneSprite::Count; i++) {
    freeSceneEntry(_scenes[i]);
  }
  freeBackground();
  _loadedCount = 0;
  _cachedBytes = 0;
  _sceneCachedBytes = 0;
  _cacheState = nullptr;
  _localPlayerIndex = 0;
  _backgroundReady = false;
  _backgroundLogged = false;
  _sdReady = false;
  sdAssets().end();
}

bool SpriteAssets::loadCardFace(uint8_t index, const Card& card) {
  if (index >= kCardCount || _cards[index].pixels) {
    return false;
  }

  char path[48];
  cardFilename(card, path, sizeof(path));

  uint16_t* pixels = nullptr;
  int16_t w = 0;
  int16_t h = 0;
  if (!sdAssets().loadBmpRgb565(path, pixels, w, h,
                                (int16_t)SPRITE_CHROMA_PALETTE_INDEX)) {
    return false;
  }

  _cards[index].pixels = pixels;
  _cards[index].w = w;
  _cards[index].h = h;
  _cachedBytes += (size_t)w * (size_t)h * sizeof(uint16_t);
  return true;
}

bool SpriteAssets::tryCacheBackground(const char* path, int16_t displayW,
                                      int16_t displayH) {
  if (_backgroundCached) {
    return true;
  }

  const uint8_t scale =
      (BACKGROUND_CACHE_SCALE > 1) ? (uint8_t)BACKGROUND_CACHE_SCALE : 1;
  const int16_t cacheW = (int16_t)((displayW + scale - 1) / scale);
  const int16_t cacheH = (int16_t)((displayH + scale - 1) / scale);
  const size_t bytes = (size_t)cacheW * (size_t)cacheH * sizeof(uint16_t);

  if (bytes > SPRITE_BACKGROUND_MAX_BYTES) {
    CB_SERIAL_PRINT("Sprites: background stream-only (");
    CB_SERIAL_PRINT(bytes);
    CB_SERIAL_PRINTLN(" bytes)");
    return false;
  }

  if (ESP.getFreeHeap() < bytes + SPRITE_MIN_FREE_HEAP) {
    CB_SERIAL_PRINTLN("Sprites: background stream-only (heap)");
    return false;
  }

  uint16_t* pixels = nullptr;
  int16_t lw = cacheW;
  int16_t lh = cacheH;
  const bool loaded =
      (scale > 1)
          ? sdAssets().loadBmpRgb565Decimated(path, pixels, lw, lh, scale,
                                              (int16_t)-1)
          : sdAssets().loadBmpRgb565(path, pixels, lw, lh, (int16_t)-1);
  if (!loaded) {
    return false;
  }

  _backgroundPixels = pixels;
  _backgroundImgW = lw;
  _backgroundImgH = lh;
  _backgroundDisplayW = displayW;
  _backgroundDisplayH = displayH;
  _backgroundScale = scale;
  _backgroundCached = true;

  CB_SERIAL_PRINT("Sprites: background cached ");
  CB_SERIAL_PRINT(lw);
  CB_SERIAL_PRINT("x");
  CB_SERIAL_PRINT(lh);
  if (scale > 1) {
    CB_SERIAL_PRINT(" (");
    CB_SERIAL_PRINT(scale);
    CB_SERIAL_PRINT("x upscale -> ");
    CB_SERIAL_PRINT(displayW);
    CB_SERIAL_PRINT("x");
    CB_SERIAL_PRINT(displayH);
  }
  CB_SERIAL_PRINT(", ");
  CB_SERIAL_PRINT(bytes);
  CB_SERIAL_PRINTLN(" bytes)");
  return true;
}

static void pushImage565(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                         int16_t h, const uint16_t* pixels) {
  const bool swap = tft.getSwapBytes();
  tft.setSwapBytes(true);
  tft.pushImage(x, y, w, h, pixels);
  tft.setSwapBytes(swap);
}

static void pushImage565Row(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                            const uint16_t* pixels) {
  const bool swap = tft.getSwapBytes();
  tft.setSwapBytes(true);
  tft.pushImage(x, y, w, 1, pixels);
  tft.setSwapBytes(swap);
}

static void pushUpscaledRow(TFT_eSPI& tft, int16_t dstX, int16_t dstY,
                            int16_t displayW, const uint16_t* cacheRow,
                            int16_t cacheW, uint8_t scale) {
  if (scale <= 1) {
    pushImage565Row(tft, dstX, dstY, cacheW, cacheRow);
    return;
  }

  uint16_t* line = (uint16_t*)malloc((size_t)displayW * sizeof(uint16_t));
  if (!line) {
    return;
  }

  for (int16_t dx = 0; dx < displayW; dx++) {
    line[dx] = cacheRow[dx / scale];
  }

  for (uint8_t rep = 0; rep < scale; rep++) {
    pushImage565Row(tft, dstX, (int16_t)(dstY + rep), displayW, line);
  }
  free(line);
}

bool SpriteAssets::restoreBackground(TFT_eSPI& tft, int16_t x, int16_t y,
                                      int16_t w, int16_t h) {
  if (!_backgroundReady || w <= 0 || h <= 0) {
    return false;
  }

  const int16_t bgL = _backgroundDstX;
  const int16_t bgT = _backgroundDstY;
  const int16_t bgR = (int16_t)(bgL + _backgroundDisplayW);
  const int16_t bgB = (int16_t)(bgT + _backgroundDisplayH);

  const int16_t clipL = (int16_t)max((int)x, (int)bgL);
  const int16_t clipT = (int16_t)max((int)y, (int)bgT);
  const int16_t clipR = (int16_t)min((int)(x + w), (int)bgR);
  const int16_t clipB = (int16_t)min((int)(y + h), (int)bgB);

  if (clipL >= clipR || clipT >= clipB) {
    return false;
  }

  const int16_t clipW = (int16_t)(clipR - clipL);
  const int16_t clipH = (int16_t)(clipB - clipT);

  if (_backgroundCached && _backgroundPixels) {
    if (_backgroundScale <= 1) {
      const int16_t srcX = (int16_t)(clipL - bgL);
      const int16_t srcY = (int16_t)(clipT - bgT);
      for (int16_t row = 0; row < clipH; row++) {
        const uint16_t* line =
            _backgroundPixels +
            (size_t)(srcY + row) * (size_t)_backgroundImgW + (size_t)srcX;
        pushImage565Row(tft, clipL, (int16_t)(clipT + row), clipW, line);
      }
      return true;
    }

    uint16_t* line565 = (uint16_t*)malloc((size_t)clipW * sizeof(uint16_t));
    if (!line565) {
      return false;
    }

    const uint8_t scale = _backgroundScale;
    for (int16_t row = 0; row < clipH; row++) {
      const int16_t displayY = (int16_t)(clipT + row);
      const int16_t cacheY = (int16_t)((displayY - bgT) / scale);
      const uint16_t* cacheRow =
          _backgroundPixels + (size_t)cacheY * (size_t)_backgroundImgW;
      for (int16_t col = 0; col < clipW; col++) {
        const int16_t displayX = (int16_t)(clipL + col);
        const int16_t cacheX = (int16_t)((displayX - bgL) / scale);
        line565[col] = cacheRow[cacheX];
      }
      pushImage565Row(tft, clipL, displayY, clipW, line565);
    }
    free(line565);
    return true;
  }

  const int16_t srcX = (int16_t)(clipL - bgL);
  const int16_t srcY = (int16_t)(clipT - bgT);
  char path[48];
  sceneFilename(SceneSprite::Background, path, sizeof(path));
  return sdAssets().blitBmpRegion(tft, path, srcX, srcY, clipW, clipH, clipL,
                                  clipT);
}

bool SpriteAssets::restoreBackgroundCircle(TFT_eSPI& tft, int16_t cx,
                                           int16_t cy, int16_t radius) {
  if (!_backgroundReady || radius <= 0) {
    return false;
  }

  const int16_t bgL = _backgroundDstX;
  const int16_t bgT = _backgroundDstY;
  const int16_t bgR = (int16_t)(bgL + _backgroundDisplayW);
  const int16_t bgB = (int16_t)(bgT + _backgroundDisplayH);

  const int32_t rSq = (int32_t)radius * (int32_t)radius;
  const int16_t maxRowW = (int16_t)(radius * 2 + 1);

  uint16_t* line565 = nullptr;
  if (_backgroundCached && _backgroundPixels && _backgroundScale > 1) {
    line565 = (uint16_t*)malloc((size_t)maxRowW * sizeof(uint16_t));
    if (!line565) {
      return false;
    }
  }

  bool any = false;
  for (int16_t dy = -radius; dy <= radius; dy++) {
    const int32_t dxMax = rSq - (int32_t)dy * (int32_t)dy;
    if (dxMax < 0) {
      continue;
    }

    const int16_t halfW = (int16_t)sqrtf((float)dxMax);
    const int16_t y = (int16_t)(cy + dy);
    if (y < bgT || y >= bgB) {
      continue;
    }

    const int16_t x = (int16_t)(cx - halfW);
    const int16_t w = (int16_t)(halfW * 2 + 1);

    const int16_t clipL = (int16_t)max((int)x, (int)bgL);
    const int16_t clipR = (int16_t)min((int)(x + w), (int)bgR);
    if (clipL >= clipR) {
      continue;
    }
    const int16_t clipW = (int16_t)(clipR - clipL);

    if (_backgroundCached && _backgroundPixels) {
      if (_backgroundScale <= 1) {
        const int16_t srcX = (int16_t)(clipL - bgL);
        const int16_t srcY = (int16_t)(y - bgT);
        const uint16_t* line =
            _backgroundPixels +
            (size_t)srcY * (size_t)_backgroundImgW + (size_t)srcX;
        pushImage565Row(tft, clipL, y, clipW, line);
        any = true;
        continue;
      }

      const uint8_t scale = _backgroundScale;
      const int16_t cacheY = (int16_t)((y - bgT) / scale);
      const uint16_t* cacheRow =
          _backgroundPixels + (size_t)cacheY * (size_t)_backgroundImgW;
      for (int16_t col = 0; col < clipW; col++) {
        const int16_t displayX = (int16_t)(clipL + col);
        const int16_t cacheX = (int16_t)((displayX - bgL) / scale);
        line565[col] = cacheRow[cacheX];
      }
      pushImage565Row(tft, clipL, y, clipW, line565);
      any = true;
      continue;
    }

    const int16_t srcX = (int16_t)(clipL - bgL);
    const int16_t srcY = (int16_t)(y - bgT);
    char path[48];
    sceneFilename(SceneSprite::Background, path, sizeof(path));
    if (sdAssets().blitBmpRegion(tft, path, srcX, srcY, clipW, 1, clipL, y)) {
      any = true;
    }
  }

  if (line565) {
    free(line565);
  }
  return any;
}

bool SpriteAssets::drawBackground(TFT_eSPI& tft, int16_t screenW,
                                    int16_t screenH) {
  if (!_sdReady) {
    return false;
  }

  char path[48];
  sceneFilename(SceneSprite::Background, path, sizeof(path));

  int16_t w = 0;
  int16_t h = 0;
  if (!sdAssets().peekBmpSize(path, w, h)) {
    if (!_backgroundLogged) {
      CB_SERIAL_PRINT("Sprites: background not found (");
      CB_SERIAL_PRINT(path);
      CB_SERIAL_PRINTLN(")");
      _backgroundLogged = true;
    }
    _backgroundReady = false;
    return false;
  }

  const int16_t dstX = (int16_t)((screenW - w) / 2);
  const int16_t dstY = (int16_t)((screenH - h) / 2);
  _backgroundDstX = dstX;
  _backgroundDstY = dstY;
  _backgroundDisplayW = w;
  _backgroundDisplayH = h;

  (void)tryCacheBackground(path, w, h);

  if (_backgroundCached && _backgroundPixels) {
    if (_backgroundScale <= 1) {
      pushImage565(tft, dstX, dstY, w, h, _backgroundPixels);
    } else {
      const uint8_t scale = _backgroundScale;
      for (int16_t sy = 0; sy < _backgroundImgH; sy++) {
        const uint16_t* cacheRow =
            _backgroundPixels + (size_t)sy * (size_t)_backgroundImgW;
        pushUpscaledRow(tft, dstX, (int16_t)(dstY + sy * scale), w, cacheRow,
                        _backgroundImgW, scale);
      }
    }
    if (!_backgroundLogged) {
      CB_SERIAL_PRINT("Sprites: drawn background ");
      CB_SERIAL_PRINT(w);
      CB_SERIAL_PRINT("x");
      CB_SERIAL_PRINT(h);
      CB_SERIAL_PRINT(" from ");
      CB_SERIAL_PRINTLN(path);
      _backgroundLogged = true;
    }
    _backgroundReady = true;
    return true;
  }

  if (!sdAssets().blitBmpRgb565(tft, dstX, dstY, path, w, h)) {
    if (!_backgroundLogged) {
      CB_SERIAL_PRINT("Sprites: background blit failed (");
      CB_SERIAL_PRINT(path);
      CB_SERIAL_PRINTLN(")");
      _backgroundLogged = true;
    }
    _backgroundReady = false;
    return false;
  }

  if (!_backgroundLogged) {
    CB_SERIAL_PRINT("Sprites: drawn background ");
    CB_SERIAL_PRINT(w);
    CB_SERIAL_PRINT("x");
    CB_SERIAL_PRINT(h);
    CB_SERIAL_PRINT(" from ");
    CB_SERIAL_PRINTLN(path);
    _backgroundLogged = true;
  }

  _backgroundReady = true;
  return true;
}

bool SpriteAssets::ensureSceneLoaded(SceneSprite id) {
  if (id == SceneSprite::Background) {
    return false;
  }
  const uint8_t idx = (uint8_t)id;
  if (idx >= (uint8_t)SceneSprite::Count) {
    return false;
  }
  if (_scenes[idx].pixels) {
    return true;
  }
  // Allow a fresh attempt after earlier heap skips / OOM.
  _scenes[idx].attempted = false;
  return loadSceneSprite(id);
}

bool SpriteAssets::loadSceneSprite(SceneSprite id) {
  if (id == SceneSprite::Background) {
    return false;
  }
  const uint8_t idx = (uint8_t)id;
  if (idx >= (uint8_t)SceneSprite::Count) {
    return false;
  }

  SceneEntry& entry = _scenes[idx];
  if (entry.pixels || entry.attempted) {
    return entry.pixels != nullptr;
  }

  entry.chromaKey = sceneUsesChroma(id);

  char path[48];
  sceneFilename(id, path, sizeof(path));

  CardPresence presence[kCardCount];
  buildCardPresence(_cacheState, _localPlayerIndex, presence);

  const size_t sceneReserve = SPRITE_MIN_FREE_HEAP_HAND;
  if (_sceneCachedBytes >= SPRITE_SCENE_MAX_BYTES ||
      ESP.getFreeHeap() < sceneReserve) {
    (void)ensureHeapRoom(presence, 255, sceneReserve);
  }

  if (_sceneCachedBytes >= SPRITE_SCENE_MAX_BYTES ||
      ESP.getFreeHeap() < sceneReserve) {
    CB_SERIAL_PRINT("Sprites: scene skip (budget) ");
    CB_SERIAL_PRINTLN(sceneBasename(id));
    return false;
  }

  uint16_t* pixels = nullptr;
  int16_t w = 0;
  int16_t h = 0;
  const int16_t transparentIndex =
      entry.chromaKey ? (int16_t)SPRITE_CHROMA_PALETTE_INDEX : (int16_t)-1;
  if (!sdAssets().loadBmpRgb565(path, pixels, w, h, transparentIndex)) {
    // Missing file only — don't permanent-lock on transient OOM.
    int16_t pw = 0;
    int16_t ph = 0;
    if (!sdAssets().peekBmpSize(path, pw, ph)) {
      entry.attempted = true;
    }
    CB_SERIAL_PRINT("Sprites: scene load failed ");
    CB_SERIAL_PRINTLN(path);
    return false;
  }

  const size_t spriteBytes = (size_t)w * (size_t)h * sizeof(uint16_t);
  if (_sceneCachedBytes + spriteBytes > SPRITE_SCENE_MAX_BYTES) {
    SdAssetLoader::freeRgb565(pixels);
    entry.attempted = true;
    CB_SERIAL_PRINT("Sprites: scene too large ");
    CB_SERIAL_PRINT(w);
    CB_SERIAL_PRINT("x");
    CB_SERIAL_PRINT(h);
    CB_SERIAL_PRINT(" ");
    CB_SERIAL_PRINTLN(sceneBasename(id));
    return false;
  }

  if (ESP.getFreeHeap() < sceneReserve) {
    (void)ensureHeapRoom(presence, 255, sceneReserve);
  }

  entry.pixels = pixels;
  entry.w = w;
  entry.h = h;
  entry.attempted = true;
  _sceneCachedBytes += spriteBytes;

  CB_SERIAL_PRINT("Sprites: loaded scene ");
  CB_SERIAL_PRINT(sceneBasename(id));
  CB_SERIAL_PRINT(" (");
  CB_SERIAL_PRINT(w);
  CB_SERIAL_PRINT("x");
  CB_SERIAL_PRINT(h);
  CB_SERIAL_PRINT(", ");
  CB_SERIAL_PRINT(_sceneCachedBytes);
  CB_SERIAL_PRINTLN(" scene bytes)");
  return true;
}

const uint16_t* SpriteAssets::cardPixels(const Card& card, int16_t& w,
                                         int16_t& h) {
  const uint8_t idx = cardIndex(card);
  if (idx >= kCardCount) {
    w = 0;
    h = 0;
    return nullptr;
  }

  if (!_cards[idx].pixels && _sdReady && card.isValid()) {
    CardPresence presence[kCardCount];
    buildCardPresence(_cacheState, _localPlayerIndex, presence);
    const bool handPriority =
        presence[idx].inHumanHand || presence[idx].inReveal;
    tryLoadCard(idx, card, handPriority);
  }

  if (!_cards[idx].pixels) {
    w = 0;
    h = 0;
    return nullptr;
  }

  w = _cards[idx].w;
  h = _cards[idx].h;
  return _cards[idx].pixels;
}

bool SpriteAssets::hasSceneSprite(SceneSprite id) const {
  const uint8_t idx = (uint8_t)id;
  if (idx >= (uint8_t)SceneSprite::Count) {
    return false;
  }
  return _scenes[idx].pixels != nullptr;
}

bool SpriteAssets::sceneUsesChromaKey(SceneSprite id) const {
  const uint8_t idx = (uint8_t)id;
  if (idx >= (uint8_t)SceneSprite::Count) {
    return false;
  }
  return _scenes[idx].chromaKey;
}

const uint16_t* SpriteAssets::scenePixels(SceneSprite id, int16_t& w,
                                          int16_t& h) {
  const uint8_t idx = (uint8_t)id;
  if (idx >= (uint8_t)SceneSprite::Count) {
    w = 0;
    h = 0;
    return nullptr;
  }

  if (id == SceneSprite::Background) {
    w = 0;
    h = 0;
    return nullptr;
  }

  if (!_scenes[idx].pixels && _sdReady) {
    loadSceneSprite(id);
  }

  if (!_scenes[idx].pixels) {
    w = 0;
    h = 0;
    return nullptr;
  }

  w = _scenes[idx].w;
  h = _scenes[idx].h;
  return _scenes[idx].pixels;
}
