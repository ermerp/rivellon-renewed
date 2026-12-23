# Regions of the story

Areas on the map that raise events (`NpcEntersRegion`, `NpcLeavesRegion`) for the story rules. The mod's fix: `[Fixes] RegionTimmy`, code `src/features/regionfix.*`. The rules themselves: [story-fixes.md](story-fixes.md).

## The file

- `global\region.000`, the same in the German, English, French and Russian game; 1.34 has another one. The function `0x58ED80` (`this`, path) reads it **once, at the start of the program**. Savegames hold no regions, so a change reaches running games at once and leaves no trace in them.
- **Layout:** a line of text with NUL (`Divinity RegionsV1.0`), the kind (length, text), the number of regions. Each region: 16 bytes, name (length, text), one byte, the number of corners, and per corner x and y as `double` and 8 bytes that mean nothing in the file.

## Timmy's scene at the thieves' house

- **Fault:** `Thief_House_Main_Region` has 12 corners, two of them, (8675,30781) and (8599,30311), up the hill beside the house. A hero on the hill starts the scene there, among orcs: Timmy appears beside him instead of at the house. The scene still ran to its end in every try, so the fault is a mild one; no hang was found. 1.34 draws the area anew and leaves the hill out.
- **Change:** the game reads a temporary copy of the file without these two corners; the ten others stay. This is our own shape, taken from the place, not Larian's of 1.34: at the south-east edge the area is up to about 170 px narrower than there, so the scene starts a little closer to the house. The fault is recognized by the region's name, its 12 corners and both corners on the hill; any other file (1.34, damaged) is read as it is, with a line in the log.

## Tested (T1.88-W; key 1 also T1.89-D)

- Save 012, hero set to the places by the test tool. Key 0: the scene starts at (8610,30800), (8570,30335) and (8660,30784) on the hill. Key 1: at none of them, but as before at the house, (8350,30800) and (8300,32300), also after saving on the hill and loading.
- The other regions work: the fight at the troll bridge starts as before.
