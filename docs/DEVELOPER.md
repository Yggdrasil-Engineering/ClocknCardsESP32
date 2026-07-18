# Clockn' Cards ESP32 — Developer Notes

**Release:** `1.0.7`  
**Version string:** `arduino/ClocknCardsESP32/config.h`

Technical reference for contributors. Players should start with [README.md](../README.md).

---

## Release scope

| Area | Status |
|------|--------|
| Solo game (touch UI) | Complete — full 4-player rules |
| AI (6 archetypes) | Complete |
| Clock UI | Procedural dial cache, hand animation, coin stacks |
| WiFi multiplayer | 2–4 humans, host-authoritative, AI fill |
| SD sprites | Cards, background, clock hand; procedural fallback |
| Performance | 15-card smart cache, partial redraw on selection |
| Serial flash | Off by default (`CLOCKN_CARDS_SERIAL_*` in `config.h`) |

**Toolchain:** Arduino IDE (primary). **Hardware:** ESP32-2432S028R (CYD2USB).

---

## Source layout

```
arduino/ClocknCardsESP32/
├── ClocknCardsESP32.ino       Main loop, UI routing
├── config.h                  Version, RAM/sprite limits
├── GameController.*          Solo game loop
├── MultiplayerController.*   Host-authoritative MP
├── GameState.* / GameEngine.* / MoneyManager.* / Clock.* / Deck.* / Card.*
├── AIBrain.* / Player.*
├── WiFiNetworkManager.*      SoftAP + TCP
├── LobbyScreen.* / MainMenuScreen.* / SettingsScreen.*
├── ClockRenderer.*           Procedural dial + face cache + hand
├── ClockScreen.* / HandRenderer.* / CardSprite.*
├── SdAssetLoader.* / SpriteAssets.* / SpriteDraw.*
├── UiOverlay.* / UiBridge.*
└── SerialConsole.*
```

---

## Graphics architecture

| Layer | Source |
|-------|--------|
| Background | SD `background.bmp` → half-res RAM cache; region restore under UI |
| Clock dial | **Procedural** on-device → `TFT_eSprite` cache; optional SD `clockface.bmp` |
| Clock hand | SD `clockhand.bmp` (chroma) or procedural line |
| Cards | SD `cards/*.bmp` (chroma); 15-face smart cache; procedural fallback |
| Hand band | Opaque dark grey panel |

Chroma key: palette index **51** or `#FF00FF` → RGB565 `0xF81F`.

Card selection uses `ClockRedrawScope::HandAndStatus` — hand, status, and clock overlay only (no full background restore).

---

## Multiplayer (summary)

- Transport: JSON over TCP; host runs `GameState` + `GameEngine`
- Host broadcasts `gsync` per client (personalized hand in payload)
- Clients send `play`, `dir`, `cout`, and `hsync` (hand re-request when short at round start)
- Host replies to `hsync` / rejected plays with a personalized `gsync`; one delayed nudge resync if a client still hasn't played
- Default WiFi password in lobby: `clockncards`

---

## Serial logging (flash)

Device builds leave both flags **0** in `config.h` so sandbox CLI and verbose chatter are compiled out (~tens of KB flash):

| Flag | Default | Enables |
|------|---------|---------|
| `CLOCKN_CARDS_SERIAL_CLI` | `0` | `help`, deck/clock/state/showdown/money sandboxes |
| `CLOCKN_CARDS_SERIAL_VERBOSE` | `0` | Game/sprite/net/event/lobby Serial spam |

Boot + hard-fail messages stay. Set a flag to `1` when debugging over USB.

---

## Optional future work

- Splash BMP at boot
- NVS WiFi credential persistence
- ESP-NOW mesh
- Card fly animations

---

## Acknowledgments

CYD pin maps, TFT_eSPI board config, and bitbang-touch bring-up drew on [ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display) and [ESP32-Marauder-Cheap-Yellow-Display](https://github.com/Fr4nkFletcher/ESP32-Marauder-Cheap-Yellow-Display). See [README credits](../README.md#credits--acknowledgments).

---

## Related docs

| File | Contents |
|------|----------|
| [README.md](../README.md) | Build, hardware, play |
| [sd-card/README.md](../sd-card/README.md) | BMP assets, chroma-key, RAM |
| [GAME-RULES.md](GAME-RULES.md) | Full rules reference |
