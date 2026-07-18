# Clockn' Cards SD card assets

Copy the contents of this folder to the **root** of a FAT32 microSD card:

```
microSD:/
└── clockncards/
    ├── cards/
    │   ├── As.bmp
    │   ├── 2s.bmp
    │   ├── ...
    │   └── Kc.bmp
    └── scene/
        ├── background.bmp   (optional — full-screen backdrop)
        ├── clockface.bmp    (optional — overrides procedural face)
        └── clockhand.bmp    (optional — rotating hand, chroma-key)
```

## File naming

### Card faces

Each card uses the same ASCII id as `Card::toAsciiString()`:

| Example | Meaning |
|---------|---------|
| `As.bmp` | Ace of spades |
| `10h.bmp` | Ten of hearts |
| `Kd.bmp` | King of diamonds |

All card faces use **chroma-key** transparency (index 51 or `#FF00FF`). Only `background.bmp` stays fully opaque.

The **clock dial** is drawn procedurally on-device and **cached once** (~72 KB) for smooth hand animation. Optional override: `scene/clockface.bmp` on SD (same chroma rules as hand).

Suit letters: **s** spades, **h** hearts, **d** diamonds, **c** clubs.

### Scene layers

| File | Layer | Transparency |
|------|-------|--------------|
| `background.bmp` | Full-screen backdrop (drawn once on full redraw) | Opaque |
| `clockface.bmp` | Optional override for procedural dial art | **Chroma key** |
| `clockhand.bmp` | Clock hand (rotates with game state) | **Chroma key** |

### Card faces

| Folder | Transparency |
|--------|--------------|
| `cards/*.bmp` | **Chroma key** (index 51 or `#FF00FF`) |

Place **`/clockncards/scene/background.bmp`** on the SD card (320×240 recommended). The firmware **caches it in RAM when heap allows** (~150 KB); otherwise it streams from SD. UI layers restore background pixels before redraw so text and the clock face composite cleanly. Serial: `Sprites: background cached (153600 bytes)` or `Sprites: drawn background 320x240 …`

Default **clock face** is procedural math (cached after first draw). Drop `clockface.bmp` on SD only if you want a custom bitmap instead.

Missing scene files are fine — the firmware falls back to procedural drawing for that layer.

## Image format

| Property | Value |
|----------|-------|
| Card size | **40 × 56** pixels (matches `CardSprite::kDefaultW/H`) |
| Background size | **320 × 240** recommended (full CYD screen) |
| Clock face | Procedural + one-time cache (~182×182), or optional BMP |
| Clock hand | Any size; **pivot at image center**; art should point **up** (12 o'clock) |
| Format | Uncompressed **8-bit indexed**, **24-bit**, or **16-bit RGB565** BMP |
| Orientation | Standard BMP (bottom-up rows), BI_RGB only (no compression) |

**Recommended:** export cards and scene layers as **8-bit indexed BMP** — smaller on SD, simple palette workflow.

## Chroma-key transparency

Sprites that need see-through areas (`cards/*.bmp`, `clockhand.bmp`) share the same rules. **`background.bmp` is the only fully opaque SD layer.**

### Option A — 8-bit indexed (recommended)

1. Export as **8-bit indexed / 256-color BMP** (BI_RGB, uncompressed).
2. Reserve **palette index 51** for transparency — paint all transparent pixels with color slot **51**.
3. Use all other indices (**0–50**, **52–255**) for visible art only (never use 51 for visible pixels).

At load time the firmware maps index 51 → chroma key; at draw time those pixels are skipped.

### Option B — 24-bit true color

1. Paint transparent pixels as **exactly `#FF00FF` (magenta)**.
2. Export as 24-bit BMP — skipped at draw time as RGB565 `0xF81F`.

**Tips for clean edges:** avoid soft anti-aliasing into magenta unless you want a hard cutout look; for pixel art, keep a 1 px hard edge.

## Regenerate placeholders

From the repo root:

```bash
python tools/generate_placeholder_assets.py
```

Then recopy `sd-card/clockncards/` to the card.

This generates all 52 card faces plus optional scene placeholders (`scene/`).

## Boot behavior

On startup the sketch:

1. Mounts the SD card (CYD VSPI, CS = GPIO 5).
2. Lazy-loads card faces from `/clockncards/cards/*.bmp` when first drawn.
3. Lazy-loads scene sprites from `/clockncards/scene/*.bmp` when first needed.
4. Falls back to procedural drawing if the card is missing, mount fails, or heap/cache limits are hit.

Serial log examples:

```
SD:     mounted, type 3
Sprites: SD ready (assets load on demand)
Sprites: loaded scene clockhand (64x64, 8192 scene bytes)
Sprites: loaded As (1 cached, 4480 bytes)
Sprites: 52/52 card faces (233472 bytes cached)
```

Without SD:

```
SD:     mount failed (procedural art fallback)
Sprites: using procedural art
```

## Draw order (game screen)

When scene art is present:

1. `background.bmp` — full screen (on full redraw only)
2. Procedural clock face — gold rings, diamond markers, hub
3. Clock nodes, coin stacks, badges
4. `clockhand.bmp` — chroma-key, rotated from hub
5. Hand cards, UI overlays

## RAM notes

| Asset set | Approx. RAM |
|-----------|-------------|
| Full 52-card cache (40×56 RGB565) | ~230 KB |
| Background 320×240 | ~150 KB once if heap allows, else streamed |
| Clock face (cached) | ~66 KB once |
| Clock hand 64×64 | ~8 KB |

The firmware keeps at most **`SPRITE_MAX_CACHED_CARDS` (15)** card faces (~67 KB) and evicts smartly:

- **Never evicts** cards in your hand (or faces pinned for an active showdown reveal)
- **Evicts discard-pile faces first** (not in deck, any hand, or opening card)
- **Before deck reshuffle** (`deck remaining < player count`), keeps cached deck art and trims discard / opponent-hand faces only
- **Showdown dim window** pins + loads reveal faces (`beginRevealCache`), then releases them and re-checks the clock hand (`endRevealCache`) while the backlight is low
- Scene sprites (`clockhand`, etc.) **retry** after a heap skip — they are only marked failed when the BMP itself is missing or oversized

Serial examples: `Sprites: evict 7h (14 cached)` then `Sprites: loaded Qs (15 cached, …)`.

The firmware also stops loading when free heap is exceeded *and* no lower-priority faces remain to flush:

| Setting | Default | Location |
|---------|---------|----------|
| `SPRITE_MAX_CACHE_BYTES` | 96 KB | `config.h` — card face byte budget |
| `SPRITE_MAX_CACHED_CARDS` | 15 | `config.h` — max card faces in RAM |
| `SPRITE_SCENE_MAX_BYTES` | 96 KB | `config.h` — scene sprite cache |
| `CLOCK_FACE_CACHE_MAX_BYTES` | 72 KB | `config.h` — procedural face sprite |
| `SPRITE_MIN_FREE_HEAP` | 64 KB | `config.h` — minimum free heap guard |
| `BACKGROUND_CACHE_SCALE` | 2 | `config.h` — half-res cache (4× less RAM), nearest-neighbor upscale |

A full deck **plus** a full-screen background may not fit on a non-PSRAM board — use smaller art, skip the background, or raise limits on PSRAM hardware.

Tune these in `arduino/ClocknCardsESP32/config.h`.
