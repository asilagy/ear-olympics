# The intro theme, played from notes (0.55.263; the brass, the opening and the ending reworked in 0.55.264; the bass in 0.55.265, balanced in 0.55.266, the crash and the sustained chord in 0.55.267, a chorus on the brass in 0.55.268, the lead in 0.55.269, made lighter for the chip in 0.55.270, the movie fitted to it in 0.55.271)

The power-on movie's music used to be a recording: 8.9 s of 4-bit ADPCM at 8 kHz, 35,642 B in the resource region. It is now
played from notes by a small synth of its own, `app/eo_theme.h`, from a 2 KB table of notes, `app/eo_theme_data.h`. Same notes,
same timing, the same loudness as the recording, and the full 44.1 kHz instead of 8 kHz (the recording had nothing above 4 kHz).
Since 0.55.272 the recording is gone from the resource region (35,642 B freed), with its 4-bit player (`app/eo_adpcm.h`), its
generator (`app/gen_intro.py`) and the `EO_THEME_SYNTH` switch; all of them are in git at 0.55.271 if a recorded sample is ever needed.

## What plays

Astra's four-part arrangement of the V3 theme (`Ear_Olympics_Claude.txt`, the same events as `Ear_Olympics_Felucca.mid`):
258 note attacks, 144.5 BPM, a two-beat pickup, 8.301 s. Kept: every note, the volume moves of each part (CC7), the pitch bends
of the three pitched parts (thinned to 100 points; a smooth glide where the original moves in 5 ms steps), the drum notes.
Not kept: the pan on the lead (the speaker is mono) and the lead's two brightness moves (CC74, for the Felucca synth). Like the V3
preview, the music fades from 8.20 s to 8.50 s; the last chord attacks are at 7.472 s and 7.782 s.

Changed from the brief by the owner (0.55.264, in `app/gen_theme.py`):
- **The opening slide is a tom.** The lead's G#5 bent down two semitones at 0.411 s did not sound right; it is now one synth tom
  hit (key 45) with a long decay and an FM pitch drop, under the snare and crash that were already there.
- **The ending is firm on G.** The brief's last chord fell up to two semitones on all three pitched parts from 7.946 s, which
  muddied the resolution. Those 80 bends are gone: the lead's G5 now holds within 1 cent to the end (it was 181 cents flat by
  8.03 s).
- **The bass is a 16th-note pattern** (0.55.265), from the owner's listening to the original: the brief's bass is longer,
  syncopated notes. Now, from the first downbeat (0.831 s) to 3.844 s, a deep pulse on every 16th (55 ms long, accented on each
  quarter: velocity 112 against 76), the pitch following the brief's bass (G1, two G2s), layered with a quieter part an octave up
  that creeps up a further octave now and then (the last 16th of every second beat, and the three 16ths leading into the F). The
  F (3.948 to 5.348 s) is one held note instead of five. The held A under the climb and the two last Gs are as before. Where the
  layer creeps up is a placement by ear: in the recording the brass's chord tones sit on almost every 16th, so it cannot show it.
- **Balance (0.55.266).** The bass pulse is 2.5 dB louder and the held F and A 3 dB softer (the two last Gs where they were); the
  octave leaps (G3 and up) go fully into the bass delay, so they echo clearly, the deep notes only 40%. The brass's swell under
  the climb is exaggerated: the brief steps it down 9 dB (5.82 to 6.64 s) and back up at 6.98 s, after its held E4 and D5 have
  ended, so the swell was never heard; now it eases down 22 dB by 6.30 s and back to full by 6.90 s, the D5 rising into its
  release. Every part's level now glides over about 8 ms, so the drawn swell has no steps.
