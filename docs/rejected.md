# Rejected approaches

One line each, with why – so they are not tried again. Rejected test methods and the incidents behind rules: [lessons.md](lessons.md). Decisions: [decisions.md](decisions.md).

## Platform and plugin

- 1.0034A EXE as main target – CD prompt / `slash1.dll` crash with videos above 1024×768; on hold, not dropped (`docs/re/patch-134.md`).
- `dinput.dll` / `ddraw.dll` as proxy – the game never loads `dinput.dll`; `ddraw.dll` is taken by dgVoodoo2.
- dgVoodoo2's own `WinMM.dll` – collides with the ASI loader, not needed.
- Patching the EXE (e.g. the forum byte patch at `0x8CCD6`) – rule 3.
- `debug on` in `config.lcl` for the developer mode – ignored by 1.0062A; the flag must be set in memory (`docs/re/developer-mode.md`).
- Console ports (PlayStation, Xbox, Switch) – the mod hooks a Windows x86 EXE, consoles need devkits, certification and Larian's rights; Steam Deck and Steam Machine are our console-like platforms.

## Overlay and screen captures

- D3D11-only overlay via dgVoodoo2 – does not exist on the Deck.
- Overlay text via GDI `GetDC` on the back buffer – the game does that only for a non-16-bit back buffer, so it is unproven under dgVoodoo2/WineD3D, and GDI has no alpha (`docs/re/overlay.md`).
- The game's raw bitmap fonts as the long-term overlay font – fixed 16-bit pixel sizes.
- Hooking the four screen readers in `div.exe` (save shot, thumbnail, bug report, editor capture) to hide the overlay – more signatures, covers nothing the single `CD3D6VideoMem` `+0x30` hook would not.
- Restoring the back buffer itself under the overlay before a capture – touches the screen; patching the game's copy is enough.

## Input and window

- Subclassing the window procedure for hotkeys – in full screen dgVoodoo2 replaces it without chaining to ours (`docs/re/input.md`).
- Taking the first visible window of the process as the game window – Bink and message boxes have their own; match the class `Divinity`.
- Binding debug key events by editing `keylist.txt` – the game only exports that file (`docs/re/key-events.md`).
- Filtering `WM_CHAR` control characters in the input hook for the Backspace bug – would hide them from every game window; the glyph check is the narrower fix.
- Clearing the key-up guard `0x6496DC` before Backspace's repeats – built on the wrong idea that text fields delete on key-down; the guard was 0 anyway (`docs/re/input.md`).
- Passing Windows' auto-repeats on as key-ups – follows the Windows timing (500 ms, then 30/s), too slow to start and too fast for the human; the press still acted only on release.
- Swallowing F10 against the menu loop – the game would lose the key; it is passed on as `WM_KEYDOWN`.
- An own borderless mode (window style) or dgVoodoo's `WindowedAttributes = borderless,fullscreensize` – `FullscreenAttributes = fake` does it with one key and keeps the game's full-screen setting.

## Movement and visibility

- Walk radius as a share of the screen height or a factor on the original – grows with the resolution although the world is drawn 1:1.
- Keeping a held run going after the button is released – the human finds stopping right.
- Measuring the walk circle from the hero instead of the screen center – he is off center only at small levels' edges, Shift scrolling or screen shake; not worth a hook unless it shows up in play.
- Scaling the light library's "Player …" lights for the hero's light circle – the circle never reads them; its radii are constants in code (`docs/re/lighting.md`).
- Light circle scaled by the screen width (×3.2 at 2560×1440) – too large next to the height scaling (human, 2026-11-01).
- Searching for a screen-size constant (400/512/640/800 px) behind the vanishing persons – the cut-off is the hero's sight stat (`docs/re/visibility.md`).
- The game's own `line of sight` switch (settings `+0x2C` = 0) as the visibility fix – shows persons through walls; scaling the hero's range keeps the rule.
- Shroud reveal with one scaled size for the game's own method (`[Sight] RevealHeight=round`) as default – its octagon reaches as far up and down as sideways, past the top and bottom edge of a wide screen; the human chose `aspect` (T1.51-W). Raising the hero's sight for his whole update instead of the reveal call – the same update fires his "near" story events, so it would change gameplay.
- `[Sight] AimLead=full` as the default for every archer – enemy skeletons then lead perfectly at a walking hero too (T1.47-W); the lead and speed went to the hero alone, by Elven Sight.
- Faster arrows above twice the game's speed – the collision checks only the 2 × 2 cells around an arrow per tick, so it could pass a target.
- A `[Sight] SkillText` switch of its own – the text belongs to `AimLead`/`ArrowSpeed=skill` (the human).
- Replacing Elven Sight's text only when `skills.txt` is read – loading a save writes every skill's texts back from the save (`docs/re/skills.md`).
- Blaming the mod's light circle scaling for the circle going out at north walls – it happens with `LightCircle=original` and without the mod at 2560×1440 (`docs/re/lighting.md`).
- Looking for the north-wall fault in the light's wall boxes – a memory probe at the wall showed every box far from the hero and no ray blocked; the floor's level was the cause (`docs/re/lighting.md`).
- Ranger sight lessening the day/night cut on hard-to-see targets – the flag behind the cut is the sneaking Survivor; no monster carries it (`docs/re/visibility.md`).
- Scaling Ranger sight's tiles with the screen – the extra tiles lie beyond the screen's edge, where nothing is shown; they would only lengthen the bow, which is Elven Sight's job.
- A switch for enemies seeing a sneaking hero with the larger sight (`[Sight] Sneak=screen`) – it would change the game's feel too much (the human); `Combat=original` remains for the whole enemy sight.
- Rounding the light circle's real growth (1/14 per step) for Ranger sight's text – the sums read 7, 14, 21, 29, 36, a step of 8; the text shows 7 per step instead (the human).

