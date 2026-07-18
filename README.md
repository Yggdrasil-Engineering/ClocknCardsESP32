# Clockn' Cards for ESP32 Cheap Yellow Display

Play **Clockn' Cards** — the strategic legally distinct fan made version of Chronobind, the clock-and-cards game from *Final Fantasy XIII-2* (*Sazh: Heads or Tails?*) — on a **standalone ESP32 Cheap Yellow Display**. No PC, no internet required for solo play or local WiFi multiplayer.

**Version:** `1.0.7`  
**Status:** Release — feature-complete, hardware-tested  
**Open in Arduino IDE:** [`arduino/ClocknCardsESP32/ClocknCardsESP32.ino`](arduino/ClocknCardsESP32/ClocknCardsESP32.ino)

![Four CYD boards mid-game — each player has their own hand on a shared clock](docs/photos/multiplayer_midgame.png)

*Four Cheap Yellow Displays on one table: local WiFi multiplayer, personalized hands, shared clock. No PC required.*

| Document | Contents |
|----------|----------|
| [docs/GAME-RULES.md](docs/GAME-RULES.md) | Full rules + on-device controls |
| [sd-card/README.md](sd-card/README.md) | Optional SD card artwork (BMP, chroma-key) |
| [docs/DEVELOPER.md](docs/DEVELOPER.md) | Architecture, MP summary, source map |

---

## What is Clockn' Cards?

A **4-player, turn-based card game** built around a **13-position clock**:

1. Each player holds **5 cards** from a standard deck (no jokers).
2. Each round, everyone plays one **rank** (e.g. all their 7s). Highest card wins — with **position-match** and **Ace** trump rules.
3. The winner moves the clock **clockwise or counter-clockwise** by the winning card's value.
4. Played cards **bind coins** to matching clock positions (7 → position 7, King → 13).
5. Crossing position **13** **charges** the clock and raises bind payouts.
6. Landing on a spot with **prior-round** binds lets the winner **clock out** for a big payout — or keep playing for a larger win.

Everyone starts with **1,000 coins**. Playing cards costs coins; bankruptcy and clockouts decide the winner.

→ **[Full rules & touch controls](docs/GAME-RULES.md)**

---

## What this port includes

| Feature | Details |
|---------|---------|
| **Solo game** | You + 3 AI opponents, full rules |
| **Local multiplayer** | 2–4 humans over WiFi — host board creates the network, **no router or internet** |
| **AI personalities** | 6 archetypes (see below); difficulty in Settings |
| **Touch UI** | Clock with procedural gold dial, animated hand, coin stacks, bind/charge badges |
| **Optional SD art** | BMP card faces, background, clock hand — procedural fallback if no card |
| **Settings** | Player name, AI difficulty, on-screen keyboard |

### AI archetypes

| Archetype | Style |
|-----------|--------|
| **Calculator** | Odds-focused, conservative |
| **Gambler** | High-risk plays |
| **Opportunist** | Exploits clock position and binds |
| **Blocker** | Disrupts leaders |
| **Speedster** | Aggressive tempo |
| **Maniac** | Chaotic aggression |

---

## Hardware

| Item | Requirement |
|------|-------------|
| Board | **ESP32-2432S028R** (CYD2USB / Cheap Yellow Display) |
| Display | ILI9341, **320×240** landscape (`TFT_INVERSION_OFF`) |
| Touch | XPT2046 (bitbang driver in sketch) |
| microSD | Optional — custom BMP artwork (FAT32, CS **GPIO 5**) |
| USB | Data-capable cable for upload & power |

Display pin config comes from the [ESP32 Cheap Yellow Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) project — see setup below.

---

## Quick start

### 1. One-time Arduino setup

1. Install **esp32** board support (Espressif) via Boards Manager.
2. Install libraries: **TFT_eSPI**, **XPT2046_Bitbang_Slim**.
3. Copy CYD TFT config into your TFT_eSPI library:
   ```
   ESP32-Cheap-Yellow-Display/DisplayConfig/CYD2USB_ILI9341/User_Setup.h
     →  Documents/Arduino/libraries/TFT_eSPI/User_Setup.h
   ```
