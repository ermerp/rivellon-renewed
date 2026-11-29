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

## The hero's light circle – open

- Seen by the human in a dungeon, a house, in the evening and at night (2026-11-01): a lit disc that moves with the hero; its size matches the library's player lights (≈240 px in the dungeon, ≈320 px outside at night).
- **But the library entries do not drive it:** raising entries 1–3 ×2.5 in memory (3 ms after the library loaded, before loading a save, and while the circle was drawn) left the circle unchanged, and no code in `div.exe` reads entries 1–3. The circle's values come from somewhere else (a copy, or values in code or in `slash1.dll`). Next step: a debugger breakpoint on the layer's light methods while the circle is drawn.
- Right after loading a save the circle is not drawn until the hero moves (`docs/dev/test-sequences.md`).
