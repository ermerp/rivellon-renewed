# Sound: how the game plays music and voices (a crackle, cause not found)

Heard twice on Windows: when the trade window opened for the first time and when the hero entered a cellar; not at later trade windows. FMOD itself (`fmod.dll`) is not analyzed, so what follows is how the game uses it. None of it is proven to be the cause, and the mod changes nothing here.

- **Start** (`0x54A380`): output DirectSound, mixing at 22,050 Hz, no buffer size set (FMOD's default).
- **Music** is a list of streams, each with its own volume that moves to a wanted one over time (`0x550900`, once per round of the main loop). `0x550A20` starts a stream and sets its volume **right after** it plays, instead of starting it silent or paused. Voices (`0x54AA90`) do the same.
- **Regions:** `0x4A6880` compares the hero's place with the music regions (`0x58D690`) and, if reverb is on, with the reverb regions (`0x58D620`). Entering and leaving a reverb region sets FMOD's reverb at once (`0x54BF60`, `0x54BA00`).
- Streams and sounds are ended without fading in several places (`0x54AA00`, `0x5508B0`, `0x54F510`, `0x550DA0`, `0x5510C0`).