- **The crash and the sustained chord (0.55.267).** The crash had become a hiss under the whole theme (the tuner gave it a 2 s
  ring and a 1.1 kHz high-pass to fill the original's top end). The owner picked the third of three versions: a tail of about a
  second, from 5 kHz up, a metallic tone under the noise (six detuned squares at the 808's cymbal ratios) and a low-pass closing
  from 12 to 2.5 kHz as it rings. Under the climb the sustained chord (the keys' E4 and D5 over the bass's A) is brought forward:
  the brass's level there 4 dB up, the swell drawn on top, and the held A 4 dB down (about 19 dB under the chord now).
- **A chorus on the brass (0.55.268).** To fatten it: a Juno-60-style chorus pushed wide (two short delays, 1.7 to 7.3 ms, swept
  against each other by a 0.86 Hz triangle, darkened, louder than the dry), then the brass 3 dB down. The owner also liked a
  six-saw unison and a three-tap ensemble with a 6 Hz shimmer; they were left out for the chip's sake (up to 30 more
  oscillators), and the ensemble's code was taken out in 0.55.274 (it is in git at 0.55.273; the unison is the supersaw setting). The speaker is mono, so the chorus gives
  movement and thickness, not the Juno's stereo width.
- **The lead (0.55.269).** Compared with the original: our lead was a textbook saw (harmonics 2, 3, 4 at -6, -9, -12 dB against
  the fundamental), still (its level wavered 0.5 dB on a held note) and dry. The original's is hollower (-17, -11.5, -20 dB: weak
  even harmonics, between a saw and a square), beats like two detuned oscillators (1.7 dB) and sits in more space; its brightness
  is the same. The owner picked "M3" of seven versions: a square under the saw (weak evens), a second saw 9 cents up at 0.8 (the
  beating), noise FM (about 7 cents rms of smoothed noise on the pitch: breath and grit), a soft clip driven 4x (crunch; symmetric,
  so it stays hollow) and a 100 ms delay (feedback 0.3, repeats at 0.35; kept at one sample in three, 3.2 KB). The 16ths are
  104 ms apart, so the repeats land just before each next note: they thicken the line. (A vibrato was added for it, unused, and taken out in 0.55.274.)
- **Lighter for the chip (0.55.270).** On the FM-1, 0.55.269 slowed down and distorted (the owner's video): the audio could not keep
  up. Counted in instructions (valgrind, x86 -Os, a stand-in for the chip), its busiest stretch (1 to 4 s) took 97 M a second,
  nearly twice the first synth version's 51 M. Now 63 M (-35%), the whole theme 456 M (was 708 M). Without a change to the sound:
  the small maths helpers forced inline (-15%), the chorus's sweep worked out every 32 samples and glided between, the unused
  shimmer skipped, the filters and envelopes moved every 32 samples (was 16), the drums stopped once 54 dB down (was 80: a snare's
  noise ran 1.4 s after each hit, the crash 4 s). With very little change: the brass's second saw off (the chorus already
  thickens it), the bass supersaw 3 saws (was 5) and its quiet octave layer one saw, the crash's metallic tone 3 squares (was 6);
  the bass's level raised to match. Against 0.55.269 every band is within 0.7 dB. The code grew 2.7 KB (the inlining).
- **The notes packed (0.55.273).** Each note was 6 bytes (start and length as 2-byte numbers, key, velocity); now the time since
  the note before and the length are one byte each (255 then two bytes when longer), so 298 notes take 1,140 B instead of 1,788.
  The unpacking code costs about 190 B, so the theme is 456 B smaller in all. It plays back the same notes in the same order and
  the same audio, sample for sample (checked against 0.55.272's render). Making the bass 16ths by a rule while playing (instead of
  storing them) saved 230 B of data but cost as much in code, so it was left out: the pattern stays in app/gen_theme.py.
  Packing the bend and volume curves the same way would save about 0.1 KB of data and cost about as much code.