4. In TFT_eSPI, ensure `User_Setup_Select.h` only activates `#include <User_Setup.h>`.

### 2. Upload

1. Open **`arduino/ClocknCardsESP32/ClocknCardsESP32.ino`**
2. Board: **ESP32 Dev Module**
3. Upload speed: **115200** if upload fails
4. Serial Monitor: **115200**

### 3. Play

Tap **Solo Game** on the menu — or **Host Game** / **Join Game** for multiplayer.

Expected serial output:

```
Clockn' Cards ESP32 boot
Version: 1.0.7
SD:     mounted, type 3
Sprites: SD ready (assets load on demand)
Ready — tap Solo Game to play!
```

(`SD: mount failed` is fine — the game falls back to procedural art.)

---

## Main menu

| Button | Action |
|--------|--------|
| **Solo Game** | 4-player game (you + 3 AI) |
| **Host Game** | Creates WiFi AP `ClocknCards-*`, lobby, start when all ready |
| **Join Game** | Scan for hosts, connect, ready up |
| **Settings** | Player name, AI difficulty |

**Multiplayer WiFi password (built-in lobby):** `clockncards`

### Multiplayer flow

1. **Host** taps Host Game → other boards tap Join Game → scan → connect.
2. Each player taps **Ready** in the lobby.
3. Host taps **Start**. Empty seats are filled by AI on the host board.
4. Host runs the game loop; clients receive personalized hand sync over TCP.

No internet, router, or account required — only boards in range of the host AP.

![Four CYD boards in a multiplayer lobby — one host, three joined, all Ready](docs/photos/multiplayer_lobby.png)

*Lobby on real hardware: one board hosting, three joined, everyone Ready to start.*

---

## How to play (touch)

1. **Tap a card** in your hand to select its rank (all cards of that rank highlight).
2. Tap the same rank again to **clear** selection.
3. Tap **PLAY** to submit (plays all cards of the selected rank).
4. If you **win the round**, choose **clockwise** or **counter-clockwise** on the overlay.
5. If **clockout** is available, choose **Yes** or **No**.
6. Watch the **round log** (right panel) and opponent wallets for status.

While selecting a rank, the clock highlights preview positions for that card value.

More detail: **[docs/GAME-RULES.md](docs/GAME-RULES.md)**

---

## Optional SD card artwork

Without SD, the game uses **procedural card faces** and a **procedural clock dial** (cached in RAM) — fully playable.

With SD, copy **`sd-card/clockncards/`** to the **root** of a FAT32 microSD card:

```
/clockncards/cards/*.bmp           — 52 faces (As.bmp, 10h.bmp, …)
/clockncards/scene/background.bmp — full-screen backdrop (optional)
/clockncards/scene/clockhand.bmp  — rotating hand (optional, chroma-key)
/clockncards/scene/clockface.bmp  — overrides procedural dial (optional)
```

The **clock dial is drawn procedurally on-device** unless you supply `clockface.bmp`. See **[sd-card/README.md](sd-card/README.md)** for BMP format, chroma-key (palette index 51 / `#FF00FF`), and RAM budgets.

Regenerate placeholder assets:

```bash
python tools/generate_placeholder_assets.py
```

Preview procedural dial math on desktop:

```bash
python tools/ClockfaceGenerator.py
```

---

## Project structure

```
.
├── arduino/ClocknCardsESP32/   ← Open this in Arduino IDE (primary build)
├── sd-card/clockncards/        Template BMP assets for microSD
├── tools/                      Asset + clockface generators
└── docs/                       Rules + developer notes
```

---

## Configuration

Tune in **`arduino/ClocknCardsESP32/config.h`**:

| Define | Default | Purpose |
|--------|---------|---------|
| `SPRITE_MAX_CACHED_CARDS` | 15 | Max card faces kept in RAM |
| `BACKGROUND_CACHE_SCALE` | 2 | Half-res background cache (~38 KB vs ~150 KB) |
| `SPRITE_MIN_FREE_HEAP` | 64 KB | Stop loading sprites if heap is low |
| `CLOCK_FACE_CACHE_MAX_BYTES` | 72 KB | Procedural dial sprite budget |

