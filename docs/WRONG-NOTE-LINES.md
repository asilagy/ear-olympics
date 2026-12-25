# Wrong Note: the hedgehog's dialogue sheet (DRAFT, 0.55.289)

**Read me.** Every line the hedgehog says in Wrong Note, as it is in `app/eo_wn_game.h`. Status: all lines are drafts
for review. Lines marked *approved* are the drafts the owner liked in chat on 25 Dec; lines marked *new* were written
for the build (mostly instructions the game needs) and have not been reviewed. `#` is filled in with the position or the
level. Where several lines share a slot, one is picked at random, never the same one twice running.

Voice: a by-the-books accountant writing a stiff business email. Flat, polite, procedural. The slips are the only
places where anything real leaks through, and he files each one away at once.

## Title and visits

| ID | When | Line | Status |
|---|---|---|---|
| WN-001 | First visit this power-on | Hello. I'll be inspecting today. Please hold all questions until the end of the melody. | approved |
| WN-002 | Second visit | You came back. Noted. | approved |
| WN-003 | Second visit (alternate) | Did you have a nice weekend. I reorganized my folders. | approved |
| WN-004 | Third visit on | You came back. I wasn't keeping track. Visit #. | approved (was "Day 4": the FM-1 has no calendar, so visits are counted) |

## A round

| ID | When | Line | Status |
|---|---|---|---|
| WN-010 | A round starts | Hope this finds you well. Please see the attached melody. | approved |
| WN-011 | A round starts | Per procedure, I will play it twice. This is the standard number. | approved |
| WN-012 | A round starts | Gentle reminder: one note has been changed. | approved |
| WN-013 | PLAY replays it | Just circling back on the melody. | approved |
| WN-014 | The plays are over: your turn | Which position has changed. Please press its number. | new |
| WN-015 | Right position on a name level | Position # is correct. Please play the note it became. | new |
| WN-016 | Before level 10 (the root moves) | Note: the root will move between the two plays. A note is only wrong relative to the root. | new |

## Right answer

| ID | Line | Status |
|---|---|---|
| WN-020 | Position #. Correct. I'll make a note of it. | approved |
| WN-021 | That is accurate. Filed. | approved |
| WN-022 | Good. That matches my records. | approved |
| WN-023 | Thank you for your prompt response. Position # is correct. | approved |
| WN-024 | Confirmed. I have updated the records accordingly. | approved |

## Wrong answer (both versions play again)

| ID | When | Line | Status |
|---|---|---|---|
| WN-030 | Wrong position | That is not the position. Here are both versions, for your reference. | approved |
| WN-031 | Wrong position or note | Incorrect. It happens. I have it in a spreadsheet. | approved |
| WN-032 | Wrong position | Per my last melody, that is not the position. | approved |
| WN-033 | Wrong position | Please find both versions below for your reference. | approved |
| WN-034 | Wrong position or note | Apologies for any confusion. Please advise. | approved |
| WN-035 | Wrong note on a name question | That is not the note. Here are both versions, for your reference. | new (WN-030 reworded) |

## Level passed

| ID | Line | Status |
|---|---|---|
| WN-040 | You have advanced one level. Paperwork to follow. | approved |
| WN-041 | Congratulations. There is no cake. Cake was not approved. | approved |
| WN-042 | Pleased to inform you of your promotion to level #. | approved |
| WN-043 | Please review the updated terms. Best regards. | approved |
| WN-044 | All twelve levels are complete. Thank you for your time. *Then "Sincerely," and a blank line with a blinking cursor where his name should be.* | approved idea, new wording |

## The slips (in place of a right-answer line, about one in five, never within three rounds of the last)

Faint, levels 3 to 6 (breadcrumbs):

| ID | Line | Status |
|---|---|---|
| WN-050 | Weather's been fine. I eat lunch at my desk. Next melody. | approved |
| WN-051 | It's my birthday. Not relevant to the melody. Proceeding. | approved |
| WN-052 | Thanks for stopping by. Most people don't. Kind regards. | approved |
| WN-053 | I updated my name tag. In case anyone looks. They won't. Proceeding. | approved |

More, levels 7 to 9 (needs):

| ID | Line | Status |
|---|---|---|
| WN-060 | Nobody asked how my week was. Which is fine. It's not a meeting item. | approved |
| WN-061 | I've been very busy lately. With my game. Only with my game. | approved |
| WN-062 | The cat gets an audience. I get a clipboard. Both are acceptable. | approved |
| WN-063 | Out of office: never. No one would notice. | approved |
| WN-064 | Please don't hesitate to reach out. Anyone. At all. | approved |

Most, levels 10 to 12 (the tell):

| ID | Line | Status |
|---|---|---|
| WN-070 | Players reached my game 212 times this month. The cat's: 4,000. I'm not counting. I'm an inspector. | approved |
| WN-071 | You can call me by my name. You don't know it. That's fine. Nobody does. | approved |
| WN-072 | Position #. Correct. Nobody usually gets that far. Into my game, I mean. | approved |
| WN-073 | Inspection complete. Inspection of the melody. Not of me. | approved |
| WN-074 | It's fine. It's fine. It's a good game, I think. Next. | approved |
| WN-075 | Did you notice the wrong note? Please confirm receipt. | approved (held for late Act 2: it doubles as a confession) |

## Not used yet

- "Did you notice the note was wrong. People notice when something's wrong." (approved): kept back for the late Act 2
  story beat, so it lands as the tell rather than as a random slip.
- "Please hold all questions until the end of the melody." could also be his reply to a key pressed during the plays.
