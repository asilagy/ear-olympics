# Bigger captions in the cutscenes: 0.55.334 (branch claude/cutscenes)

On a real FM-1 the captions of scenes 2 to 6 were too small to read easily. They were the videos' 11-pixel DejaVu Sans Bold; now they are the games' own Barlow Semi Condensed at 19 pixels (Van's dialogue size), narrower, so far larger letters fit the same bar.

- A card is shown in the largest of three sizes (19, 17, 15) that its longest line fits (`cs_words`).
- `tools/gen_cutscenes.py` breaks a long line in two, at a breath or the end of a sentence where there is one. A card that would need the smallest size becomes two, one after the other, when there is at least half a second to read the first. It stops if a line fits no size.
- Two cards stay at 15 pixels, still larger than before: the goat's "That would be one more rep for me!" (scene 4) and SpeakHer's "Please welcome our host" (scene 6). Their two lines come too close together to split.
- The words and the moment each letter comes are the same (after a line is broken, within a letter). The locked videos are untouched. The prologue is unchanged.

## Checked, on a computer

- All 119 cards looked at with every letter shown. 357 pictures, three a shot: identical to 0.55.333 above the captions' bar.
- app/tests/cutscenes.txt also checks the size of three cards. All the other simulator scripts, and the resource region's tests.

## Room

See docs/RESOURCE-REGION.md: 540 B left for code, 644 B for art and words. The next thing that adds either must first make room.

## Not checked: only an FM-1 can

- How the captions read on its screen.
