# Status and equipment window: old gold, a window that closes by itself

Read in the code of 1.0062A; both faults and both fixes seen in the game on the PC, English and German (T1.130-W, T1.131-W).

## The status window shows the gold from before a payment (`GoldAfterPayment`)

- An agent's equipment object (agent `+0x23C`) holds the number of its inventory (`+0x00`), the pool the inventory lies in (`+0x04`) and the **sum of its gold** (`+0x08`). The status window (`0x52C620`) reads that sum, it never counts itself. The trade window showed the right gold in the game also without the fix.
- `0x41C380` (method of the equipment object, no arguments, returns the sum) counts the gold again: all items of kind `0x305` in the inventory. Else the sum changes only when an item enters (`0x41DD70`) or leaves (`0x41CF50`).
- **Cause:** items are taken out by `0x507870` (message manager; request, number). Request: inventory, place, agent, pool, receiver's place, amount (−1 = all). For an amount smaller than the stack it writes the rest into the item and returns; the call that tells the equipment object is only on the way of a whole item. Of the callers read, only the story's "remove from inventory" passes an amount. The fee of the Merchants Guild (10,000) comes out of a stack of up to 50,000, so the sum stays as it was until gold comes or goes or a save is loaded. Seen: 138,945 instead of 128,945 in the status window until a save and load.
- The gold itself is right all the time, only the sum is old. The carried weight stays old in the same way (not corrected; the next item sets it right).
- Patch 1.34 has the same code (`0x5042A0`).
- **The mod** (`src/features/goldcount.*`): after a call with an amount it looks for the agent the inventory belongs to (agent `+0x240` inventory, `+0x244` pool) and has the game count its gold.

## The equipment window closes after a drag that caught nothing (`EquipmentClick`)

- `0x52A140` (method of the equipment window; button, held, x, y) runs when a mouse button is released over the window. Its eleven slots stand in arrays of eleven numbers: x `+0x34`, y `+0x60`, width `+0x8C`, height `+0xB8`, picture `+0xE4` (−1 = empty). `+0x18` = 1 closes the window.
- **It returns 1 if the window has used the click, else 0.** The window manager (`0x526930`) asks the windows in turn until one answers 1 and passes the answer on; the mouse handler `0x4A5520` lets the click go on into the world if nobody has used it. The release over an empty slot answers 1.
- **"Held"** comes from the mouse object: `+0x70` for the right button, 1 if it was down for 500 ms or longer (`+0x64`); it is last round's copy of `+0x6C`, because the release clears that one. So only a short right click closes the window. For the left button it is `+0x68` (down for 500 ms or moved), which the release has cleared already (`0x4A2210`) – always 0 here, however long the button was held or dragged.
- **Cause:** the right button closes the window, as in the other windows (`0x51A790`, `0x5284D0` close on the right button only). But the left button closes it too, if it is let go over an empty slot with nothing on the cursor and the release reaches the window. A drag that caught nothing is exactly that: pressed elsewhere, let go over the slot, and the window is gone (seen 3 of 3 times with the key at 0; at 1 it stayed open 3 of 3 times).
- **A plain left click on an empty slot does not close it.** The window does not use the press on an empty slot (`0x52A050` answers 0), so its group (`0x527320`) takes the press as the start of moving the window (mark `+0x14` of the group). The release then only ends the moving: `0x526930` clears the mark and never asks the window. After a press outside the window the mark is not set, and the release goes to `0x52A140`.
- Patch 1.34: the place was not found, so not compared.
- **The mod** (`src/features/equipmentclick.*`): a left button let go over an empty slot no longer leaves the mark `+0x18`; the answer stays 1, so the click goes nowhere else. The right button, the close button and putting an item into the slot are untouched.
