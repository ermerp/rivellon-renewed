# Movies and their volume

The intro and the story movies (`static\*.bik`) run through Bink (`binkw32.dll` 1.5g). Size and full screen: [config-files.md](config-files.md); Alt+Tab: [exploits.md](exploits.md).

## Why movies ignore the volume (1.0062A)

- The player `0x40D1D0` opens a movie through the wrapper `0x499200`: `BinkSetSoundSystem` (DirectSound), then `BinkOpen` with the file and no flags. The program neither imports nor calls Bink's volume function, so a movie always plays as loud as its file is.
- The volume settings stand in `sound.cfg` in the game folder, eight values of 4 bytes: three integers, then effects, voices, music (numbers 0–1), a switch (the hero's comments), surroundings (0–1). The sound manager reads the file at the start (`0x547D40`); "Apply" in the sound options writes it at once (`0x5474C0`).
- The four movies have one sound track each, number 0 (read in the files' headers).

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
