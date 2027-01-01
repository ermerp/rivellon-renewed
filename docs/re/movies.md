# Movies: picture and volume

The intro and the story movies (`static\*.bik`) run through Bink (`binkw32.dll` 1.5g). The mode switch to 640×480: [config-files.md](config-files.md); Alt+Tab: [exploits.md](exploits.md).

## The movies (1.0062A)

Four files, the same in every edition we have, all 640×480 with 25 frames per second:

| File | Length | When | Can be skipped |
|---|---|---|---|
| `larian.bik` | 8 s | every start (settings `+0xCC`, `startup logo`) | yes |
| `kz.bik` | 104 s | intro: first start, "Play intro" in the menu, story movie 0 | yes |
| `scene1.bik` | 91 s | story movie 1 | no |
| `scene2.bik` | 80 s | story movie 2 | no |

- The story starts a movie by writing its number to `0x6496CC` (story call at `0x512F6B`, also `0x47D458`); the main loop reads it at `0x40DF93`, plays the movie and sets it back to −1.
- `static\cdv.bik` (start), `exitgerman.bik` and `exitenglish.bik` with three slides (`0x47B620`, player `0x40D680`) are named in the program, but no edition has the files.

## How a frame reaches the screen

- The player makes an object of 16 bytes: Bink's handle, two buffers, and a mark (1) that says "draw directly". Once per frame `0x499380` (`__thiscall`; frame width and height, 8 bytes of arguments) lets Bink decode, locks the back buffer through the renderer's frame object `[0x746A5C]` and calls the import `BinkCopyToBuffer` with that memory, the pitch, the place of the movie in the middle and the pixel format (9 = 555, 10 = 565, plus the bit for the whole frame). Bink's result "skipped" keeps the player from presenting the frame.
- With the mark at 0 the frame would go through a buffer and a sprite; nothing sets it.

## Full screen (`src/features/moviescreen.*`, `[Display] FullScreenMovies`)

- The import of `BinkCopyToBuffer` leads to the mod. Bink writes the frame into the mod's buffer in 32 bits; the mod enlarges it (bicubic, own code, SSE2), dithers it to the back buffer's 16 bits and writes the whole frame with black borders. It locks through the same object as the overlay (counted lock), so size and format are the real ones.
- A hook on the player passes 0 for "may switch the mode": without the mod the game does so for every movie except those at the start ([config-files.md](config-files.md)). It also hides the status line meanwhile.
- If the mod cannot draw into the frame (another renderer than `slash1.dll`, a back buffer in an unknown format), the player gets its own arguments: switch and picture as in the original. Asked anew at the start of each movie, without a lock.
- If a single frame cannot be locked, Bink draws it as the game asked. Without an address to write to (the game could not lock either) the mod reports the frame as skipped and does not call Bink.
- A movie file of another size works too, also a larger one than the screen (it is averaged down).
- **Tested** (T1.174-D, Steam Deck, 1280×800): 3.6 ms per frame, 6.4 ms at most, of 40 ms; `scene1` took 90.5 s for its 90.6 s, no frame lost.

## Russian edition 1.0061 (static reading, not tried in the game)

- The player is at `0x4025B0`, another compile of the same function: `__cdecl`, the same four arguments (movie file, "may switch", "switch back afterwards", "cannot be skipped"), the same conditions for the switch to 640×480, called at the same places. The frame function is `0x492E00`; it uses the renderer's object and Bink in the same way and reports a skipped frame like the one of 1.0062A.
- The flag "a movie is playing" is the dword `0x749010`: set at `0x402787`, cleared at `0x402934` at the end, by a click (`0x4021A3`, unless `0x749024` says "cannot be skipped") and at the return to the window (`0x401DC9`).
- The mod finds both by signatures of their own, used only with this program (`kMoviePlayerPattern1061`, `kMovieBeginsPattern1061`). Each occurs once in 1.0061 and never in 1.0062A (Steam, GOG), and the other way round (unit test `MovieSignatures`). `slash1.dll` is the same file in both.
- `MovieAltTab` stays without effect there: the window procedure is not found.

## Why movies ignore the volume (1.0062A)

- The player `0x40D1D0` opens a movie through the wrapper `0x499200`: `BinkSetSoundSystem` (DirectSound), then `BinkOpen` with the file and no flags. The program neither imports nor calls Bink's volume function, so a movie always plays as loud as its file is.
- The volume settings stand in `sound.cfg` in the game folder, eight values of 4 bytes: three integers, then effects, voices, music (numbers 0–1), a switch (the hero's comments), surroundings (0–1). The sound manager reads the file at the start (`0x547D40`); "Apply" in the sound options writes it at once (`0x5474C0`).
- Each movie has one sound track, number 0 (read in the files' headers).

## The mod's way (`src/features/movievolume.*`, `[Fixes] MovieVolume`)

- The import of `BinkOpen` in the program's import table leads to the mod. It lets Bink open the movie, reads `sound.cfg` and calls Bink's exported `BinkSetVolume` (movie, track, volume; 32768 = as in the file). No address of the game is needed.
- **Which slider:** the loudest of the four. A movie has speech, music and effects in one track, so no single slider fits; with only the music turned off, the speech must still be heard. Silent only with all four at 0. With the game's default settings (loudest 90 %) a movie is hardly softer than before.
- No `sound.cfg` or one with other content: full volume, as in the original.

## Tested

Steam Deck (T1.82-D): the intro started from the main menu, the sound output recorded and 20 seconds of it compared with the movie's own track (correlation 0.99 and more):

| `MovieVolume` | Sliders | Loudness |
|---|---|---|
| 0 | all 25 | 100 % |
| 1 | all 25 | 24 % |
| 1 | effects 25, voices 50, others 0 | 49 % |
| 1 | all 100 | 100 % |
| 1 | all 0 | silent |
| 1 | music set to 30 in the game's options, others 25 | 30 %, without a restart |

Windows (T1.83-W, 2560×1440): the same passage of the intro, mean level of the system's output meter over 9 seconds; the sliders were changed in `sound.cfg` between two movies of one session:

| `MovieVolume` | Sliders | Log | Level |
|---|---|---|---|
| 0 | all 25 | – | 0.206 |
| 1 | all 100 | 100 % | 0.205 |
| 1 | default (90/50/40/65) | 89 % | 0.190 |
| 1 | effects 25, voices 50, others 0 | 50 % | 0.101 |
| 1 | all 25 | 25 % | 0.051 |
| 1 | all 0 | 0 % | silent |

English game; the German one with 100 % and 25 % only, same levels.

Not tested: the story movies `scene1`, `scene2` and `larian` by ear (same way through the program; for `larian` the log shows the volume).
