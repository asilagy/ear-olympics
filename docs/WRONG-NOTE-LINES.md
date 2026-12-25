# Wrong Note: the hedgehog's dialogue sheet (DRAFT, 0.55.298)

**Read me.** Every line the hedgehog says in Wrong Note, as it is in `app/eo_wn_game.h`. Status: all lines are drafts
for review. Lines marked *approved* are the drafts the owner liked in chat on 25 Dec; lines marked *new* were written
for the build (mostly instructions the game needs) and have not been reviewed. `#` is filled in with the position or the
level. Where several lines share a slot, one is picked at random, never the same one twice running.

Voice: a by-the-books accountant writing a stiff business email. Flat, polite, procedural, and not quite sure of himself
(owner, 25 Dec): some people say he's boring, he says he's consistent. He is trying. His delivery and his face never change.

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
| WN-012 | A round with one wrong note starts | Gentle reminder: one note has been changed. | approved |
| WN-013 | PLAY replays it | Just circling back on the melody. | approved |
| WN-014 | The plays are over: your turn | Which position has changed. Please press its number. | new |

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
| WN-072 | Correct. Nobody usually gets that far. Into my game, I mean. | approved, "Position #." dropped in 0.55.298 (it may be a bar, or two) |
| WN-073 | Inspection complete. Inspection of the melody. Not of me. | approved |
| WN-074 | It's fine. It's fine. It's a good game, I think. Next. | approved |
| WN-075 | Did you notice the wrong note? Please confirm receipt. | approved (held for late Act 2: it doubles as a confession) |

## The stories (0.55.292: after a right answer, in place of the usual line)

| ID | When | Shot | Line | Status |
|---|---|---|---|---|
| WN-080 | Level 1, round 1 | Holding a paperclip | I have a paperclip collection. I don't tell everyone that. | owner's idea, wording draft |
| WN-081 | Level 1, round 2 | Slow push in, a blink | There are two sizes. I'll let that sink in. | draft |
| WN-082 | Level 1, round 3 | His eyes slide away | Could you kindly stop looking at your phone. I'm almost at the good part. | owner's line, trimmed |
| WN-083 | Level 1, round 4 | Slow push in, a blink | So I open the drawer. And they're all there. | draft |
| WN-084 | Right after WN-083 | Water cooler | That was the good part. | draft |
| WN-085 | Level 1, round 5 | Desk, YES or NO | Should I start over? Were you listening? | owner's line, reordered |
| WN-086 | YES | Holding a paperclip | Very good. I'll start over. I have a paperclip collection. | draft |
| WN-087 | NO | Holding a paperclip | Understood. I'll start over. I have a paperclip collection. | draft |
| WN-090 | Level 2, round 1 | Lunch | Whenever I eat out, I always go for mild level spice. | owner's line |
| WN-091 | Level 2, round 3 | Full body | The waiter asked if I was sure. I was. | draft |
| WN-092 | Level 2, round 5 | From behind | Once they brought me medium. I finished it. I don't discuss that evening. | draft |
| WN-095 | Level 3, round 1 | Full body | My favorite color is grey. | owner's line |
| WN-096 | Level 3, round 3 | His eyes slide away | Nobody has asked which grey. But I have an answer ready. | draft |
| WN-097 | Level 3, round 5 | Desk, GREY, GREY or GREY (LIGHT) | A brief quiz. What is my favorite color? | draft |
| WN-098 | GREY | Full body | You were listening. | draft |
| WN-099 | GREY (LIGHT) | His eyes slide away | That's my second favorite. Close. | draft |
| WN-100 | Level 4, round 2 | Water cooler | About the grey. It's the middle one. | draft |
| WN-101 | Level 5, round 1 | Full body | Tuesday. The stapler was empty. I went to the supply closet. I opened the door, and | draft |
| WN-102 | Level 5, round 2 | Slow push in, a blink | there were staples. | draft |
| WN-103 | Level 5, round 4 | Clipboard close-up | I signed for one box. It was a confident signature. I've thought about it since. | draft |
| WN-104 | Level 8, round 1 | Full body | I was in an elevator with someone once. They said, "Nice day." And I said, | draft |
| WN-105 | Level 8, round 2 | Slow push in, a blink | "Yes." | draft |
| WN-106 | Level 8, round 3 | From behind | I've come up with several better answers since. | draft |

WN-101 and WN-104 stop mid-sentence. A melody plays, and he goes on as if nothing had happened.

## The introduction (0.55.298: before the first melody ever, and whenever you start level 1)

