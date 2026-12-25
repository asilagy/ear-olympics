# Chord Detective: changes in 0.55.304 (branch claude/chord-detective-fun, from claude/intro-retime at 0.55.303)

Verified in the host simulator only (`./build.sh --host`, `tests/run_tests.sh`: all 221 checks pass). No device build was
made (it needs Docker on the Mac), so nothing here has run on an FM-1.

## Why
The owner tried 0.55.293: it worked but wasn't fun, and pinning chord by chord wasn't the idea. The game is about hearing a
progression as a whole and naming it in Roman numerals (I vi IV V), and it should be funny, not a quiz.

## What changed
- The round: hear the whole case, then pick the culprit from a lineup of 2 to 4 suspects, each a progression in Roman
  numerals on its own key (F4, G4, A4, B4); the famous ones have nicknames (THE POP ANTHEM, THE DOO-WOP, THE JAZZ ONE).
- Right: the whip, while the case plays again and its numerals fill into the slots chord by chord.
- Wrong: he arrests the innocent suspect you picked (bars, an ARRESTED stamp, an outburst), then plays your pick and the
  culprit, numerals filling in, side by side.
- His theory (every third case): he accuses one first, wrong two times in three; overrule him, or "we both got played".
- The planted light (from level 3, about one case in four): a wrong suspect's key lights while the case plays.
- Levels now set how many suspects (2, 3, then 4); the role cards, card names and absurd photos are gone.
- New and rewritten lines; the design draft and dialogue sheet are rewritten (both still drafts).

## Files
- `app/eo_chorddet.h`: numerals per role, the lineup maker, nicknames, the fun rounds' kinds; `app/eo_cd_game.h`: the
  round and screen; `tests/host/chorddet_test.c`: lineups (the culprit always there, no two suspects alike, the culprit in
  every place, mostly the same length), the trick suspect, his hit rate, plus the earlier voicing checks;
  `app/tests/cd_round.txt`, `cd_teach.txt`, `cd_levelup.txt` (rewritten) and `cd_his.txt` (new).
- `app/app.c`: only the Chord Detective test hooks changed. `app/app.h`: EO_VERSION 0.55.304.

## Size (host build at -Os, a proxy)
- About 4.1 KB of strings (152), 0.2 KB of tables, 12.1 KB of x86 code; about 0.5 KB of pool RAM. Slightly smaller than
  0.55.293. Resource region unchanged. (tools/budget.py warns that the planned art does not fit the resource region; that
  warning is about other games' planned art, not this change.)