- **The movie fitted to it (0.55.271).** On the FM-1 the music then played well, but the picture and the keys' lights slowed during
  the climb. That is the cast's build-up (from 5.6 s): 12 characters drawn in three bands, and each band asked for all 12 pictures
  though the cache holds 6, so a frame unpacked 35 of them (about 20 ms on the chip, by the memory notes' estimate). Each band now
  draws only the characters it touches: 12 a frame (the least this order allows; app/tests/movie_roster.txt). The movie's cues were
  checked against the new music: the cast's build-up (5.60 s, the downbeat 5.61 s), the two stabs' lights (7.48 and 7.80 s, the
  chords 7.47 and 7.78 s) and the title already fit; the stadium wave started at 5.72 s, before the climb (5.919 s), so it now
  starts on the climb's first note and crosses the keys a key every 42 ms (was 55), its crest at the top key as the climb ends.

| Part | Sound |
|---|---|
| Lead (one note at a time) | a band-limited saw through a two-pole low-pass that starts a little brighter and settles |
| Brass (chords up to 3 notes, 6 voices) | a saw leads; a pulse under it (0.6) whose width a slow LFO moves; a second saw 7 cents up at a third of the level; a filter that blooms open on each stab and settles warm; a scoop up into each note. See "The brass" below |
| Bass (4 voices) | a supersaw: five saws spread over 24 cents; a pluck (the filter from about 4.2 kHz down to 600 Hz and the level to 55% in about 60 ms; the accents open it further); a 60 Hz high-pass; then its own delay (a dotted eighth, 0.311 s, three or four darker repeats) and a sidechain duck (a kick takes it down 6 dB, a brass stab 3 dB, in 4 ms, back over about 120 ms) |
| Kit (crash since 0.55.267: metallic, closing filter, about 1 s) | kick: a sine falling from 230 to 81 Hz with a click; snare: a 295 Hz tone and band-passed noise; hats and crash: high-passed noise (a closed hat chokes the open one); tom (the opening): a sine falling from D4 to G2, decaying over about 0.35 s, phase-modulated by a second sine at 1.5 times its pitch whose depth fades in about 80 ms (a bright "thwack" that turns round) |

Each part sends into the game's own small reverb (the three combs the ostinato uses), so the theme needs no second reverb in RAM.
A peak limiter at -5.2 dBFS keeps the moments when a stab, the snare, the kick and the bass land together from reaching -1.7 dBFS:
the music peaks at -3.1 dBFS in the simulator (the recording was about -4.9), at the recording's loudness.

## How close it is

Scored against the original V3 preview (`Ear_olympics.wav`) by `tools/theme_tune.py`:

| | Spectral match (mean dB, 13 bands over time) | Part balance (Astra's table, mean dB) |
|---|---|---|
| The first test render (Python, untuned) | 5.59 | not measured |
| 0.55.263 (all settings by the tuner) | 3.26 | 0.68 |
| 0.55.264 (the brass by ear, its level by the table) | 3.47 | 0.66 |
| 0.55.265 (the bass pattern by ear, its level by the table) | 3.77 | 0.70 |
| 0.55.266 (the owner's balance: pulse up, held notes down, the brass swell deeper) | not re-scored | 1.16 (on purpose: the held A and the dipped brass under the climb are below the table) |

The spectral match: both set to the same loudness, cut into 13 frequency bands every 10.7 ms from 0.4 s to 8.2 s, the mean
difference in dB (0 would be the same balance over time, not the same sounds). The part balance: each part rendered alone, its
loudness in the five sections of Astra's table (opening, solo, brass, sweep, ending), compared within each row. In the sweep the
lead is 8 dB over the chords and 7 dB over the bass and the drums, as the brief asks, within 1 dB. The largest balance errors
left: the lead 2 dB loud in the solo, the brass 2 dB loud in the sweep. The theme as the simulator plays it (with the game's
reverb) scores the same 3.26.

The original was made with a General MIDI sound set (FluidSynth, TimGM6mb). This matches its spectrum, balance and loudness, not
its exact sounds. A spectrum match is a measure, not a taste: the owner's ears decide.

The 0.55.265 rise is almost all in the lowest band (40 to 80 Hz): a short, pulsing bass leaves gaps the General MIDI original's
held bass fills. That is the character asked for, not a fault to tune away.

## The brass (0.55.264), against the owner's sound brief

The game does not run Felucca: the theme is played by its own synth in `app/eo_theme.h`, so the brief's ideas were mapped onto
that. What it had at 0.55.263, and its biggest problems:
- **The filter never moved.** The tuner had set the cutoff to 12.3 kHz, above the filter's ceiling (10.6 kHz), so the "bright
  attack that settles warm" did not happen: every stab was a static buzz.
- **Two saws at the same level**, 6 cents apart: the brief's warning (no oscillator leads, the beating comes and goes).
- **An organ envelope**: 4 ms attack, 96% sustain, so short and long notes sounded alike.
- **No pitch life**: every note landed exactly in tune, at once.

| Brief | Before | Now | Cost |
|---|---|---|---|
| 1. Fundamental and harmonics | two saws, a little square; high-pass 150 Hz | a saw leads (1.0), a pulse under it (0.6) puts weight on the fundamental and the odd harmonics; high-pass down to 100 Hz | none (the pulse was already computed) |
| 2. One oscillator leads; subtle detune | equal saws | the second saw at 0.35, 7 cents up | none |
| 3. Movement (PWM, LFO) | none | the pulse's width moves 0.3 to 0.7 with a 1.7 Hz LFO; each voice sits at its own point of it, so no two stabs are identical | a few operations per voice every 16 samples |
| 4. Envelopes | filter wide open; 4 ms / 96% | filter at 1.8 kHz blooms to about 5 times that in 12 ms, settles over 150 ms; 10 ms attack, 75% sustain, 60 ms release | a few operations per voice every 16 samples |
| 5. Brightness across the keys | cutoff tracking -0.15 (but the filter was open) | tracking 0.5: higher chords open the filter less than their pitch rises, so they stay round | none |
| 6. Expression, velocity | none | velocity sets how far the filter blooms (60% of it) and how wide the scoop is | none |
| 10. Pitch settling | none | each note starts 30 cents low (up to 45 on the hardest hits) and lands in about 60 ms (time constant 20 ms): a per-voice pitch envelope, new in this synth, separate from the bends and from glide | a few operations per voice every 16 samples |
| 7. Short against long notes | alike | the attack bloom and the decay to 75% make the short stabs punchy and the held ones settle | none |

Not done, and why:
- **Vibrato**: the brass notes are short stabs (most under 200 ms); a delayed vibrato would only ever reach two or three notes.
- **Glide/portamento**: the brass plays chords, not lines; the scoop gives the "performed" onset instead.
- **Saturation or chorus**: the detuned second saw already chorusing; a saturator would need re-balancing on the device, where
  the small speaker decides. Easy to add later if the device sound is too clean.
- **Legato behaviour**: no brass notes in the cue overlap at the same pitch, so every note re-triggers (scoop and bloom).

The sound settings were chosen by ear from the brief, not by the tuner (it had opened the filter fully to match the General MIDI
brass's spectrum); only the brass's level was set by the balance table. Changing them: `brass.*` on `tools/theme_render.c`'s
command line (pw, pwm, pwr, detl, fatt, fvel, pe, ped, pvel are new), then the row in `th_part`.

## Cost

| | |
|---|---|
| Resource region | 35,642 B freed (the recording removed in 0.55.272): the payload is 108,084 B of 282,592 B, and tools/budget.py's whole plan now fits (270,184 B) |
| App slot | 11,406 B (0.55.274: the unused vibrato and three-tap ensemble code taken out, -302 B; 11,708 B at 0.55.273, 12,164 B before): the synth's code about 9.3 KB, the notes packed in 1,140 B (were 1,788), the curves 440 B, its settings and small tables about 0.9 KB (x86 -Os, measured with the theme playing; the device build prints the real size) |
| Big-buffer pool | 12,856 B, set aside for good (not only while it plays): 4,800 B the bass delay's line, 3,200 B the lead delay's, 2,048 B the brass chorus's |
| CPU | counted in instructions (x86): the busiest second 63 M (0.55.270; 97 M at 0.55.269, 51 M at 0.55.263); on the FM-1 not measured: 0.55.269 overloaded it |

## Changing it

- New notes: `python3 app/gen_theme.py Ear_Olympics_Claude.txt` (the brief is not in the repo; keep a copy), commit
  `app/eo_theme_data.h`, run `tests/run_tests.sh`.
- Listening: `cc -O2 -o theme_render tools/theme_render.c -lm && ./theme_render theme.wav` writes what the game plays (before the
  master level). Settings can be tried on the command line: `./theme_render t.wav brass.fc=4000 kit.hgain=0.1`.
- Re-tuning: `python3 tools/theme_tune.py Ear_olympics.wav 6` searches from the settings in `app/eo_theme.h` and writes the best
  to `theme_best.json`; copy them into `th_part`, `th_kit`, `th_out` by hand.
- The simulator writes the music as it plays it: `app/build/host/theme.wav` after `tests/run_tests.sh`.

## Tests

| What | Where |
|---|---|
| The bass: 30 sixteenths from 0.831 s, accented on each quarter, short, each with a layer one or two octaves up (two only now and then); one F held 3.948 to 5.348 s; the delay a dotted eighth; a kick ducks it at once and it is back within 190 ms. The tom at 0.411 s and no slide; no bends from 7.90 s; each brass note scoops 30 to 45 cents up and is within 1 cent by 80 ms; the brass filter blooms and settles; 258 notes (90 drum hits with the tom, 24 bass notes), each starting on its own sample; the climb A4 G4 A4 D5 G5 A5 D6 G6 A6 A5 G5 from 5.919 s, G6 at 6.641 s, A6 at 6.745 s; the last attacks at 7.472 s and 7.782 s; every note released by 8.301 s, the bends back in the middle, silent at 8.50 s; no note cuts another short; an early stop releases everything and centres the bends; within 1 dB of the recording's loudness; the peak under -2.5 dBFS; a second play the same as the first | tests/host/theme_test.c (native) |
| The music starts with the montage, plays once, stops by itself at 8.5 s, peaks between -6 and -2 dBFS | app/tests/theme.txt (simulator) |
| Any key during the music skips to the select and the music stops | app/tests/theme_stop.txt (simulator) |
| **How it sounds through the FM-1's speaker; the CPU it takes on the chip (the REC button shows the audio load); the image size** | **only on the FM-1** |

## Still the owner's

- Sound character the numbers cannot settle: brightness, how hard the drums hit, the bass's resonance, the fade at the end.
- The brass scoop: up from below (now) or a fall down from above (`brass.pe=30`); its depth and speed.
- The bass: where the layer creeps up, the delay's time and amount (`bfx.dtime`, `bfx.dmix`), how hard the duck pumps
  (`bfx.sck`, `bfx.scb`). Dropping the delay would give back 4.8 KB of pool.