| ID | Shot | Line | Status |
|---|---|---|---|
| WN-110 | Desk | Hello. I run this game. It's called Wrong Note. | owner's idea, wording draft |
| WN-111 | Clipboard close-up | There's a right way and a wrong way to do things. I follow the steps I was given. In order. | owner's idea, wording draft |
| WN-112 | Full body | Some people say I'm boring. | owner's line |
| WN-113 | Slow push in, a blink | I say I'm consistent. | owner's line |
| WN-114 | His eyes slide away | I practiced saying that in the mirror. The mirror also seemed tired. | draft |
| WN-115 | Clipboard close-up | The cat has a theme song. I have a clipboard. It's a good clipboard. | draft |
| WN-116 | From behind | This is usually when people leave. I'll look at the wall so it isn't awkward. | draft |
| WN-117 | His eyes slide away | You're still here. Okay. Good. I didn't plan this far. | draft |
| WN-118 | Desk | I'll play a melody twice. The second time, one note is wrong. Tell me which one. | draft |

## A new level's news (0.55.298: two cards before its first melody)

| ID | Level | Shot | Line | Status |
|---|---|---|---|---|
| WN-120 | 2 | Desk | I wrote the next melodies myself. Please be honest. | draft |
| WN-121 | 2 | His eyes slide away | Not completely honest. | draft |
| WN-122 | 3 | Desk | There will be two wrong notes this time. Please find both. | draft |
| WN-123 | 3 | Full body | I know it's a lot. I believe in you. Professionally. | draft |
| WN-124 | 4 | Desk | Two notes have traded places. Please find both. | draft |
| WN-125 | 4 | Water cooler | Nobody has ever asked to trade places with me. I did check. | draft |
| WN-126 | 5 | Desk | This one is longer. It has four line items. Tell me which line item is wrong. | draft |
| WN-127 | 5 | His eyes slide away | I was told people like long songs. I was told that by a long person. | draft |
| WN-128 | 6 | Desk | Sometimes nothing will be wrong. If so, press ALL CLEAR. | draft |
| WN-129 | 6 | Slow push in, a blink | I've always wanted to press it. | draft |
| WN-130 | 7 | Desk | The notes will all be correct. But one will come early, or late. | draft |
| WN-131 | 7 | Clipboard close-up | I've been late once. 2009. I still send them a card. | draft |
| WN-132 | 8 | Desk | Eight line items. About thirty notes. One is wrong. | draft |
| WN-133 | 8 | Thriller tilt | I had to get permission for this one. I gave it to myself. I was very firm. | draft |
| WN-134 | 9 | Desk | Eight line items. Two are wrong. Please find both. | draft |
| WN-135 | 9 | Water cooler | If it gets to be too much, I'm right here. I'm always right here. | draft |
| WN-136 | 10 | Desk | Note: the root will move between the two plays. A note is only wrong relative to the root. | was WN-016 |
| WN-137 | 10 | Slow push in, a blink | I think about that more than I should. | draft |
| WN-138 | 11 | Desk | A longer melody, and the root will move. Tell me which line item is wrong. | draft |
| WN-139 | 11 | From behind | Everything can move and still be right. I find that comforting. Or I'm trying to. | draft |
| WN-140 | 12 | Desk | This is the final inspection. It has some of everything. I'll say which. | draft |
| WN-141 | 12 | Full body | I'm not nervous. This is how I stand. | draft |

## He talks before a melody (0.55.298: two cards, about every other melody, in this order)