## Fonts and text

- Bundling a free font that only roughly matches (Noto Sans, Alegreya SC, Cormorant SC, Alegreya Sans SC) – too far from the original look (rule 12).
- Mixed menu faces (roman capitals with uncial A, E, H, M, W) and Celtica, Cormorant Unicase, Montaga, Junge and others for the menu – none convinced the human more than Uncial Antiqua.
- Lombardic (Marty Snyder, probable menu source face) – shareware with a per-user fee, no permission to change it (umlauts, accents), author not reachable, no digits; our only copy comes from Larian's fansite kit (rule 1).
- Vinque (probable diary source face) – Typodermic's free license excludes games and software that include the font.
- Upscaled or smoothed original glyphs (Scale2x, xBRZ, MMPX, distance field, auto-trace) – good only up to about 2×, keep Larian's pixels.
- Making Uncial Antiqua thinner by eroding its outline – breaks its hairlines (the E's bars vanish at ¼ px); its weight-400 cut looked worse than 600.
- A fixed gloss edge (light top, dark bottom) – the original's shine is a rounding across the strokes plus texture, measured.
- Squeezing the book face's ascenders and descenders into the 12 px pitch, or setting it smaller – the human preferred Fondamento at full size; the fix is a wider pitch.
- Matching a face on its capital H alone where the H differs from the other capitals (Almendra SC, Uncial Antiqua) – the letters came out lower and smaller; median over A–Z.
- `TopFit=squeeze` as default – Uncial Antiqua's Ü dots almost vanish, d/h/k/l look stunted; `shrink` would need GDI height 14 instead of 46 for the menu.
- Finding accents by an empty row above the letter – Uncial Antiqua's Ü dots sit between the U's arms; separate connected parts instead.
- Painting the own option arrows with the menu letters' shine and texture – too light and blotchy next to the smooth originals.
- Swapping a shortened label's text pointer for an own string – the game frees the text table with its own allocator on a reload; the label is shortened in place.
- Styled game text through the GDI path (per-family `CreateFontIndirectA`, or answering `GetGlyphOutlineA` with own coverage) – the game maps coverage through a two-color ramp, so no color profile, rim, gloss or texture.
- Soft glyph edges by per-pixel alpha – the game's sprite format has none (0 = transparent, otherwise opaque); edges are blended into the family's background tone in advance.
- Passing the bitmap fonts' 8-bit colors to the game's font descriptor unchanged – the game rounds down to 565, one step darker (`docs/re/glyph-layout.md`, Colors).
- `[Fonts] Spacing=gap` as default – still left "2." and the foot in "Li" covered (the game's overlap test misses the bottom row).
- Setting `use8bitfont 0` in `config.lcl` by `Install-`/`Uninstall-DdMod` – changes a game file and needs restore logic.
- Only explaining `use8bitfont 0` in the README – a manual step for every user.
- GDI rasterizing (`GetGlyphOutline` with synthetic bold) for the bundled faces – Wine emboldens weight 600 differently (T1.24-D).
- stb_truetype for Tahoma, or FreeType only to hint Tahoma – stb cannot hint; FreeType is a large dependency for one system face.
- stb_truetype at its own exact-area coverage and fractional size – 3–29 % shape difference to GDI; whole-ppem outlines and 8×8 point sampling bring it to 0.6–2.8 %.
- Ultimate ASI Loader 10.0.5 for v0.02 – Windows Defender flags its `dinput8.dll` (the official file, SHA-256 = GitHub digest) as `Trojan:Win32/Posilod.CB!cl` (a cloud heuristic) and removes it from the game folder, so the mod would not load for most Windows players; 9.7.4 is not flagged and stays. A newer loader comes in once Defender passes it – the release script scans every file of the zip (the human, 2026-11-29).
- Repeating GDI's `GGO_METRICS` box from the inked mask, the rounded curve extremes or a monochrome raster – only the box of all outline points (26.6, then rounded) matches.
- Repeating GDI's defect for glyphs above the ascent (a pixel lower, bottom row cut off) to keep the menu at 7 px – the human prefers the whole D at 8 px.
- Tahoma Bold as dialog/overlay face – not shippable, Wine's look-alike is thinner and wider (T1.26-D); a Proton-only default would mean two looks (rule 13).
- Checking a font chain entry by asking GDI which face it selects – GDI picks an installed font of the same name even when the file does not hold it; the file's `name` table decides.

## Config

- Leaving the fog choice to `config.div` alone – without a `no fog` line the game writes nothing back, so "fog off" is lost at the next start (also unmodded).

## Tools

- Banner in brown ink on parchment with a matching README – GitHub strips styles from READMEs, so the rest of the page cannot follow the parchment look.

- Coverage breakpoints from process start together with `RivellonRenewed.asi` – the mod's scans and MinHook read the patched entry bytes; `defer-window` starts at the game window.
- Mapping exception funclets to their parent through the unwind tables – Ghidra keeps no usable chain; the handler stub after a function's funclets is referenced by the parent's prologue (forward scan).
- Enemy sight by the same fixed extra tiles as the hero's – a monster with sight 8 would end close to one with 14 (38 vs. 44 at 2560×1440); scaling by (12 + extra) / 12 keeps their ratio (human, 2026-11-01).
- Scaling only `0x435410` and the fight controllers for enemy sight – monsters pick targets from the perception list of `0x4356F0`, so the skeleton still noticed the hero late (T1.46-W).
- A Windows VM (Hyper-V) for automated game tests – too much setup; the Deck already runs them over SSH (human, 2026-12-19).
- Turning polymorphed targets back when the spell's duration is over – it would weaken the hero's own spell, 1.34 does not do it either, and the story needs lasting shapes (human, 2026-12-19; `docs/re/engine-bugs.md`).
- A hotkey that ends a hanging story scene (Larian's unused event `UnlockStory`) – skipping a scene can cost quest steps; the hanging scenes themselves are fixed instead (human, 2026-12-23).
- A story fix for the end of the game when a summoned creature kills the Demon of Lies (1.34 has one) – the fault does not exist in 1.0062A: the EXE names the hero as the killer as well, and the story refuses unnamed killers (`docs/re/story-fixes.md`).
- A fix for Lain's key to the coroner's house (a start value in `dialogs.000` differs from 1.34) – no fault: the value has no effect in 1.0062A (`docs/re/dialogs.md`).
- Weakening the arrows that Sanctuary sends back to the 5 to 25 % its text promises – it would take from the hero what the original gives him, and what the shot really does is not measured (`docs/re/skill-tables.md`).
- Banish by the target's spirit resistance instead of a die, as the text says – works either way, and it would change the spell's strength (`docs/re/skill-tables.md`).
- Frost of weapons and traps by the rule of the Freeze spell, all or nothing (`FrostResistance=1` of v0.03) – few enemies have between 1 and 30 % spirit resistance, so nearly everybody with any was immune, the bosses with 0 % not, and the frost stayed as strong as before against them.
- A graded frost rule, 1 % of resistance = 1 % shorter and the time spared as a pause – nothing changes for the bosses with 0 %, 41 % of the enemies are immune, and the strength of the frost still does nothing. Without the pause, 50 % resistance would still leave a target frozen for about 82 % of the fight at 1.7 blows a second (calculated).
- Frost of weapons as a longer stun (chance 10 to 25 %, no effect from 20 to 50 % resistance on, no safe time) – close to Larian's own rule for stun, but 48 to 60 % of the enemies could never be frozen, late in the game 86 %, and mostly the bosses would be left (calculated; `docs/re/frost.md`).
