# Bloons TD Mock-up — Image Generation Prompts

How to use this file:
1. Send **Prompt 0 (Context)** once at the start of a new chat with the image AI.
2. Send the asset prompts one at a time. Each one is self-contained and repeats the key style rules, so it also works in a fresh chat.
3. Save every result in `assets_raw/` under the file name given in the prompt. Only the final, checked files are copied to `res/`.
4. Check each result against its **Checklist** before moving on. If it fails, reply to the AI with the failed item only (for example: "the background is not transparent, regenerate with real alpha").
5. If the AI cannot produce a transparent background, ask for a plain solid magenta (#FF00FF) background instead and remove it afterwards (remove.bg or by hand).

---

## Prompt 0 — Context (send first)

```
I am building a small 2D tower-defense game in C++ with SDL3 for a university course,
inspired by "Bloons Tower Defense". I will ask you for game art assets one at a time.
Please read this context and keep it for all the following requests.

THE GAME
- A top-down map with a winding dirt path on grass.
- Balloons ("bloons") enter at one end of the path and float along it toward the exit.
- The player buys towers from a shop panel and places them on the grass next to the path.
- Towers automatically attack the balloon that is furthest along the path:
  - Dart Monkey: a monkey that throws darts.
  - Bomb Cannon: a cannon that fires bombs that explode.
- Balloons are made of layers. Each hit pops one layer and reveals the next:
  red is the last layer; blue pops into red; yellow pops into two blues.
- Popping balloons gives the player money. A UI sidebar shows the shop, money, lives
  and the round number, and has a "start round" button.

ART DIRECTION (applies to every asset)
- Bright, clean 2D cartoon style with thick dark outlines and simple flat shading,
  like a casual mobile tower-defense game. All assets must look like one consistent set.
- Strict top-down (bird's-eye) view for everything that appears on the map.
- PNG with a real transparent background (true alpha). No checkerboard pattern,
  no white or colored box behind the object, no drop shadow outside the object.
- No text, letters or numbers inside any image.
- Every request gives a file name. Always name the file you return exactly as given.
- Anything that rotates in the game (monkey, cannon, dart) must face straight UP (north).

SPRITE SHEETS
- Some assets are sprite sheets: several animation frames in ONE horizontal row.
- Every frame has exactly the same size, with no gaps, borders or padding between frames.
- The object stays centered at the same position in every frame; only the animated part changes.
- I will give the exact frame size and frame count in each request. Please follow them exactly.

Reply "ready" and wait for the first asset request.
```

---

## Prompt 1 — Map · `map.png`

```
FILE NAME: map.png (name the downloadable file exactly this).
Create the game map: map.png, exactly 1280 x 720 pixels, PNG format, top-down view, cartoon style
with thick outlines (same style as the rest of the set). This image is the full background,
so it does NOT need transparency.

- Green grass field with a few small decorations (bushes, rocks, flowers) that do not
  touch the path.
- One winding light-brown dirt path, about 60 px wide, with smooth curves.
- The path enters at the LEFT edge of the image and leaves at the RIGHT edge of the
  play area (x = 1040). It must stay entirely inside x = 0..1040.
- The right strip x = 1040..1280 is reserved for the UI sidebar: fill it with plain,
  slightly darker grass, with no path and no decorations.
- Leave several open grass areas right next to the path where towers can be placed.
- No text, no UI elements, no balloons, no towers.
```

Checklist: 1280×720 · path from left edge to x≈1040 · right 240 px clear · open spots near the path.

---

## Prompt 2 — UI panel · `panel.png`

```
FILE NAME: panel.png (name the downloadable file exactly this).
Create a UI panel background: panel.png, exactly 240 x 240 pixels, PNG format, transparent background
(real alpha), cartoon game UI style with thick outlines.

- A rounded rectangle filling the image with a wooden frame (about 12 px thick)
  and a lighter, flat parchment or light-wood inner area.
- The inner area must be plain and empty, because text and icons will be drawn on it.
- No text, no icons.
```

Checklist: 240×240 · transparent corners · plain inner area.

---

## Prompt 3 — Start button (sprite sheet) · `button_start_sheet.png`

```
FILE NAME: button_start_sheet.png (name the downloadable file exactly this).
Create a sprite sheet: button_start_sheet.png, exactly 400 x 64 pixels (PNG format), containing
2 frames in one horizontal row, each frame exactly 200 x 64 pixels, no gaps.
Transparent background (real alpha), cartoon game UI style with thick outlines.

The object: a green rounded-rectangle "start round" button with a big white
play-triangle icon in the center. NO text.

- Frame 0 (x 0..199): normal state, bright green, slight highlight on top.
- Frame 1 (x 200..399): pressed state, darker green, the button face shifted 2 px down,
  no top highlight.
```

Checklist: 400×64 · 2 frames of 200×64 · triangle icon, no text · frame 1 visibly pressed.

---

## Prompt 4 — Balloon · `bloon.png`

```
FILE NAME: bloon.png (name the downloadable file exactly this).
Create a single sprite: bloon.png, exactly 64 x 64 pixels, PNG format, transparent background
(real alpha), cartoon style with a thick dark outline, seen from above (top-down).

The object: a round party balloon with a small knot at the bottom, filling most
of the image and centered.

IMPORTANT: the balloon must be WHITE / light grey only, shaded with grey tones and a
white shine highlight. It must have NO color of its own, because the game tints it
red, blue or yellow in code.
```

Checklist: 64×64 · white/grey only · centered · transparent.

---

## Prompt 5 — Dart Monkey (sprite sheet) · `monkey_sheet.png`

```
FILE NAME: monkey_sheet.png (name the downloadable file exactly this).
Create a sprite sheet: monkey_sheet.png, exactly 384 x 96 pixels (PNG format), containing 4 frames
in one horizontal row, each frame exactly 96 x 96 pixels, no gaps.
Transparent background (real alpha), cartoon style with thick outlines, strict top-down view.

The object: a cute brown monkey seen from directly above, FACING UP (north), holding a dart
in its right hand. The monkey's body stays centered at the same spot in all frames;
only the throwing arm moves.

- Frame 0: idle, dart held at the side.
- Frame 1: arm pulled back, preparing to throw.
- Frame 2: arm extended forward (up), releasing the dart.
- Frame 3: follow-through, arm coming back to the side, no dart in hand.
```

Checklist: 384×96 · 4 frames of 96×96 · faces up · body does not move between frames.

---

## Prompt 6 — Bomb Cannon (sprite sheet) · `cannon_sheet.png`

```
FILE NAME: cannon_sheet.png (name the downloadable file exactly this).
Create a sprite sheet: cannon_sheet.png, exactly 384 x 96 pixels (PNG format), containing 4 frames
in one horizontal row, each frame exactly 96 x 96 pixels, no gaps.
Transparent background (real alpha), cartoon style with thick outlines, strict top-down view.

The object: a black iron cannon on a round wooden base, seen from directly above,
barrel POINTING UP (north). The base stays centered at the same spot in all frames.

- Frame 0: idle.
- Frame 1: barrel recoiled slightly back (down) toward the base.
- Frame 2: barrel back in place with a small orange muzzle flash at the barrel tip.
- Frame 3: idle with a tiny puff of grey smoke at the barrel tip.
```

Checklist: 384×96 · 4 frames of 96×96 · barrel points up · base does not move.

---

## Prompt 7 — Dart · `dart.png`

```
FILE NAME: dart.png (name the downloadable file exactly this).
Create a single sprite: dart.png, exactly 16 x 48 pixels, PNG format, transparent background
(real alpha), cartoon style with a thin dark outline, top-down view.

The object: a thin throwing dart POINTING UP: grey metal tip at the top,
thin wooden shaft, small red feathers at the bottom. Centered.
```

Checklist: 16×48 · points up · transparent.

---

## Prompt 8 — Bomb · `bomb.png`

```
FILE NAME: bomb.png (name the downloadable file exactly this).
Create a single sprite: bomb.png, exactly 32 x 32 pixels, PNG format, transparent background
(real alpha), cartoon style with a thick dark outline, top-down view.

The object: a round black cartoon bomb with a small white shine and a short
lit fuse with a tiny spark. Centered.
```

Checklist: 32×32 · transparent · readable at small size.

---

## Prompt 9 — Balloon pop (sprite sheet) · `pop_sheet.png`

```
FILE NAME: pop_sheet.png (name the downloadable file exactly this).
Create a sprite sheet: pop_sheet.png, exactly 576 x 96 pixels (PNG format), containing 6 frames
in one horizontal row, each frame exactly 96 x 96 pixels, no gaps.
Transparent background (real alpha), cartoon style with thick outlines.

The animation: a balloon popping. A white cartoon burst / star shape with small
white shards flying outward, centered in every frame.

- Frame 0: small burst.
- Frames 1-2: burst grows to its biggest size, shards start flying out.
- Frames 3-4: burst shrinks, shards are further out and smaller.
- Frame 5: only a few faint shards left, almost invisible.

Use WHITE and light grey only (no color), and NO text such as "POP".
```

Checklist: 576×96 · 6 frames of 96×96 · white only · fades out by frame 5.

---

## Prompt 10 — Bomb explosion (sprite sheet) · `explosion_sheet.png`

```
FILE NAME: explosion_sheet.png (name the downloadable file exactly this).
Create a sprite sheet: explosion_sheet.png, exactly 768 x 128 pixels (PNG format), containing 6 frames
in one horizontal row, each frame exactly 128 x 128 pixels, no gaps.
Transparent background (real alpha), cartoon style with thick outlines, top-down view.

The animation: a cartoon bomb explosion, centered in every frame.

- Frame 0: small bright yellow flash.
- Frames 1-2: orange-yellow fireball grows to fill most of the frame.
- Frame 3: fireball breaks up into orange and dark grey smoke puffs.
- Frames 4-5: grey smoke puffs drift outward and fade; frame 5 almost invisible.
```

Checklist: 768×128 · 6 frames of 128×128 · fades out by frame 5.

---

## Prompt 11 — Mouse cursor (sprite sheet) · `cursor_sheet.png`

```
FILE NAME: cursor_sheet.png (name the downloadable file exactly this).
Create a sprite sheet: cursor_sheet.png, exactly 96 x 48 pixels (PNG format), containing 2 frames
in one horizontal row, each frame exactly 48 x 48 pixels, no gaps.
Transparent background (real alpha), cartoon style with a thick dark outline.

The object: a white cartoon pointing-hand mouse cursor. The tip of the index finger
must be at the TOP-LEFT corner of each frame (that point is the click position).

- Frame 0: normal pointing hand.
- Frame 1: clicking: the hand slightly smaller/pressed, with 3 short "click" lines
  around the fingertip.
```

Checklist: 96×48 · 2 frames of 48×48 · fingertip at top-left in both frames.

---

## Prompt 12 — Coin icon · `icon_coin.png`

```
FILE NAME: icon_coin.png (name the downloadable file exactly this).
Create a single icon: icon_coin.png, exactly 32 x 32 pixels, PNG format, transparent background
(real alpha), cartoon game UI style with a thick dark outline.

The object: a shiny gold coin seen from the front, with a simple embossed rim and a
white shine highlight. No text or symbols on it. Centered.
```

Checklist: 32×32 · transparent · no symbol.

---

## Prompt 13 — Heart icon · `icon_heart.png`

```
FILE NAME: icon_heart.png (name the downloadable file exactly this).
Create a single icon: icon_heart.png, exactly 32 x 32 pixels, PNG format, transparent background
(real alpha), cartoon game UI style with a thick dark outline.

The object: a red heart with a small white shine highlight. Centered.
```

Checklist: 32×32 · transparent.

---

## After all assets are generated
- Final files go to `res/` with exactly these names.
- `res/test_bg.png` is deleted once `map.png` is in place.