| ID | From level | Shot | Line | Status |
|---|---|---|---|---|
| WN-150 | 2 | Desk | I've been working on my confidence. | draft |
| WN-151 | 2 | Slow push in, a blink | Is that okay? | draft |
| WN-152 | 2 | Desk | I was told to open with a joke. | draft |
| WN-153 | 2 | Clipboard close-up | I've submitted one for approval. | draft |
| WN-154 | 2 | Full body | Someone waved at me this morning. | draft |
| WN-155 | 2 | Water cooler | It was for the person behind me. I waved anyway. It felt good. | draft |
| WN-156 | 2 | Desk | I made you a name tag. It says PLAYER. | draft |
| WN-157 | 2 | His eyes slide away | I didn't want to assume we were close. | draft |
| WN-158 | 2 | Full body | I was picked last for kickball. | draft |
| WN-159 | 2 | Slow push in, a blink | There were two of us. | draft |
| WN-160 | 3 | Desk | My mother says I have a calming voice. | draft |
| WN-161 | 3 | Full body | She falls asleep when I call. So it's working. | draft |
| WN-162 | 3 | Lunch | I brought a cake for the break room. Vanilla. | draft |
| WN-163 | 3 | Water cooler | There's quite a lot left. If you'd like some. | draft |
| WN-164 | 3 | Water cooler | I went to a party once. I stood by the coats. | draft |
| WN-165 | 3 | Full body | I know a lot about coats now. | draft |
| WN-166 | 3 | Clipboard close-up | I took a personality test. | draft |
| WN-167 | 3 | His eyes slide away | It came back blank. They said that can happen. | draft |
| WN-168 | 4 | Full body | People say I should loosen up. So I undid a button. | draft |
| WN-169 | 4 | His eyes slide away | It's on the inside. | draft |
| WN-170 | 4 | Desk | You're doing well. I'm very excited for you. | draft |
| WN-171 | 4 | Slow push in, a blink | This is what that looks like. | draft |
| WN-172 | 5 | Desk | I saved you a seat. | draft |
| WN-173 | 5 | Water cooler | There's only ever been one seat. But I saved it. | draft |
| WN-174 | 6 | Full body | The cat asked me my name yesterday. | draft |
| WN-175 | 6 | From behind | I said it. The cat said, "Sorry, who?" | draft |
| WN-176 | 7 | Desk | You could be playing any of the other games right now. | draft |
| WN-177 | 7 | From behind | I'm not going to make it weird. Thank you. | draft |
| WN-178 | 8 | Desk | I rehearsed this next part in the car. | draft |
| WN-179 | 8 | Thriller tilt | "Here is the melody." That was the part. | draft |

## Finding it (0.55.298)

| ID | When | Line | Status |
|---|---|---|---|
| WN-190 | Your turn, level 3 | Two notes have changed. Please press both numbers. | draft |
| WN-191 | Your turn, level 4 | Two notes traded places. Please press both numbers. | draft |
| WN-192 | Your turn, level 7 | Which note came early or late. Please press its number. | draft |
| WN-193 | Your turn, levels 5, 8, 11 | Which line item has the discrepancy. Please press its number. | draft |
| WN-194 | Your turn, level 9 | Two line items have a discrepancy. Please press both numbers. | draft |
| WN-195 | Your turn, level 6 | Please press the line item. Or ALL CLEAR, if everything is in order. | draft |
| WN-196 | The first of two found | Correct. That is one. There is another. | draft |
| WN-197 | Right, a bar | Confirmed. There is a discrepancy in line item #. | draft |
| WN-198 | Right, a bar | Line item #. Correct. You read the whole thing. People skim. | draft |
| WN-199 | Right, both found | Both correct. I'll make two notes of it. | draft |
| WN-200 | Right, both found | Both of them. That matches my records. | draft |
| WN-201 | Right, both found | Correct, twice. I only prepared one congratulations. | draft |
| WN-202 | Right, the timing | Note #. It was off by an eighth. I felt it too. | draft |
| WN-203 | Right, the timing | Correct. Note # was not on time. I've asked it for a reason. | draft |
| WN-204 | Right, ALL CLEAR | Nothing was wrong. This is the best day I've had in some time. | draft |
| WN-205 | Right, ALL CLEAR | All clear. I'm going to sit with that for a moment. | draft |
| WN-206 | Wrong, a bar | That line item is in order. This is the one that isn't. | draft |
| WN-207 | Wrong: nothing had changed | Nothing was wrong there. Here it is twice. I also look for problems when it's going well. | draft |
| WN-208 | Wrong: ALL CLEAR, but it was not | It was not all clear. It rarely is. | draft |
| WN-209 | Level 12, while it plays | Two notes will be wrong. | draft |
| WN-210 | Level 12, while it plays | Two notes will trade places. | draft |
| WN-211 | Level 12, while it plays | One line item is wrong. Or none. | draft |
| WN-212 | Level 12, while it plays | One note will come early, or late. | draft |
| WN-213 | Level 12, while it plays | Two line items will be wrong. | draft |
| WN-214 | Level 12, while it plays | The root will move. One note will be wrong. | draft |
| WN-215 | Level 12, while it plays | The root will move. One line item will be wrong. | draft |

## Not used yet

- "Did you notice the note was wrong. People notice when something's wrong." (approved): kept back for the late Act 2
  story beat, so it lands as the tell rather than as a random slip.
- "Please hold all questions until the end of the melody." could also be his reply to a key pressed during the plays.