---

## Troubleshooting

| Problem | Fix |
|---------|-----|
| White screen | Wrong TFT_eSPI `User_Setup.h` — use CYD2USB ILI9341 config |
| Upload fails | Upload speed **115200**; try another USB cable/port |
| Touch inaccurate | Tune `CYD_TOUCH_Z_THRESHOLD` in `CYDTouchInput.h` |
| SD not mounting | FAT32 card; CS = GPIO 5; check serial for `SD: mount failed` |

---

## Version history

| Version | Highlights |
|---------|------------|
| **1.0.7** | Current release string in `config.h` — full game, MP, SD sprites, background compositing, smart cache |
| 1.0.0-esp32-cyd | First tagged CYD release |
| 0.7.x | SD sprites, chroma layers, procedural clock cache |
| 0.6.x | WiFi lobby + host-authoritative multiplayer |
| Earlier | Core port from web-based toy version, touch UI, solo + AI |

---

## Credits & acknowledgments

Clockn' Cards is a **fan-made** game inspired by the mini-game in **Final Fantasy XIII-2** (*Sazh: Heads or Tails?* DLC). It is **not affiliated with or endorsed by Square Enix**. *Final Fantasy* and related names are trademarks of Square Enix.

The firmware, UI, assets, and rules text in this repository were written from scratch (rules reconstructed from memory and public play footage — not copied from Square Enix materials).

Built for standalone play on the Cheap Yellow Display: "kitchen-table" multiplayer, no cloud or router required! Play with your friends in the woods?

### Hardware / CYD references

This port was brought up against community CYD documentation and examples. **Thank you** to these projects — we did not vend their code into this repo, but we leaned on them for pin maps, TFT_eSPI board config, and the bitbang-touch approach that keeps touch off the hardware SPI bus (so display + microSD can coexist):

| Project | How we used it |
|---------|----------------|
| [ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) (Brian Lough / community) | CYD2USB ILI9341 `User_Setup.h`, [PINS.md](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/PINS.md) (incl. SD on VSPI / CS GPIO 5), and CYD2USB touch bring-up notes |
| [ESP32-Marauder-Cheap-Yellow-Display](https://github.com/Fr4nkFletcher/ESP32-Marauder-Cheap-Yellow-Display) (Fr4nkFletcher) | Confirmed CYD resistive-touch wiring and the practical pattern of talking to the XPT2046 over **software SPI (bitbang)** instead of the hardware-SPI touch library |

### Libraries

| Library | Role |
|---------|------|
| [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) (Bodmer) | Display |
| [XPT2046_Bitbang_Slim](https://github.com/TheNitek/XPT2046_Bitbang_Arduino_Library) (TheNitek) | Bitbang XPT2046 touch driver used by `CYDTouchInput.h` |

### How this was built (AI disclosure)

This project was built over **several months** with heavy help from AI coding tools in [Cursor](https://cursor.com): mainly **Claude Opus**, **Composer**, and **Cursor Grok**, used together for implementation, debugging, and iteration.

That does **not** mean it was fully “vibe coded” and shipped blind. It also was **not** line-by-line hand-audited like a commercial firmware review. The real process sat in the middle:

1. Reconstruct rules from memory and public play footage.
2. Build and flash on real CYD hardware.
3. **Playtest** — alone and over local WiFi multiplayer.
4. Fix what felt wrong: timing, touch, heap, sync, UI clarity.
5. Polish slowly, then play again.

Most of the effort went into that playtest → tweak → playtest loop, not into polishing every source file to perfection.

**Art:** Almost all SD card assets (card faces, etc.) were **hand-made**. The table **background** and **clock hand** were generated with **ChatGPT**, then downsampled / cleaned up for the CYD.

---

## License

This project's **original** source code, documentation, and assets are released under the **MIT License** — see [LICENSE](LICENSE).

That license covers only work created for this repository. It does **not** grant any rights to Square Enix intellectual property, trademarks, or the original Final Fantasy XIII-2 mini-game.
