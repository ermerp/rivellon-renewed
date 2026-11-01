# Lights and the hero's light circle

What lights the game draws and where their values come from – the basis for F80 (the light circle around the hero is sized for 800×600). Checked in Ghidra 12.2 (1.0062A) and in memory, 2026-11-01. Leads: OpenDivine `re_docs/lighting.md` (ambient, light sources, glow) and `formats/cmp.md` (archive layout, name obfuscation); divproxy's agent class layout (`agent_light`). Every address below checked in our files.

## The light library

- **Files:** `static\light.lib` (a commented script: one `begin <type> … end <type>` block per light) and `static\light.str` (light names by index, for the editor's "lightid" on objects). Neither lies loose in the game folder – both are entries of the archive `dat\flat.cmp`, read through the script scanner (`0x534610` opens `dat\flat.cmp` first).
- **Loaded once at start** by `0x49FF20` (after the renderer is set up): library object (0x14 bytes) in the global `[0x658C5C]`, `.lib` parsed by `0x402B60`, `.str` by `0x402BD0`.
- **Layout:** `+0x00` entry array, `+0x04` count (70 lights in 1.0062A); an entry is 12 bytes – name (`char*`), description pointer, type (0 normal, 1 noise, 2 shockwave, 3 periodic shockwave, 4 polar, 5 cylinder). Name → index: `0x401050`.
- **A NORMAL description** (0x48 bytes, parser `0x4019A0`): `+0x0C`/`+0x10`/`+0x14` color (floats 0–1), `+0x1C` power flag, `+0x2C` inside/outside (−1 = ignore), `+0x30` max radius, `+0x34` min radius (ints, pixels), `+0x38` bridge, `+0x3C` block. Checked by reading the loaded library in memory.
- **The hero's lights** are entries 1–3: "Player Inside" (80, 180), "Player Outside" (220, 320), "Player Dungeon" (180, 240, white); entry 4 "Default Light" and most object lights use (70, 150).

## How lights reach the screen

- **Per frame** `0x4010B0` (`__thiscall` on the library: index, position offset, frame) passes a light's description to the renderer's layer object (`[0x746A58]`, methods `+0x48`–`+0x5C` by type); `slash1.dll` copies the 0x48 bytes into a light object on every call (`CNormalLight`, ctor `0x1000CC70`, add `0x10010680`). Callers: object lights (`sb_light`, scene draw `0x59E200`), an item under the mouse (`0x4A25E0`, `0x4A3070`), magic (`0x538600`, `0x538700`), effects (`0x4E7470`, `0x4ED710`, `0x4ED900`), the walking mine and explosions (`0x5749F0`, `0x574140`).
- **Agent classes** name a light with `set agent light $` (class command 0x45 in the class parser `0x412960`; index stored in the class at `+0x100`).

## The hero's light circle

- Seen by the human in a dungeon, a house, in the evening and at night (2026-11-01): a lit disc that moves with the hero.
- **Not a library light:** its values are constants in code. The hero's display object (the per-agent sprite object, agent pointer at `+0x23C`) draws it in `0x448250` (`__thiscall`: camera x, camera y, "inside" flag), called once per frame from the object's draw `0x44A180`. It hands its own 0x48-byte NORMAL description (heap, pointer at `+0x28C`; light type at `+0x290`, 0 = normal) straight to the layer method `+0x48` – not through `0x4010B0`, so raising the library's "Player …" entries had no effect. Found with a vtable probe on the layer object (every method logged with its return address), 2026-11-01.
- **Radii:** outside min 220 / max 320 px, inside (house, dungeon) min 180 / max 220 px, written to `+0x268`/`+0x26C` on every call and then multiplied by a percentage at `+0x264` (÷ 100) into the description's `+0x34`/`+0x30`. Color (1.0, 0.8, 0.6), bridge and block flags 1, height = agent height + 4.
- **The percentage `+0x264`** (0–100, set to 100 when the object is made in `0x447D40`) fades the light: the animation step `0x448850` adds `+0x260` per step to it for the controlled agent and clamps it to 0–100. Changing it only for the duration of the `0x448250` call scales both radii and keeps the fade (tested ×2.4 and ×3.2 in `T-Gegner…`, 2026-11-01).
- **When it is drawn:** only for agent id 0x78 or agents without flags `0x10000100` at agent `+0x224`, with a description present, and only inside, or when the hour (`0x50BFE0`) is outside 9–19, or while the global `[0x751824]` is set.
- Right after loading a save the circle is not drawn until the hero moves (`docs/dev/test-sequences.md`).
- **Goes out at north walls at high resolutions – the game's own behavior:** in a dungeon the circle vanishes while the hero stands right in front of a wall to the north (top of the screen) and comes back when he steps away. At 2560×1440 it happens with every mod feature on, with all `[Sight]` features `original` and fog off, and **in the game without the mod** (resolution set only in `config.div`); at 1024×768 without the mod the circle stays (save `T-Wand`, 2026-11-01). Sometimes, instead of going out, the circle is replaced by a red-brown tint over the whole floor (human's screenshot and an automated shot, both with the hero at the wall). So the game's light test depends on the screen size; where is not traced. Judge only after the circle has faded in (walk first, then go to the wall).
