# Scale Racer and Transpose Echo together: 0.55.317

The simulator and the real FM-1 build; not run on an FM-1.

- **Merged:** claude/scale-racer-315 and claude/transpose-echo-315 (both were 0.55.316). Scale Racer, the snail, is the eleventh
  select page (state 21, id 107); Transpose Echo, the goat, the twelfth and last (state 22, id 108). HOME goes back to each game's own page.
- **Saves:** the settings record is 60 bytes. `gx[1]` is Scale Racer's levels passed, `gx2[0]` Transpose Echo's; `gx2[1]` to `gx2[3]` are
  spare. A 56-byte record from an older build loads with everything it had. By the store's code (st_load cuts a longer record to
  what the app asks for), 0.55.315 or 0.55.314 still reads this one if you go back, without the goat's progress; not tested.
- **IN DEVELOPMENT (the owner's list):** off Pitch Please; on Chord Dogtor, Chord Detective, Tuna Tuner, Beep Sweep, Tweet Sheet, Scale Racer and
  Transpose Echo. It is a small second line in the header, under the game's name, so each game keeps both of its own lines
  (`SEL_DEV` in app.c). Pitch Please's label was its second line, so it has a new one: "She hears everything. Be nice." (draft).

## Size (FM-1 build)

| | 0.55.315 | 0.55.317 | Left |
| --- | --- | --- | --- |
| App slot, of 630,716 B | 577,676 B | 597,808 B | 32,908 B |
| Art region, of 249,824 B | 225,304 B | 234,020 B | 15,804 B |

RAM: .data and .bss 76,316 B of 98,304 B; pool 325,972 B of 344,064 B.

The app now reaches past where the slot ended before 0.55.315 (581,564 B), so this is the first version that runs code from the new room.

## Tests

All 230 simulator scripts and 10 native tests pass, and so do the region and size checks. New: intro.txt opens both games' pages, te_save.txt checks that the two
games' progress is kept side by side and that an old record keeps Scale Racer's, res_words.txt tries every page from Van's to the last
without the words.
