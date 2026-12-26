/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Ear Olympics (0.0.3): two games on one shell, kept apart on purpose.
 *   SIMON    follow the lights. A sequence plays, lit as it sounds; you play it back; each round adds a note; a
 *            wrong note ends the game. No root note: nothing to establish. (eo_simon.h)
 *   COPYCAT  ear training. The root sounds alone (ROOT, its key lit), then a melody plays over it, not lit (only level
 *            1 lights it); you play the melody back. The root is a foundation, not a note of the melody: it is a soft
 *            drone that keeps sounding under the melody (and, at the lower levels, your turn). (eo_copycat.h)
 *   PRESETS picks the game, KNOB 1 its level, SELECT Copycat's root (C4 .. G4: the speaker is small, so the notes stay
 *   at C4 and above). PLAY starts; HOME stops; SAVE keeps the settings (a new best is also kept after a round).
 *   The key LEDs at three levels: Copycat's root mid (bright while it is introduced), the level's other notes dim,
 *   the sounding or held key bright.
 * Part of the unity build (device/unity.c, host/plat_host.c), after the platform: gfx.c and announce.c are in
 * scope. Names added here start eo_: the platform's chip code (bsp/chip/) has plain names of its own (a variable
 * called rng once stopped the device build). */
#include "fastmath.h"
#include "eo_music.h"
#include "eo_copycat.h"
#include "eo_simon.h"
#include "eo_cat.h"
#include "eo_dogtor.h"
#include "text/eo_interval.h"             /* Name That Interval (Van): the intervals, the levels, his lines */
#include "eo_theme.h"               /* the intro music, played from notes by its own small synth (the 4-bit recording it replaced is
                                       gone since 0.55.272: in git before that, with its ADPCM player and app/gen_intro.py) */
#include "eo_thlevel_data.h"        /* the figures of the Ear Olympics theme level, cut from the intro's own notes (tools/gen_thlevel.py) */
#include "eo_res.h"                 /* the cast, the title art and Dogtor: in the resource region (app/res/eo_*.h) */

enum { GAME_SIMON, GAME_COPYCAT, GAME_DOGTOR, GAMES };
static const char *const eo_game_name[GAMES] = {"SIMONE SAYS", "COPYCAT", "CHORD DOGTOR"};
static const uint8_t eo_levels[GAMES] = {SIMON_LEVELS, COPYCAT_LEVELS, DOGTOR_LEVELS};

#define SET_MAGIC 0x374C4F45u            /* "EOL7": the settings record; another magic loads defaults */
#define EO_CELEBRATE_MS 3200u               /* the level-up celebration, before the GOOD JOB card */
#define EO_UNLOCK 3u                     /* you may play this many levels above the highest you have completed */
#define EO_ROUNDS_UP 10u                 /* rounds played right to graduate a level (Simon: a sequence this long) */
typedef struct {
    uint32_t magic;
    uint8_t game;                        /* GAME_SIMON or GAME_COPYCAT */
    uint8_t root;                        /* Copycat's root key: ROOT_MIN .. ROOT_MAX (key 0 is F3) */
    uint8_t level[GAMES];                /* each game's level, from 1 */
    uint8_t prog[GAMES];                 /* Copycat: melodies played right at this level, toward the level's rounds */
    uint8_t top[GAMES];                  /* the highest level completed (10 rounds right): levels up to top + 3 are open */
    uint8_t voice;                       /* the melody voice: V_MEOW ... */
    uint8_t speed;                       /* playback speed in steps of 5%: 5..40 is 25% to 200% (20 is normal) */
    uint8_t mode;                        /* 0 challenge, 1 practice */
    uint8_t pad;
    uint16_t best[GAMES];                /* Simon: the longest sequence; Copycat: the longest streak */
    uint8_t van_gap[2];                  /* (the old record's padding: its bytes are whatever they were; Van's fields start after it) */
    uint8_t van_lvl;                     /* Name That Interval (Van): the level, from 1 */
    uint8_t van_prog;                    /* intervals named right at this level */
    uint8_t van_top;                     /* the highest level completed */
    uint8_t van_seen;                    /* bit 0: Van has introduced himself; bit 1: the TV hum has played; bit 2: 10ish has been started once */
    uint16_t van_joke;                   /* bit n: the joke answer for the n-semitone interval has been shown */
    uint16_t van_named;                  /* bit n: Van has told you the real name of the n-semitone interval (on the bigger/smaller levels), so it is never a name you meet cold */
    uint16_t van_right;                  /* bit n: you have answered the n-semitone interval right, first try, as a named question: a Play question may ask for it now */
    uint16_t van_played;                 /* bit n: you have played the n-semitone interval right in a Play question (the first tier is done for it); bit 3 of van_seen: the first-ever set-up has been told */
    uint16_t van_t0;                     /* the Play tiers: bit n is bit 0 of the count of Play questions found right for the n-semitone interval (0 to 3: tier 1, then 2, then 3) */
    uint16_t van_t1;                     /* bit n is bit 1 of that count */
    uint8_t van_hr;                      /* hard mode (the 9ths, 11ths and 13ths: bit 0 to 5 for 13, 14, 17, 18, 20, 21 semitones): answered right first try, as van_right */
    uint8_t van_hp;                      /* ... played right in a Play question, as van_played */
    uint8_t van_ht0;                     /* ... the Play tier counts, as van_t0 and van_t1 */
    uint8_t van_ht1;
    uint8_t van_win;                     /* bit 0: the game is won (the last fixed level done); bit 1: the hard mode has been explained; bit 2: the "interval master" line has been said */
    uint8_t van_hx[3];                   /* (spare) */
    uint8_t gx[4];                       /* the newer games' progress, a byte each (0.55.295): [0] Tuna Tuner's levels passed; [2] Beep Sweep's; [3] Tweet Sheet's; [1] spare, for the next game */
    uint8_t gx2[4];                      /* more of them (0.55.311): [0] Transpose Echo's levels passed; [1] to [3] spare (one byte would cost the same four: the record is padded to 4) */
} settings_t;
_Static_assert(__builtin_offsetof(settings_t, van_lvl) == 28, "Van's fields start after the old record");
#define SET_V6_SIZE 52u                  /* the record before the newer games' bytes (gx) */
#define SET_V7_SIZE 56u                  /* the record before the second block of the newer games' bytes (gx2) */
_Static_assert(sizeof(settings_t) == 60u, "the newer games' bytes make the record 60 bytes");
#define SET_V5_SIZE 44u                  /* the record with the tier counts but not the hard mode's fields */
#define SET_V4_SIZE 40u                  /* the record with the Play progress but not the tier counts */
#define SET_V3_SIZE 36u                  /* the record with the named intervals but not the Play progress */
#define SET_V2_SIZE 34u                  /* the record with the jokes but not the named intervals */
#define SET_V1_SIZE 32u                  /* the record with Van's fields but not the jokes */
#define SET_OLD_SIZE 28u                 /* the record before Van's fields: its saved length (a shorter one still loads) */
static settings_t set;
static uint8_t set_dirty;                /* changed since the last save: SAVE is lit */

#define KEY_NOTE0 53                     /* the MIDI note of key 0 (F3) */
#define ROOT_MIN 7u                      /* C4: the speaker is small and a low note is weak, so the game stays at C4 up */
#define ROOT_MAX 14u                     /* G4: a melody up to an octave above the root still fits the keyboard */
#define SIMON_BASE 7u                    /* Simon's lowest key: C4 */
#define ROOT_MS 1000u                    /* Copycat: the root alone, before the melody */
#define GLOW 2                           /* how bright the dim LEDs are: 1 low, 2 high (plat_lights) */
#define VOICE_GAIN 0.45f                 /* the melody voice's level before MASTER: 1.0 is full scale */
#define DRONE_GAIN 0.30f                 /* the root drone's level (it is also softer in tone) */

/* ------------------------------------------------------------------ voices --- */
/* the melody voice (the keys, a sequence's notes: the last note wins) and the root drone. The tones are tables of a few
 * harmonics: the FM-1's speaker barely plays a low note's fundamental, and a sine has nothing else, but the ear hears
 * a low pitch from its harmonics, which the speaker does play. The drone's table is rounder (fewer, softer harmonics),
 * so it sounds like a foundation and not like a note of the melody. The main loop and the 1 kHz tick set them; the
 * audio interrupt plays them. */
#define WT_N 256u
enum { V_MEOW, V_WARM, V_BELL, V_EPIANO, V_TRI, V_SQUARE, VOICES,   /* VOICES: the ones you can pick */
       V_CATFX = VOICES, V_CATSAD, V_PURR, V_HOWL, V_PING, V_GONG, V_DESK, VOICES_ALL };            /* the cat's success meow, its sad yowl, its purr */
static const char *const eo_voice_name[VOICES] = {"MEOW", "WARM", "BELL", "E-PIANO", "TRIANGLE", "SQUARE"};
/* each voice's level before MASTER, to make them about equally loud (measured in the simulator) */
static const float eo_voice_gain[VOICES_ALL] = {1.15f, 1.0f, 1.3f, 1.5f, 1.25f, 0.8f, 1.15f, 1.0f, 1.6f, 1.2f, 0.5f, 0.0f, 0.0f};   /* (V_GONG and V_DESK, Wrong Note's melody (eo_wn_sound.h): silent; they only keep the timing, both have their own generators) */
/* one cycle each, normalised, first sample again at the end: warm (the old voice), the drone, triangle, square, and a
 * bright saw for the meow's resonances */
static float eo_wt[WT_N + 1u], eo_wt_soft[WT_N + 1u], eo_wt_tri[WT_N + 1u], eo_wt_sq[WT_N + 1u], eo_wt_saw[WT_N + 1u];
static volatile uint8_t eo_pplvl;            /* Pitch Please: the level whose instruments are playing (0 to 5) */
static volatile int32_t eo_xnote[3] = {-1, -1, -1};   /* lo-fi: the jazz colour notes over the chord (7th, 9th, 11th or 13th), -1 off */
static volatile int32_t eo_padnote[3] = {-1, -1, -1};  /* lo-fi: the high floating pad's three notes, -1 off */
static volatile uint32_t eo_mtrig;           /* Pitch Please: counts the melody's notes (a plucked sound starts again on each) */
/* Pitch Please's instruments, one set a level, like a genre each (index 6 is what everything else uses). DRAFT: every number is a first guess, to be judged by ear.
 * chord stabs: wave (0 saw, 1 square, 2 triangle, 3 soft sine), filter, level, reverb send, drive; melody: wave, filter, level, how fast a note dies (1 = it sustains), reverb send, echo send, steel drum, drive;
 * bass: length, filter start and slope, saw and square mix, the filter's level, sine under it, drive; brush: length and level */
typedef struct { uint8_t st_wt, mel_wt, st_drv, mel_drv, steel; float st_lp, st_g, st_snd, mel_lp, mel_g, mel_dec, mel_snd, mel_dly, b_len, b_k0, b_ks, b_saw, b_sq, b_mg, b_sin, b_drv, brs_len, brs_g, lofi; } pp_gen_t;
#define PP_NLVL 18u                          /* Pitch Please's levels (the sound check uses the row after the last) */
static const pp_gen_t PPG[PP_NLVL + 1u] = {
    /* 0 lo-fi: an electric piano (triangle) and a soft plucked top, a round sine-heavy bass */
    {2, 2, 0, 0, 0, 0.10f, 0.60f, 0.25f, 0.15f, 0.40f, 0.99985f, 0.33f, 0.0f, 0.35f, 0.10f, 0.25f, 0.5f, 0.0f, 0.9f, 0.8f, 0.0f, 0.16f, 0.8f, 1},
    /* 1 pop (an ABBA-style feel-good track): a piano pulsing the chords in eighths (its own voice), strings (its own voice), a warm chorused lead (its own voice), a round singing bass */
    {0, 0, 0, 0, 0, 0.22f, 0.50f, 0.25f, 0.14f, 0.22f, 1.0f, 0.33f, 0.0f, 0.30f, 0.30f, 1.2f, 0.7f, 0.0f, 0.8f, 0.8f, 0.0f, 0.16f, 1.0f, 0},
    /* 2 funk (P-Funk): the clav, brass and pad are their own voices (below); the lead is a square synth with a vibrato, scoops, slides and an echo; the bass is a squelchy resonant one; a tight hat */
    {1, 1, 0, 0, 0, 0.30f, 0.32f, 0.10f, 0.20f, 0.46f, 0.99992f, 0.08f, 0.18f, 0.22f, 0.50f, 2.5f, 0.3f, 0.8f, 0.8f, 0.4f, 0.0f, 0.08f, 1.1f, 0},
    /* 3 reggae (roots, one drop, 78 bpm): a double guitar skank, a drawbar organ bubble, a melodica lead (all their own voices, below), a deep round dub bass, a cross-stick, dub echo throws */
    {1, 2, 0, 0, 0, 0.09f, 0.35f, 0.25f, 0.24f, 0.26f, 1.0f, 0.22f, 0.10f, 0.45f, 0.08f, 0.10f, 0.2f, 0.0f, 0.9f, 1.0f, 0.0f, 0.10f, 0.9f, 0},
    /* 4 rock (rock: 80s, 120 bpm): a plucked-string guitar model (chugs and power chords) through a speaker cabinet, a screaming lead with a wide vibrato and tapped runs, a gated snare, a crash, Jump-style synth stabs in the bridge (their own voices, below) */
    {0, 0, 0, 1, 0, 0.30f, 0.22f, 0.25f, 0.22f, 0.30f, 1.0f, 0.18f, 0.12f, 0.20f, 0.35f, 1.0f, 1.0f, 0.3f, 0.9f, 0.5f, 1.2f, 0.10f, 1.0f, 0},
    /* 5 dreamy: a soft sine pad, a bell-like sine top with lots of reverb and an echo, a sub bass, a soft shaker */
    {3, 3, 0, 0, 0, 0.06f, 0.42f, 0.40f, 0.08f, 0.20f, 0.99995f, 1.10f, 0.60f, 0.50f, 0.06f, 0.05f, 0.0f, 0.0f, 0.9f, 1.0f, 0.0f, 0.24f, 0.7f, 0},
    /* 6 storm (inspired by Riders on the Storm, 104 bpm, D Dorian: Dm to G): a Rhodes with tremolo comping and soloing (its own voice, below), a round bass riff, soft drums, rain and thunder */
    {0, 0, 0, 0, 0, 0.34f, 0.26f, 0.45f, 0.26f, 0.22f, 0.9998f, 0.50f, 0.28f, 0.30f, 0.22f, 1.0f, 0.5f, 0.0f, 0.9f, 0.9f, 0.0f, 0.07f, 0.7f, 0},
    /* 7 disco (Giorgio Moroder, 125 bpm): a sequenced synth bass in sixteenths, an arpeggio whose filter opens through the song, a string machine, four on the floor, closed and open hats, a clap, a breakdown in the bridge (their own voices, below); a square lead */
    {1, 1, 0, 0, 0, 0.40f, 0.30f, 0.30f, 0.22f, 0.24f, 1.0f, 0.25f, 0.18f, 0.22f, 0.40f, 1.4f, 0.6f, 0.2f, 0.9f, 0.7f, 0.0f, 0.20f, 1.2f, 0},
    /* 8 bossa (I II7 ii V7, 115 bpm): a nylon guitar's batida with jazz voicings that grow richer as you play well, a flute with breath and vibrato, the bossa clave on a rim, a shaker, a soft kick, a round bass (their own voices, below) */
    {2, 3, 0, 0, 0, 0.12f, 0.55f, 0.30f, 0.10f, 0.22f, 0.9999f, 0.40f, 0.15f, 0.30f, 0.12f, 0.30f, 0.4f, 0.0f, 0.9f, 0.8f, 0.0f, 0.08f, 0.7f, 0},
    /* 9 baroque (inspired by Pachelbel's canon, 100 bpm): a harpsichord's broken chords and two violins in canon (their own voices, below); the band's lead is silent; a bowed-ish continuo bass; no drums */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.0f, 0},
    /* 10 waltz (inspired by Strauss, 150 bpm in three): Level 10's synth orchestra plays it (the oom-pah-pah, the tune, the strings, the brass); the band's own voices are silent */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.0f, 0},
    /* 11 gospel (12/8, 84 bpm a beat of three): a Hammond organ through a Leslie, a gospel piano, a lead singer, a choir, claps, tambourine, a round bass (their own voices); the band's own lead and stabs are silent; the kit's kick and snare */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.55f, 0},
    /* 12 vivace (inspired by Vivaldi, 126 bpm, A minor): Level 10's synth orchestra plays it (the string motor, the solo violin, the continuo); the band's own voices are silent */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.0f, 0},
    /* 13 prelude (inspired by Bach's Prelude in C, 92 bpm): Level 10's synth orchestra plays it (the broken chords, the bass, a tune on top, a counter line); the band's own voices are silent */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.0f, 0},
    /* 14 music box (A minor, 80 bpm, trip-hop): its own voices (a music box, a theremin, dark strings, dusty drums, crackle, a plucky bass); the band's own voices are silent */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.0f, 0},
    /* 15 synthwave (104 bpm): its own voices (a pumping octave bass, gated-reverb drums, a Juno pad, an echoing arpeggio, a gliding lead, risers); the band's own voices are silent */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.0f, 0},
    /* 16 medley: each song brings its own instruments (eo_pplvl is the song that plays); this row is never heard on its own (a copy of reggae's) */
    {1, 2, 0, 0, 0, 0.09f, 0.35f, 0.25f, 0.24f, 0.26f, 1.0f, 0.22f, 0.10f, 0.45f, 0.08f, 0.10f, 0.2f, 0.0f, 0.9f, 1.0f, 0.0f, 0.10f, 0.9f, 0},
    /* 17 the Ear Olympics theme: its own band (the intro theme's synth, played from figures); the generic voices are silent (a copy of synthwave's) */
    {0, 1, 0, 0, 0, 0.30f, 0.40f, 0.35f, 0.18f, 0.0f, 0.9998f, 0.30f, 0.30f, 0.50f, 0.12f, 0.35f, 0.45f, 0.0f, 0.0f, 0.8f, 0.0f, 0.10f, 0.0f, 0},
    /* 18 everything else (and the sound check): as it always was */
    {0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.30f, 0.30f, 1.6f, 1.0f, 0.0f, 0.9f, 0.55f, 0.0f, 0.16f, 1.0f, 0}};
static const float *pp_wtsel(uint32_t k)     /* a wave table by number */
{
    return k == 0u ? eo_wt_saw : k == 1u ? eo_wt_sq : k == 2u ? eo_wt_tri : eo_wt_soft;
}
static float pp_clip(float x, float d)       /* a soft clip: d 0 leaves it alone */
{
    float y = x * (1.0f + d), a = y < 0.0f ? -y : y;
    return d > 0.0f ? y / (1.0f + a) : x;
}
static float eo_wt_sn[WT_N + 1u], eo_wt_pad[WT_N + 1u], eo_wt_bs[WT_N + 1u];   /* the radio sketches: a plain sine, the pad (1, .3 an octave up, .12 a twelfth up) and the bass (1, .4 an octave up); not normalised, so their levels match the generator's */
static volatile uint8_t eo_voice;        /* the melody voice's sound: V_* (mirrors the setting; Simone has her own, a bell) */
static volatile uint8_t voice_fx = 0xFFu; /* the sequence's own voice for the note sounding now (V_CATFX, V_CATSAD), or 0xFF */

static volatile uint32_t eo_midi_keys;       /* the keys held from MIDI (a bit per key), as if pressed on the FM-1 */
static volatile int32_t voice_note = -1;     /* the melody voice: MIDI note, -1 = released */
static volatile float eo_fine = 1.0f;        /* the melody voice's pitch, times this: a sequenced note's detune (Beep Sweep: seq_c0, seq_c1) */
static volatile float voice_vel = 0.8f;      /* 0..1 */
static volatile int32_t eo_drone_note = -1;  /* the drone: MIDI note, -1 = off */
static volatile float eo_drone_vol = 1.0f;   /* 0..1 */
static float voice_phase, voice_level, eo_drone_phase, eo_drone_level, gain_now;   /* gain_now glides to MASTER */
#define CHORD_VOICES 4
#define CHORD_GAIN 0.15f                 /* each chord note's level */
#define BEEP_GAIN 0.09f                  /* the heart monitor */
static volatile int32_t eo_chord_note[CHORD_VOICES] = {-1, -1, -1, -1};   /* Chord Dogtor's chord: MIDI notes, -1 = off */
static volatile uint8_t eo_soft_env;     /* 1: the melody voice fades in and out slowly (Chord Dogtor's ostinato) */
#define RV_N 2048u
static float eo_rv[3][RV_N] PLAT_POOL, eo_rv_lp[3];   /* a small reverb (three damped combs): only the ostinato is sent into it (24 KB: in the big-buffer pool, not the 96 KB of ordinary RAM) */
static uint32_t eo_rv_i[3];
static const uint16_t eo_rv_len[3] = {1087, 1423, 1877};
static volatile uint8_t eo_van_water;    /* Van's jam: Simone is cut away to, and the room sounds under water */
static volatile uint8_t eo_water;        /* the crystal ball: the sound goes under water (low-pass, delay, reverb) */
static volatile uint32_t eo_smp_trig, eo_smp_halt;   /* the intro music: the main loop counts a start / a stop up */
static volatile uint8_t eo_smp_run, eo_smp_kill;   /* (eo_smp_kill: app_panic stops the sample at once: it reads the resource region, which an update erases) */
#define SMP_GAIN 1.1f
static volatile uint32_t eo_rec_stop, eo_rec_go, eo_rec_up;   /* Simone's intro: the music slows to a stop like a record (stop), or is whole again (go) */
static volatile uint32_t eo_gong_trig;  /* Simone's success: a low gong (MIDI note), with its own slow decay, one per trigger */
static volatile int32_t eo_gong_note;
static volatile uint32_t eo_bass_trig;  /* the select's bass: a plucked synth note (MIDI note, and how hard), one per trigger */
static volatile int32_t eo_bass_note;
static volatile uint8_t eo_ppglide;         /* Pitch Please: the top voice glides between notes (the bridge); otherwise each note starts at once */
static volatile uint8_t eo_pppad;           /* Pitch Please: the last bar's soft pad: quieter, and it fades out slowly */
static volatile uint8_t eo_ppmode;          /* Pitch Please: the chord voices play a filtered saw (a stab) with a reverb send, and the top voice is darker still: a different sound from your warm pad */
static volatile int32_t eo_pad_n[3] = {-1, -1, -1};   /* the select's pad: a major triad (MIDI notes), and how loud (swells and fades) */
static volatile float eo_pad_vol;
static uint8_t eo_sel_in;               /* in the select: its bass pattern has started this visit */
static volatile float eo_bass_vel = 1.0f;
static volatile float eo_bass_len;           /* Level 3 (funk): how long this bass note lasts, in seconds (0: the level's usual) */
static volatile uint8_t eo_bass_slide;       /* Level 3: this bass note slides in from the one before */
static volatile int32_t eo_fk_cl[3] = {-1, -1, -1}, eo_fk_br[3] = {-1, -1, -1}, eo_fk_pd[3] = {-1, -1, -1};   /* Level 3: the clav's chord, the synth brass's chord, the spacey pad's chord (MIDI notes) */
static volatile uint32_t eo_fk_cl_trig, eo_fk_br_trig;   /* one count a clav chop, one a brass stab */
static volatile float eo_fk_cl_vel, eo_fk_br_vel, eo_fk_br_len, eo_fk_sw, eo_fk_pd_vol;   /* how hard each hits, how long a stab lasts, the filter sweep (0 to 1), the pad's level */
static volatile float eo_ad_gain = 1.0f;     /* the music of an ad break is a little under the game's (0.7), everything else 1 */
#define BASS_GAIN 0.28f
#define PAD_GAIN 0.045f
#define GONG_GAIN 0.20f
static volatile uint32_t eo_knock_trig;   /* a knock at the door's midrange layer: a dry wooden rap a small speaker can play (the low one alone is too low for it) */
static volatile uint8_t eo_jam_fx;       /* in the jam: your notes glide (portamento) and echo, and his go through a longer reverb */
static volatile uint8_t eo_brush_open;      /* Level 3: this hat is an open one (rings longer) */
static volatile uint32_t eo_brush_trig;   /* the jam's brush: one soft hiss of noise, counted up */
static volatile float eo_brush_vel = 1.0f;
static volatile uint32_t eo_wsh_trig;     /* the opening's whoosh as the camera leans into the screen */
static volatile uint32_t eo_clock_trig;   /* the wall clock: one dry tick, counted up (odd and even ones are a little different: tick, tock) */
static volatile uint32_t eo_snare_trig;   /* Pitch Please: a snare (a noise burst over a short tone), counted up */
static volatile float eo_snare_vel;
static volatile uint32_t eo_step_trig;   /* a footstep's midrange layer: a dull thump a small speaker can play (the low one alone is too low for it) */
static volatile uint32_t eo_blub_trig;   /* her typing: a short bubbly chirp; its MIDI note */
static volatile int32_t eo_blub_note;
static volatile float eo_blub_glide;     /* Van: the chirp's pitch glide (-0.5 down .. +0.8 up) */
static volatile uint32_t eo_drop_trig;   /* a raindrop on the window: counted up; eo_drop_freq (Hz) and eo_drop_amp say which one */
static volatile float eo_drop_freq, eo_drop_amp;
static volatile uint8_t eo_noise_on;     /* the TV: white-ish noise, faded in and out (eo_noise_vol is its level) */
static volatile float eo_noise_vol;
static volatile float eo_tin_vol;      /* tinnitus: a high thin ringing, 0 (silent) to 1 (loud) */
static volatile float eo_fridge_vol = 1.0f;   /* the fridge's level, 0..1: Van's quiet time brings it up slowly from barely there */
static volatile uint8_t eo_fridge_hum;   /* 1 = the fridge: 60 Hz and its harmonics (120, 180, 240, 300) at 100, 35, 18, 12 and 7 percent */
static volatile uint8_t eo_tv_hum;       /* 1 = the old TV's hum: 60 Hz, 120 Hz and the 15.7 kHz line whine */
static volatile uint8_t eo_noise_dark;   /* 1 = the TV static is muffled (a second low-pass), for the long static gag */
static volatile uint8_t eo_radio_on;    /* Van's radio, in the next room: a slow bossa loop, quiet, ducked before every question */
static volatile float eo_radio_vol;
static volatile float eo_radio_wash;   /* 0..1: the radio drifting away: a darker low-pass still, and more and more of it washed into the long reverb */
static volatile float eo_radio_duck;   /* 0..1: how far the radio is turned down for a question: a softer level and a darker low-pass, like a wall (never silent) */
static volatile float eo_voice_trim = 1.0f;   /* Van's question notes sit under his voice: this scales the note voice */
static volatile float eo_rd_bend = 1.0f;   /* the radio's pitch: a power flicker sags it */
static volatile uint32_t eo_scan_click;  /* a press on the dial: a click, counted up */
static volatile uint8_t eo_scan_mode;    /* the dial: 0 off, 1 a tuning whistle (a station's carrier beating with the radio's own), 2 a talk show, 3 a polka */
static volatile float eo_scan_vol, eo_scan_f, eo_scan_static;   /* its level, the whistle's pitch (Hz), the static's level */
static volatile uint8_t eo_radio_st;     /* which station the radio is on: 0 the bossa (home), 1 ambient drift, 2 music-box waltz, 3 brush groove */
static volatile int32_t eo_rd_tr;        /* the radio: which key it is in now (semitones from C), and how many times it has moved on (for the tests) */
static volatile uint32_t eo_rd_changes;
static volatile uint32_t eo_cricket_trig;   /* a cricket somewhere in the room: each trigger is one short trill (eo_cricket_vol is how faint) */
static volatile float eo_cricket_vol;
static volatile uint32_t eo_fb_trig;     /* the fish's bubbles: their own voice, so they sound under Van's typing and never cut or wait for a letter */
static volatile int32_t eo_fb_note;
static volatile float eo_fb_send;        /* how much of the fish's bubbles go into the (long) reverb: 0 normally; Van's quiet time sends them in */
static volatile float eo_fb_vol = 1.0f;  /* the fish's bubble level: 1 normally; Van's quiet time asks for them very soft */
static volatile uint32_t eo_sing_trig;   /* Van singing: a note (MIDI note, length in ms, 1 = the long wobbly one); a length of 0 lets the note in the air go */
static volatile int32_t eo_sing_note;
static volatile uint32_t eo_sing_muffle;   /* 1: the song is heard from across the room (Meow's cutaway): dark, echoing, far away */
static volatile uint32_t eo_sing_ms;
static volatile uint8_t eo_sing_long;
static volatile uint32_t eo_sbass_trig;   /* the song's bass: a plucked note */
static volatile int32_t eo_sbass_note;
static volatile uint8_t eo_blub_soft;    /* Van's talk: rounder, longer bubbles with a Hann envelope, and a letter that comes while one is sounding waits (no cut, no click) */
static volatile uint8_t eo_rev;          /* 1: the bell plays reversed: it swells in and stops, like a tape run backwards */
static volatile float eo_bend_v = 1.0f;  /* the record's speed now (for the tests) */
#define BLUB_GAIN 0.10f
static volatile uint32_t eo_beep_trig;   /* the main loop counts this up for each heart-monitor beep */
static float eo_cph[CHORD_VOICES], eo_clev[CHORD_VOICES];

static void eo_wavetable(float *t, const float *h, uint32_t nh)
{
    uint32_t i, k;
    float peak = 0.0f;
    for (i = 0; i < WT_N; i++) {
        float s = 0.0f;
        for (k = 0; k < nh; k++)
            s += h[k] * fm_sinf(6.2831853f * (float)((i * (k + 1u)) % WT_N) / (float)WT_N);
        t[i] = s;
        if (fm_fabsf(s) > peak)
            peak = fm_fabsf(s);
    }
    for (i = 0; i < WT_N; i++)
        t[i] /= peak;
    t[WT_N] = t[0];
}

static void eo_tones_init(void)
{
    static const float H[7] = {1.0f, 0.85f, 0.6f, 0.4f, 0.28f, 0.18f, 0.1f};   /* warm: harmonics 1 to 7 */
    static const float D[3] = {1.0f, 0.4f, 0.15f};                              /* the drone: soft and round */
    static const float T[7] = {1.0f, 0.0f, 0.111f, 0.0f, 0.04f, 0.0f, 0.0204f}; /* triangle: odd, 1/k squared */
    static const float Q[7] = {1.0f, 0.0f, 0.333f, 0.0f, 0.2f, 0.0f, 0.143f};   /* square: odd, 1/k, seven only */
    static const float S[12] = {1.0f, 0.5f, 0.333f, 0.25f, 0.2f, 0.167f, 0.143f, 0.125f, 0.111f, 0.1f, 0.091f, 0.083f};
    eo_wavetable(eo_wt, H, 7);
    eo_wavetable(eo_wt_soft, D, 3);
    eo_wavetable(eo_wt_tri, T, 7);
    eo_wavetable(eo_wt_sq, Q, 7);
    eo_wavetable(eo_wt_saw, S, 12);
    {   /* the radio sketches' tables, in the generator's own proportions */
        uint32_t i;
        for (i = 0; i <= WT_N; i++) {
            float x = 6.2831853f * (float)(i % WT_N) / (float)WT_N;
            eo_wt_sn[i] = fm_sinf(x);
            eo_wt_pad[i] = fm_sinf(x) + 0.3f * fm_sinf(2.0f * x) + 0.12f * fm_sinf(3.0f * x);
            eo_wt_bs[i] = fm_sinf(x) + 0.4f * fm_sinf(2.0f * x);
        }
    }
}

static inline float eo_lookup(const float *t, float phase)     /* a table, interpolated; phase is 0..1 */
{
    float x = phase * (float)WT_N;
    uint32_t k = (uint32_t)x;
    return t[k] + (t[k + 1u] - t[k]) * (x - (float)k);
}

static volatile float eo_keymul = 1.0f;     /* Pitch Please's key change: every band note is raised by this (1 in C; 2^(2/12) a whole step up). Your own note is not */
static volatile int32_t pp_keysemi;          /* the same, in half steps (the scoring and the Helper add it to the chord's root) */
static volatile int32_t pp_basekey;          /* the surprise key: the half steps every song of this level is moved by (0 in C) */
static uint8_t pp_keymode;                   /* knob 3: 0 off (C), 1 a surprise key (G, F, D, Bb), 2 very hard (any key from F# down to Ab); it takes effect at the next song */
static volatile float eo_ppbvol = 1.0f;      /* knob 2: your bass's volume (0.3 to 2.5; 1 as it was) */
static inline float eo_note_inc0(int32_t note)   /* a note's phase step per frame, as played (your note) */
{
    return 440.0f * fm_exp2f((float)(note - 69) / 12.0f) / 44100.0f;
}
static inline float eo_note_inc(int32_t note)    /* a note's phase step per frame (the band's notes follow the key) */
{
    return eo_note_inc0(note) * eo_keymul;
}
#include "eo_wn_sound.h"                 /* Wrong Note's office beat and its electric piano */
#include "eo_tt_voice.h"                 /* Tuna Tuner's strings: any pitch, a few cents off */

/* The three sketch stations of the radio (1 ambient drift, 2 music-box waltz, 3 brush groove). The notes, timings and sounds are those of the generator
 * they were first sketched with (radio_make.py, sketches 2 to 4), so the game plays what was heard there: a pad whose chords swell in and out over
 * three echoes; a music box (a sine with a metallic 2.76 and 5.4 partial that die quickly) over a plucked bass, in 3/4; and a walking bass under
 * brushes and a vibraphone. A note's length is a hard cut, as in the sketches, and the last low-pass in the radio smooths it. */
#define SK_G1 0.037f   /* the sketch stations' levels (set by measuring, to sit with the bossa) */
#define SK_G2 0.057f
#define SK_G3 0.050f
#define SK_V 12u
#define SK_DL 5400u                                /* the echoes' memory: 0.98 s at 5512 Hz (the pad has nothing above 2.7 kHz) */
#define SK_EXP(tau) (1.0f - 1.0f / ((tau) * 44100.0f) + 0.5f / ((tau) * 44100.0f) / ((tau) * 44100.0f))   /* the per-sample factor of exp(-t / tau) */
enum { SK_OFF, SK_PAD, SK_BOX, SK_BASS, SK_VIB };
static float sk_ph[SK_V], sk_p2[SK_V], sk_p3[SK_V], sk_inc[SK_V], sk_vel[SK_V], sk_e[SK_V], sk_e2[SK_V], sk_e3[SK_V], sk_dc[SK_V];
static uint32_t sk_age[SK_V], sk_end[SK_V], sk_t, sk_n, sk_rr, sk_wr, sk_q, sk_bl[2], sk_s = 0x1B873593u, sk_loops, sk_hold;
static int32_t sk_tr;
static uint32_t sk_prog;                           /* which set of chords: 0 as sketched */                              /* the key the sketch is in now: semitones from where it was drawn (C) */
static volatile int32_t eo_sk_tr;                  /* (the same, for the tests) and how many times it has moved on */
static volatile uint32_t eo_sk_changes;
static uint8_t sk_kind[SK_V], sk_st = 255u;
static float sk_bv[2], sk_be[2], sk_bdc[2], sk_hpl, sk_bpl, sk_acc;
static int16_t sk_dl[SK_DL] PLAT_POOL;   /* (10.8 KB: in the big-buffer pool, not the 96 KB of ordinary RAM) */

static void sk_note(uint8_t kind, int32_t midi, float secs, float vel)
{
    uint32_t v = sk_rr++ % SK_V;
    sk_kind[v] = kind;
    sk_inc[v] = eo_note_inc(midi + sk_tr);
    sk_vel[v] = vel;
    sk_age[v] = 0u;
    sk_end[v] = (uint32_t)(secs * 44100.0f);
    sk_e[v] = sk_e2[v] = sk_e3[v] = 1.0f;
    sk_ph[v] = sk_p2[v] = sk_p3[v] = 0.0f;
    sk_dc[v] = 1.0f / (0.45f * secs * 44100.0f);   /* a pad's swell: a fraction of its length (the others' decays are fixed below) */
}

static void sk_brush(uint32_t b, float vel, float secs, float dc)
{
    sk_bv[b] = vel * 1.7320508f;                   /* uniform noise scaled to the sketch's unit-variance noise */
    sk_be[b] = 1.0f;
    sk_bdc[b] = dc;
    sk_bl[b] = (uint32_t)(secs * 44100.0f);
}

static void sk_cycle(uint32_t lo)                  /* a whole round of the sketch's chords has gone by: after two or three, it moves on to another key, the way the bossa does */
{
    if (++sk_loops < sk_hold)
        return;
    sk_s ^= sk_s << 13;
    sk_s ^= sk_s >> 17;
    sk_s ^= sk_s << 5;
    sk_loops = 0u;
    sk_hold = lo + ((sk_s >> 4) & 1u);
    sk_prog = (sk_prog + 1u + ((sk_s >> 13) & 1u)) % 3u;   /* and another set of chords, never the same twice running */
    {
        uint32_t r = (sk_s >> 8) % 10u;
        sk_tr += r < 7u ? 5 : r < 9u ? 1 : -2;     /* up a fourth (the cycle), or a half step up, or a whole step down */
    }
    while (sk_tr > 9)
        sk_tr -= 12;
    while (sk_tr < -2)
        sk_tr += 12;
    eo_sk_tr = sk_tr;
    eo_sk_changes++;
}

static float eo_sketch(uint32_t st, float bend)    /* one sample of station st (1 to 3), in the sketches' own units */
{
    static const uint8_t PAD[3][4][4] = {   /* set 0 is the sketch: Fmaj7, Am7, Dm(add9), Bbmaj7; the others are what it moves on to */
        {{53, 57, 60, 64}, {57, 60, 64, 67}, {50, 53, 57, 64}, {46, 50, 53, 57}},
        {{52, 55, 59, 64}, {53, 57, 60, 64}, {50, 53, 57, 60}, {55, 57, 62, 64}},   /* Cmaj7, Fmaj7, Dm7, Gsus */
        {{57, 60, 64, 67}, {55, 59, 62, 66}, {53, 57, 60, 64}, {52, 55, 59, 62}}};  /* Am7, Gmaj7, Fmaj7, Em7 */
    static const uint8_t WBS[3][4] = {{36, 33, 41, 43}, {36, 41, 43, 36}, {33, 41, 36, 43}};   /* the waltz: C Am F G (the sketch), C F G C, Am F C G */
    static const uint8_t WTR[3][4][3] = {
        {{60, 64, 67}, {57, 60, 64}, {60, 65, 69}, {59, 62, 67}},
        {{60, 64, 67}, {60, 65, 69}, {59, 62, 67}, {60, 64, 67}},
        {{57, 60, 64}, {60, 65, 69}, {60, 64, 67}, {59, 62, 67}}};
    static const uint8_t GVB[3] = {65, 69, 64};
    static const uint8_t WSC[6] = {72, 74, 76, 79, 81, 84};
    static const uint8_t WSQ[24] = {2, 3, 4, 3, 2, 1, 2, 2, 3, 4, 5, 4, 3, 2, 1, 0, 1, 2, 3, 2, 1, 2, 1, 0};
    static const uint8_t GWK[3][2][4] = {{{38, 41, 45, 43}, {43, 47, 50, 47}},          /* the groove: a Dm walk, a G walk (the sketch); the others */
        {{45, 48, 52, 48}, {38, 41, 45, 41}}, {{36, 40, 43, 45}, {43, 47, 50, 47}}};
    static const uint16_t ED[3] = {2040u, 3363u, 5347u};                                /* the pad's echoes: 0.37, 0.61 and 0.97 s, in 5512 Hz samples */
    static const float EG[3] = {0.40f, 0.30f, 0.22f};
    uint32_t v, per = st == 1u ? 264600u : st == 2u ? 24500u : 31500u;   /* a chord every 6 s; a waltz beat at 108 bpm; a groove beat at 84 bpm */
    float sum = 0.0f;
    if (st != sk_st) {                             /* a new station: everything stops and the first event comes at once */
        sk_st = (uint8_t)st;
        for (v = 0; v < SK_V; v++)
            sk_kind[v] = SK_OFF;
        sk_bl[0] = sk_bl[1] = 0u;
        sk_n = 0u;
        sk_tr = 0;                                 /* every visit starts as the sketch was drawn */
        sk_prog = 0u;
        sk_loops = 0u;
        sk_hold = st == 3u ? 4u : 2u;
        eo_sk_tr = 0;
        sk_t = per;
        sk_acc = 0.0f;
        sk_q = 0u;
        for (v = 0; v < SK_DL; v++)
            sk_dl[v] = 0;
    }
    if (++sk_t >= per) {
        uint32_t n = sk_n++, bar, k;
        sk_t = 0u;
        if (st == 1u) {
            if (n && !(n & 3u))
                sk_cycle(2u);
            for (k = 0; k < 4u; k++)
                sk_note(SK_PAD, (int32_t)PAD[sk_prog][n & 3u][k], 9.0f, 0.5f);
        } else if (st == 2u) {
            bar = n / 3u;
            k = n % 3u;
            if (k == 0u && bar && !(bar & 3u))
                sk_cycle(2u);
            if (k == 0u) {
                sk_note(SK_BASS, (int32_t)WBS[sk_prog][bar & 3u], 1.2f, 0.8f);
                sk_note(SK_BOX, (int32_t)WSC[WSQ[bar % 24u]], 1.6f, 0.55f);
            } else {
                uint32_t j;
                for (j = 0; j < 3u; j++)
                    sk_note(SK_BOX, (int32_t)WTR[sk_prog][bar & 3u][j], 1.0f, 0.18f);
                if (k == 2u && (bar & 1u))
                    sk_note(SK_BOX, (int32_t)WSC[WSQ[(bar + 3u) % 24u]], 1.4f, 0.4f);
            }
        } else {
            bar = n >> 2;
            k = n & 3u;
            if (k == 0u && bar && !(bar & 1u))
                sk_cycle(4u);
            sk_note(SK_BASS, (int32_t)GWK[sk_prog][bar & 1u][k], 0.6f, 0.9f);
            sk_brush(0u, (k & 1u) ? 0.28f : 0.5f, 0.18f, SK_EXP(0.07f));
            if (k == 2u && !(bar & 1u))
                sk_note(SK_VIB, (int32_t)GVB[sk_prog], 3.0f, 0.22f);
        }
    }
    if (st == 3u && sk_t == 20790u)                /* the brushes' swing tick, 0.66 of a beat after each beat */
        sk_brush(1u, 0.2f, 0.1f, SK_EXP(0.04f));
    for (v = 0; v < SK_V; v++) {
        float o, att;
        uint32_t age;
        if (sk_kind[v] == SK_OFF)
            continue;
        age = sk_age[v]++;
        if (age >= sk_end[v]) {                    /* the note's length is up: cut, as in the sketches */
            sk_kind[v] = SK_OFF;
            continue;
        }
        if (sk_kind[v] == SK_PAD) {                /* two of the three detuned stacks (x0.9985 and x1.0015), a long swell in and out */
            float r = (float)age * sk_dc[v], f = (float)(sk_end[v] - age) * sk_dc[v];
            sk_ph[v] += sk_inc[v] * 0.9985f * bend;
            if (sk_ph[v] >= 1.0f)
                sk_ph[v] -= 1.0f;
            sk_p2[v] += sk_inc[v] * 1.0015f * bend;
            if (sk_p2[v] >= 1.0f)
                sk_p2[v] -= 1.0f;
            o = 0.5f * (eo_lookup(eo_wt_pad, sk_ph[v]) + eo_lookup(eo_wt_pad, sk_p2[v])) * (r < 1.0f ? r : 1.0f) * (f < 1.0f ? f : 1.0f);
        } else {
            sk_ph[v] += sk_inc[v] * bend;
            if (sk_ph[v] >= 1.0f)
                sk_ph[v] -= 1.0f;
            att = age < 88u ? (float)age * (1.0f / 88.0f) : 1.0f;
            if (sk_kind[v] == SK_BOX) {            /* a tine: the note, a 2.76 and a 5.4 partial that die fast, all dying slowly */
                o = eo_lookup(eo_wt_sn, sk_ph[v]);
                if (sk_e2[v] > 0.003f) {
                    sk_p2[v] += sk_inc[v] * 2.76f * bend;
                    if (sk_p2[v] >= 1.0f)
                        sk_p2[v] -= 1.0f;
                    o += 0.35f * sk_e2[v] * eo_lookup(eo_wt_sn, sk_p2[v]);
                    sk_e2[v] *= SK_EXP(0.15f);
                }
                if (sk_e3[v] > 0.003f) {
                    sk_p3[v] += sk_inc[v] * 5.4f * bend;
                    if (sk_p3[v] >= 1.0f)
                        sk_p3[v] -= 1.0f;
                    o += 0.2f * sk_e3[v] * eo_lookup(eo_wt_sn, sk_p3[v]);
                    sk_e3[v] *= SK_EXP(0.06f);
                }
                o *= sk_e[v] * att;
                sk_e[v] *= SK_EXP(0.7f);
            } else if (sk_kind[v] == SK_BASS) {    /* a sine and its octave, plucked */
                att = age < 441u ? (float)age * (1.0f / 441.0f) : 1.0f;
                o = eo_lookup(eo_wt_bs, sk_ph[v]) * sk_e[v] * att;
                sk_e[v] *= SK_EXP(0.45f);
            } else {                               /* vibes: a sine, a 4th partial, and a 4.2 Hz tremolo between half and full level */
                att = age < 265u ? (float)age * (1.0f / 265.0f) : 1.0f;
                o = eo_lookup(eo_wt_sn, sk_ph[v]);
                if (sk_e2[v] > 0.003f) {
                    sk_p2[v] += sk_inc[v] * 4.0f * bend;
                    if (sk_p2[v] >= 1.0f)
                        sk_p2[v] -= 1.0f;
                    o += 0.12f * sk_e2[v] * eo_lookup(eo_wt_sn, sk_p2[v]);
                    sk_e2[v] *= SK_EXP(0.2f);
                }
                sk_p3[v] += 4.2f / 44100.0f;
                if (sk_p3[v] >= 1.0f)
                    sk_p3[v] -= 1.0f;
                o *= sk_e[v] * att * (0.75f + 0.25f * eo_lookup(eo_wt_sn, sk_p3[v]));
                sk_e[v] *= SK_EXP(2.2f);
            }
        }
        if (sk_kind[v] != SK_PAD && sk_end[v] - age < 882u)   /* a 20 ms release before the cut, so a note that is cut off while still sounding never clicks */
            o *= (float)(sk_end[v] - age) * (1.0f / 882.0f);
        sum += o * sk_vel[v];
    }
    if (sk_bl[0] || sk_bl[1]) {                    /* the brushes: noise through a band of about 2.5 to 7.5 kHz, each hit dying away fast */
        float nz, bp;
        sk_s ^= sk_s << 13;
        sk_s ^= sk_s >> 17;
        sk_s ^= sk_s << 5;
        nz = (float)(int32_t)(sk_s >> 8) / 8388608.0f - 1.0f;
        sk_hpl += 0.30f * (nz - sk_hpl);
        bp = nz - sk_hpl;
        sk_bpl += 0.656f * (bp - sk_bpl);
        for (v = 0; v < 2u; v++)
            if (sk_bl[v]) {
                sum += sk_bpl * sk_bv[v] * sk_be[v] * (sk_bl[v] < 441u ? (float)sk_bl[v] * (1.0f / 441.0f) : 1.0f);
                sk_be[v] *= sk_bdc[v];
                sk_bl[v]--;
            }
    }
    if (st == 1u) {                                /* three echoes of the whole pad, none fed back: kept at a quarter of the rate */
        uint32_t j;
        float fr = (float)sk_q * 0.125f, ec = 0.0f;
        for (j = 0; j < 3u; j++) {
            uint32_t i0 = (sk_wr + SK_DL - ED[j]) % SK_DL, i1 = i0 + 1u >= SK_DL ? 0u : i0 + 1u;
            ec += EG[j] * ((float)sk_dl[i0] + ((float)sk_dl[i1] - (float)sk_dl[i0]) * fr);
        }
        sk_acc += sum;
        if (++sk_q >= 8u) {
            float w = sk_acc * (6000.0f / 8.0f);
            sk_q = 0u;
            sk_acc = 0.0f;
            sk_dl[sk_wr] = (int16_t)(w > 32000.0f ? 32000.0f : w < -32000.0f ? -32000.0f : w);
            if (++sk_wr >= SK_DL)
                sk_wr = 0u;
        }
        sum += ec * (1.0f / 6000.0f);
    }
    return sum;
}

/* under water (the crystal ball): everything goes through a low-pass, a 180 ms echo and a small reverb, faded in and out */
#define WF_D 7938u
#define WF_C1 1423u
#define WF_C2 1811u
#define WF_C3 2113u
static int16_t wf_d[WF_D], wf_c1[WF_C1], wf_c2[WF_C2], wf_c3[WF_C3];
static uint32_t wf_i, wf_j1, wf_j2, wf_j3;
static uint8_t eo_sleep, wf_dream;      /* (sleepy: the same buffers, a brighter and much longer wash) */
static float wf_lp, wf_lp2, wf_wet, wf_k1, wf_k2, wf_k3;   /* (the k's damp each reverb loop: the highs die first, so it never rings like metal) */
static uint8_t wf_was;
static int16_t wf_clamp(float x)
{
    return (int16_t)(x > 32000.0f ? 32000.0f : x < -32000.0f ? -32000.0f : x);
}
static float eo_underwater(float s)
{
    float x, d, r, y1, y2, y3;
    uint32_t deep;
    if (eo_water && !wf_was) {           /* going in: forget the last time's echoes */
        uint32_t k;
        for (k = 0; k < WF_D; k++)
            wf_d[k] = 0;
        for (k = 0; k < WF_C1; k++)
            wf_c1[k] = 0;
        for (k = 0; k < WF_C2; k++)
            wf_c2[k] = 0;
        for (k = 0; k < WF_C3; k++)
            wf_c3[k] = 0;
        wf_lp = wf_lp2 = wf_k1 = wf_k2 = wf_k3 = 0.0f;
    }
    if (eo_water && !wf_was)
        wf_dream = eo_sleep;
    wf_was = eo_water;
    wf_wet += ((eo_water ? 1.0f : 0.0f) - wf_wet) * (eo_water ? 0.00012f : 0.00004f);   /* in over about 0.2 s, out over 0.6 s */
    if (!eo_water && wf_wet < 0.002f) {
        wf_wet = 0.0f;
        return s;
    }
    deep = eo_water == 2u;               /* Simone's bowl in the jam: darker (about 400 Hz), and far more of the reverb */
    wf_lp += (s - wf_lp) * (wf_dream ? 0.5f : deep ? 0.055f : 0.11f);        /* about 800 Hz under water; about 5 kHz when sleepy */
    wf_lp2 += (wf_lp - wf_lp2) * (wf_dream ? 0.8f : deep ? 0.3f : 0.5f);   /* a second pole: softer still */
    x = wf_lp2;
    d = (float)wf_d[wf_i];
    wf_d[wf_i] = wf_clamp(x + d * (wf_dream ? 0.66f : deep ? 0.62f : 0.5f));
    if (++wf_i >= WF_D)
        wf_i = 0;
    y1 = (float)wf_c1[wf_j1];
    y2 = (float)wf_c2[wf_j2];
    y3 = (float)wf_c3[wf_j3];
    {
        float dk = wf_dream ? 0.2f : 0.3f;
        wf_k1 += (y1 - wf_k1) * dk;
        wf_k2 += (y2 - wf_k2) * dk;
        wf_k3 += (y3 - wf_k3) * dk;
    }
    {
        float fb = wf_dream ? 0.86f : deep ? 0.82f : 0.64f;
        wf_c1[wf_j1] = wf_clamp(x + wf_k1 * (fb + 0.02f));
        wf_c2[wf_j2] = wf_clamp(x + wf_k2 * fb);
        wf_c3[wf_j3] = wf_clamp(x + wf_k3 * (fb - 0.02f));
    }
    if (++wf_j1 >= WF_C1)
        wf_j1 = 0;
    if (++wf_j2 >= WF_C2)
        wf_j2 = 0;
    if (++wf_j3 >= WF_C3)
        wf_j3 = 0;
    r = (y1 + y2 + y3) * (1.0f / 3.0f);
    return s * (1.0f - wf_wet) + wf_wet * (x + (wf_dream ? 0.6f : deep ? 0.55f : 0.45f) * d + (wf_dream ? 0.75f : deep ? 1.0f : 0.4f) * r);
}

/* The render is two parts. Part 1 is the first core's share, part 2 the band that the second core can take (Pitch Please's chords, tune, bass, drums and
 * their reverb and echo), and part 3 is both in one pass (every other game, and one core). Each part writes only its own statics; the band hands back
 * two sample lines (rn_bc: the chord/tune sum, times the record-speed bend; rn_br: the rest) and the first core adds them in before the underwater filter. */
static volatile uint8_t eo_pop_oct;          /* Level 2: 1 while the lead doubles itself an octave up (the repeat and the last verse; never the bridge) */
static volatile uint32_t eo_rg_sk_trig, eo_rg_og_trig;   /* Level 4 (reggae): the guitar skank and the organ bubble, each struck by a count; their chords and how hard */
static volatile int32_t eo_rg_sk[3] = {-1, -1, -1}, eo_rg_og[3] = {-1, -1, -1};
static volatile float eo_rg_sk_vel, eo_rg_og_vel;
static volatile uint8_t pp_d7;               /* 1 in a bar where Level 9's D chord is major (D7, the II7): its third is F sharp, not F */
static volatile uint32_t eo_bn_gt_trig, eo_bn_fl_trig, eo_bn_rim_trig, eo_bn_sh_trig;   /* Level 9 (bossa): a guitar pluck (its chord), a flute note (-1 lets go), a rim click, a shaker */
static volatile int32_t eo_bn_gt[4] = {-1, -1, -1, -1}, eo_bn_fl = -1, eo_bn_cm = -1;
static volatile uint32_t eo_bq_hp_trig;      /* Level 10 (baroque): a harpsichord pluck */
static volatile int32_t eo_bq_hp = -1, eo_bq_vn[3] = {-1, -1, -1}, eo_bq_br[4] = {-1, -1, -1, -1};   /* the pluck's note; the lead's, the round's and the string section's notes; the brass chord (-1: silent) */
static volatile float eo_bq_hp_v;            /* the pluck's strength */
static volatile uint32_t eo_bq_vn_trig[3], eo_bq_br_trig;   /* a new note of the lead, the round, the strings; a new brass chord */
static volatile int32_t eo_bq_bs = -1;       /* Level 10: the bass's note (-1: silent) */
static volatile int32_t eo_bq_tr_up = -1, eo_bq_tr_lo = -1;   /* Level 10: a trill on the lead's note: its upper note, and the lower note of its closing turn (-1: none) */
static volatile uint32_t eo_bq_tr_trig;
static volatile float eo_bq_tr_len;          /* how long it trills, in seconds, before it settles */
static volatile uint32_t eo_bq_bs_trig;
static volatile int32_t eo_gs_org[4] = {-1, -1, -1, -1}, eo_gs_pn[4] = {-1, -1, -1, -1}, eo_gs_run = -1, eo_gs_ld = -1, eo_gs_ch[3] = {-1, -1, -1}, eo_gs_bs = -1;   /* Level 12 (gospel): the organ's chord, the piano's chord, a note of a piano run, the lead singer's note, the choir's three notes, the bass's note (-1: silent) */
static volatile uint32_t eo_gs_org_trig, eo_gs_pn_trig, eo_gs_run_trig, eo_gs_ld_trig, eo_gs_ch_trig, eo_gs_bs_trig, eo_gs_cl_trig, eo_gs_tb_trig;   /* an organ strike (the key click), a piano chord, a run note, a sung note, a choir change, a bass note, a clap, a tambourine shake */
static volatile float eo_gs_pn_v, eo_gs_tb_v, eo_gs_dyn = 0.6f;   /* the piano's strength, the tambourine's, the dynamics (the organ's swell pedal follows them) */
static volatile uint8_t eo_gs_fast, eo_gs_vow;   /* the Leslie: 0 slow (chorale), 1 fast (tremolo); the choir's vowel: 0 ooh, 1 ah */
static volatile int32_t eo_vg_pad[4] = {-1, -1, -1, -1}, eo_vg_ld = -1, eo_vg_bs = -1, eo_vg_pl = -1, eo_vg_ar = -1, eo_vg_bl = -1;   /* Level 14 (a Vangelis sound): the brass pad's chord, the lead's note, the bass's, a pulse note, an arpeggio note, a bell (-1: silent) */
static volatile uint32_t eo_vg_pad_trig, eo_vg_ld_trig, eo_vg_bs_trig, eo_vg_pl_trig, eo_vg_ar_trig, eo_vg_bl_trig, eo_vg_tm_trig, eo_vg_gg_trig;   /* a new chord, a sung note, a bass note, a pulse, an arpeggio note, a bell, a timpani stroke, a gong (its swell starts) */
static volatile int32_t eo_mb_bx = -1, eo_mb_th = -1, eo_mb_st[3] = {-1, -1, -1}, eo_mb_bs = -1;   /* Level 15 (music box): a tine of the music box, the theremin's note, the strings' chord, a bass note (-1: silent) */
static volatile uint32_t eo_mb_bx_trig, eo_mb_th_trig, eo_mb_st_trig, eo_mb_bs_trig, eo_mb_kk_trig, eo_mb_sn_trig, eo_mb_hh_trig;   /* a tine, a theremin note, a string chord, a bass pluck, a kick, a snare, a hat */
static volatile int32_t eo_sw_pad[3] = {-1, -1, -1}, eo_sw_ld = -1, eo_sw_bs = -1, eo_sw_ar = -1, eo_sw_tm = -1;   /* Level 16 (synthwave): the pad's chord, the lead's note, a bass sixteenth, an arpeggio note, a tom (-1: silent) */
static volatile uint32_t eo_sw_pad_trig, eo_sw_ld_trig, eo_sw_bs_trig, eo_sw_ar_trig, eo_sw_kk_trig, eo_sw_sn_trig, eo_sw_hh_trig, eo_sw_tm_trig, eo_sw_rs_trig;   /* a chord, a lead note, a bass note, an arpeggio note, a kick, a snare, a hat, a tom, a riser (its sweep starts) */
static const int8_t *volatile eo_sw_fig;     /* Level 16: this bar's figure for the lead: {start, length, note} in 48ths of the bar, ending with -1 (none: the lead rests) */
static volatile uint32_t eo_sw_fig_trig;
static volatile float eo_sw_bar_smp = 100000.0f;   /* a bar, in samples */
static volatile float eo_sw_dyn = 0.5f, eo_sw_ar_v = 1.0f, eo_sw_hh_v = 0.5f, eo_sw_sn_v = 1.0f, eo_sw_br = 0.3f, eo_sw_rs_len = 2.0f;   /* the dynamics; an arpeggio note's strength; a hat's; a snare's; the brightness (dark in minor, the sun up in major); how long a riser sweeps */
static volatile uint32_t eo_tw_bar_trig, eo_tw_dr_trig, eo_tw_bs_trig, eo_tw_rs_trig;   /* Level 18 (the Ear Olympics theme): a new bar, a sixteenth's drums, a bass note, a fresh start */
static volatile uint32_t eo_tw_fig, eo_tw_dr;   /* this bar's figure (the lead's and the brass's notes), this sixteenth's drum hits (1 kick, 2 snare, 4 hat, 8 open hat, 16 crash, 32 tom) */
static volatile int32_t eo_tw_tr;            /* the half steps this bar's figure is moved from the intro's G */
static volatile int32_t eo_tw_bs[2] = {-1, -1};   /* a bass note (the pulse) and its octave layer, -1 none */
static volatile float eo_tw_bsv[2], eo_tw_bl, eo_tw_hv = 0.5f, eo_tw_bar_smp = 100000.0f;   /* their strengths, their length (ms), a hat's strength, a bar in samples */
static volatile float eo_tw_vol[4] = {0.6f, 0.5f, 0.4f, 0.5f};   /* each part's level (lead, brass, bass, drums) */
static volatile uint8_t eo_tw_mute, eo_tw_swell;   /* the help ladder's thin bar (no lead or brass); the brass swell under the climb */
static volatile float eo_mb_flt = 0.3f, eo_mb_chop = 1.0f;   /* Level 15, after DJ Shadow: the DJ filter on the "sampled" loop (0 muffled, 1 open), and the chop gate (0 cuts the sample off) */
static volatile float eo_mb_dyn = 0.4f, eo_mb_bx_v = 1.0f, eo_mb_hh_v, eo_mb_sn_v, eo_mb_wind = 1.0f, eo_mb_crk = 0.3f;   /* the dynamics; a tine's strength; a hat's, a snare's; the music box's speed (it winds down in the bridge); the vinyl crackle's level */
static volatile float eo_vg_dyn = 0.5f, eo_vg_tm_v = 1.0f, eo_vg_gg_len = 2.0f, eo_vg_ar_v = 1.0f, eo_vg_ar_dk = 0.99985f;   /* (and an arpeggio note's strength and how long it rings: the low note of each figure rings longest) */   /* the dynamics; the timpani stroke's strength; how long the gong swells before it strikes (s) */
static volatile float eo_bq_br_g = 1.0f, eo_bq_br_att = 0.0005f, eo_bq_br_rel = 0.00025f, eo_bq_br_brt = 0.0f, eo_bq_dyn_k = 0.00006f;   /* the brass section's loudness, how fast it starts and stops (Level 13 plays it as strings, short and bright), the dynamics' speed (Level 13's are terraced: they change at once) */
static volatile float eo_bq_br_int = 0.5f, eo_bq_br_v = 1.0f;   /* Level 13: how hard the strings play (0: muted, quiet, soft-edged; 1: full, biting, a little gritty), and this stroke's accent */
static volatile float eo_bq_cm_g = 1.0f, eo_bq_hp_g = 1.0f, eo_bq_hp_dk = 0.99990f;   /* (and how long a pluck rings: Level 14's ring on, as with the piano's pedal down) */   /* how loud the lines under the tune are (the round or clarinet, the strings) and the harpsichord (Level 13 brings them up) */
static volatile uint8_t eo_bq_ld_fast, eo_bq_br_rebite;   /* Level 13: the lead moves fast (a solo violin's runs), with no glide; the brass section (as strings) bites again on every new stroke, even of the same chord (the motor) */
/* (above:) the brass's loudness (Level 11's pahs are louder than Level 10's pad) */
static volatile float eo_bq_dyn = 0.5f;      /* Level 10: the dynamics, 0 (very soft) to 1 (full): the phrases swell and fall back */   /* (eo_bn_cm: the counter-melody's note, -1 none) */
static volatile float eo_bn_gt_v, eo_bn_sh_v, eo_bn_gt_mute;   /* (eo_bn_gt_mute: 0 open, ringing and brighter; 1 palm-muted, short and dark) */
static volatile uint32_t eo_ds_bs_trig, eo_ds_ar_trig, eo_ds_hh_trig, eo_ds_cp_trig;   /* Level 8 (disco): a bass sixteenth, an arpeggio note, a hat (closed or open), a clap */
static volatile int32_t eo_ds_bs_n, eo_ds_ar_n, eo_ds_pd[3] = {-1, -1, -1};
static volatile float eo_ds_bs_acc, eo_ds_sweep, eo_ds_pd_vol, eo_ds_hh_v;
static volatile uint8_t eo_ds_hh_open;
static volatile uint32_t eo_st_rh_trig, eo_st_so_trig, eo_st_th_trig;   /* Level 7 (storm): a Rhodes chord (its notes, how hard, how long), the Rhodes solo's next note (-1 lets go), a thunderclap */
static volatile int32_t eo_st_rh[4] = {-1, -1, -1, -1}, eo_st_so = -1;
static volatile float eo_st_rh_v, eo_st_th_v;
static volatile uint32_t eo_st_rh_len;
static volatile uint32_t eo_st_sw_trig, eo_st_sw_len;   /* Level 7: a brush swell (rubbed, rising into the downbeat), and how long, in samples */
static volatile uint32_t eo_st_ride_trig;    /* Level 7: a ride cymbal hit (how hard) in place of the closed hat */
static volatile float eo_st_ride_v;
static volatile uint8_t eo_st_rain;          /* 1 while it rains (all through Level 7), louder in the bridge (2) */
static volatile int32_t eo_dr_sol[3] = {-1, -1, -1};   /* Level 6's bridge: a Solina string ensemble holds the chord */
static volatile float eo_dr_sol_vol;
static volatile float eo_md_k = 1.0f;       /* the medley: a low-pass over the songs' own voices (1 open; smaller darker), to ease the rock in and out */
static volatile uint8_t eo_ppchk;            /* 1 during the sound check: its own plain sound (a soft organ pad on the chords), whatever level you are on */
static volatile uint32_t eo_rk_gt_trig, eo_rk_tap_trig, eo_rk_cr_trig;   /* Level 5 (rock): a guitar pluck (its notes, palm-muted or open, how hard), a tapped run (its chord, its speed), a crash */
static volatile int32_t eo_rk_gt[3] = {-1, -1, -1}, eo_rk_tap[3];
static volatile uint8_t eo_rk_mute;
static volatile float eo_rk_gvel, eo_rk_crv;
static volatile uint32_t eo_rk_tap_gap;
static volatile uint32_t eo_rk_sy_trig;      /* Level 5: the Cars-style synth riff (a hard-sync lead): a note, struck short */
static volatile int32_t eo_rk_sy_note;
static volatile uint32_t eo_rk_so_trig;      /* Level 5's guitar solo (the bridge): a note (-1 lets go), and 0 picked, 1 bent up into, 2 dived down from */
static volatile int32_t eo_rk_so_note = -1;
static volatile uint8_t eo_rk_so_fl;
#define KS_N 800u
static float eo_ks[3][KS_N] PLAT_POOL;       /* the guitar's three strings (a plucked-string model: a delay line, a filter in its loop) */
static volatile uint8_t eo_rg_horn;          /* 1: reggae's horn section plays the tune (trumpet on it, sax a third under, trombone an octave under) */
static volatile int32_t eo_rg_hn[3] = {-1, -1, -1};
static volatile uint8_t eo_rg_dub;           /* 1: reggae's bridge: the tape echo is on (a dotted-eighth echo that feeds back on itself, wobbling) */
static volatile uint32_t eo_rg_spr_trig;     /* a spring splash: the next hit goes into the spring reverb */
static volatile uint32_t eo_rg_td_len;       /* the tape echo's time, in samples at half rate (a dotted eighth) */
#define TD_N 13000u
static int16_t eo_td_buf[TD_N] PLAT_POOL;    /* the tape echo (half rate, 26 KB in the big-buffer pool) */
#define SP_N 1500u
static float eo_sp_buf[SP_N] PLAT_POOL, eo_sp_ap[3][128] PLAT_POOL;   /* the spring reverb: a tank and three dispersing all-passes (the "boing") */
static volatile uint8_t eo_rg_throw;         /* 1: a dub throw: the skank and the cross-stick go into a long echo that keeps repeating */
static volatile uint32_t eo_vc_trig, eo_clap_trig, eo_dv_trig;   /* Level 3: a vocoder chant hit (its note and vowel), a handclap (how hard), a dive-bomb */
static volatile int32_t eo_vc_note;
static volatile uint32_t eo_vc_vow;
static volatile float eo_clap_vel;
static const float PP_VW[4][2] = {{300.0f, 870.0f}, {730.0f, 1090.0f}, {270.0f, 2290.0f}, {570.0f, 840.0f}};   /* vowels (oo, ah, ee, oh): the two formants, Hz */
static float pp_clap_env(float t)             /* a handclap's level t seconds in: two quick slaps and a short airy tail */
{
    if (t < 0.0f)
        return 0.0f;
    if (t < 0.022f) {
        float lt = t < 0.011f ? t * (1.0f / 0.011f) : (t - 0.011f) * (1.0f / 0.011f);
        return (1.0f - lt) * (1.0f - lt) * 0.8f;
    }
    if (t < 0.14f) {
        float lt = (t - 0.022f) * (1.0f / 0.118f);
        return (1.0f - lt) * (1.0f - lt) * (1.0f - lt);
    }
    return 0.0f;
}
static volatile uint32_t eo_mg_trig;         /* Level 3: a Bernie Worrell-style sustained synth line (a note that scoops in, then a deep vibrato): its note and how long it lasts, in ms */
static volatile int32_t eo_mg_note;
static volatile uint32_t eo_mg_ms;
static volatile float eo_mg_depth;           /* how deep the vibrato goes (1 normal; the vamp's line, the first one you hear, is the most exaggerated) */
static volatile uint8_t eo_fk_soup;          /* Level 3's bridge: 1 turns the sustained sounds soupy (a deep reverb and echo, the highs shaved off) */
static volatile uint32_t eo_chant_trig;      /* Level 2: the "take a chance" chant (two sixteenths and an eighth, twice): its note and the length of a sixteenth, in samples */
static volatile int32_t eo_chant_note, eo_chant_note2, eo_chant_note3;   /* the chant is two notes at once (C+E over C, C+F over F), and the whole G triad (D, G, B) over G: the cadence; note 3 is -1 when there is none */
static volatile float eo_chant_vol;
static volatile uint32_t eo_chant_reps;      /* how many times the figure goes round (2: beats 3 and 4; 4: the whole bar) */
static volatile uint32_t eo_chant_s16;
static volatile uint32_t eo_harp_trig;       /* Level 2: counts the harp glissandos; each runs eo_harp_n notes up the C major scale from eo_harp_start, eo_harp_gap samples apart */
static volatile int32_t eo_harp_start;
static volatile uint32_t eo_harp_n, eo_harp_gap;
static volatile float eo_harp_vel;
static int32_t pp_scale_step(int32_t note, int32_t dir)   /* the next note up (dir 1) or down (-1) the C major scale */
{
    static const int8_t D[7] = {0, 2, 4, 5, 7, 9, 11};
    int32_t oc = note / 12, pc = note % 12, k;
    for (k = 0; k < 6 && D[k] < pc; k++) {
    }
    k += dir;
    while (k >= 7) {
        k -= 7;
        oc++;
    }
    while (k < 0) {
        k += 7;
        oc--;
    }
    return oc * 12 + D[k];
}
static float rn_pre[APP_BLOCK] PLAT_POOL, rn_gfs[APP_BLOCK] PLAT_POOL, rn_bnd[APP_BLOCK] PLAT_POOL, rn_bc[APP_BLOCK] PLAT_POOL, rn_br[APP_BLOCK] PLAT_POOL;
static float eo_rv2[3][RV_N] PLAT_POOL, eo_rv2_lp[3];   /* the band's own reverb (the reverb is a sum, so two of them add up to the one) */
static uint32_t eo_rv2_i[3];
static uint32_t rn_n, rn_q12, rn_split;   /* (rn_split counts the blocks whose band went to the second core: the host tests read it) */
static void rend_job(uint32_t arg);
static float rg_rs, rg_ds, rg_thr, rg_rim, md_lp, rm_ph2;    /* reggae: the reverb and echo sends (a sample late), the throw's level, the cross-stick's last sample, the melodica's breath */   /* (file scope: the reggae voices' own function reads and sets them) */
static void __attribute__((noinline)) pp_voice_reggae(float *o_fkm, float pp_lp_b, float bend)   /* one sample of Level 4's own voices (its own function: the render had grown too long for the FM-1's compiler) */
{
    float fkm = 0.0f;
    static PLAT_POOL uint32_t sk_seen, og_seen;
    static PLAT_POOL float sk_inc[3], sk_ph[3], sk_vel, sk_hl, sk_lp, og_inc[3], og_ph[3], og_vel, og_rot, og_pc;   /* reggae: the skank, the organ */
    static float sk_age = 9.0f, og_age = 9.0f;
    static PLAT_POOL uint32_t hn_seen;
    static PLAT_POOL float hn_lev, hn_br, hn_p1[3], hn_p2[3], hn_l1, hn_l2;   /* reggae's horns */
    static PLAT_POOL uint32_t td_w, sp_seen, sp_i, sp_api[3];
    static PLAT_POOL uint8_t td_ok, td_ph;
    static PLAT_POOL float td_acc, td_lp, td_hp, td_out, td_wob, td_dv, td_gate, sp_gate, sp_lp, sp_out;
      uint32_t k;
      float o = 0.0f, ds = 0.0f, rs = 0.0f;
      if (sk_seen != eo_rg_sk_trig) {
          sk_seen = eo_rg_sk_trig;
          sk_age = 0.0f;
          sk_vel = eo_rg_sk_vel;
          for (k = 0; k < 3u; k++)
              sk_inc[k] = eo_rg_sk[k] >= 0 ? eo_note_inc(eo_rg_sk[k]) : 0.0f;
      }
      if (sk_age < 0.075f) {
          float u = 1.0f - sk_age * (1.0f / 0.075f), x = 0.0f, hp;
          for (k = 0; k < 3u; k++) {
              sk_ph[k] += sk_inc[k] * (k == 1u ? 1.003f : 1.0f);
              sk_ph[k] -= (float)(int32_t)sk_ph[k];
              x += eo_lookup(eo_wt_saw, sk_ph[k]);
          }
          sk_hl += 0.22f * (x - sk_hl);            /* (the low end taken off: a thin, chopped guitar) */
          hp = x - sk_hl;
          sk_lp += 0.55f * (hp - sk_lp);
          o = sk_lp * (sk_age < 0.0015f ? sk_age * 666.0f : 1.0f) * u * u * sk_vel * 0.15f;
          fkm += o;
          ds += o;
          rs += o * 0.5f;
          sk_age += 1.0f / 44100.0f;
      }
      if (og_seen != eo_rg_og_trig) {
          og_seen = eo_rg_og_trig;
          og_age = 0.0f;
          og_vel = eo_rg_og_vel;
          og_pc = 1.0f;
          for (k = 0; k < 3u; k++)
              og_inc[k] = eo_rg_og[k] >= 0 ? eo_note_inc(eo_rg_og[k]) : 0.0f;
      }
      og_rot += 6.4f / 44100.0f;
      if (og_rot >= 1.0f)
          og_rot -= 1.0f;
      if (og_age < 0.16f) {
          float env = (og_age < 0.003f ? og_age * 333.0f : 1.0f) * (og_age > 0.10f ? 1.0f - (og_age - 0.10f) * (1.0f / 0.06f) : 1.0f), x = 0.0f, rot = fm_sinf(6.2831853f * og_rot);
          og_pc *= 0.9993f;
          for (k = 0; k < 3u; k++) {
              float p, q2, q3, q4;
              if (og_inc[k] <= 0.0f)
                  continue;
              p = og_ph[k] + og_inc[k] * (1.0f + 0.0018f * rot);
              p -= (float)(int32_t)p;
              og_ph[k] = p;
              q2 = p * 2.0f;
              q2 -= (float)(int32_t)q2;
              q3 = p * 3.0f;
              q3 -= (float)(int32_t)q3;
              q4 = p * 4.0f;
              q4 -= (float)(int32_t)q4;
              x += eo_lookup(eo_wt_sn, p) + 0.8f * eo_lookup(eo_wt_sn, q2) + (0.45f + 0.6f * og_pc) * eo_lookup(eo_wt_sn, q3) + 0.3f * eo_lookup(eo_wt_sn, q4);
          }
          fkm += x * env * (1.0f + 0.14f * rot) * og_vel * 0.045f;
          og_age += 1.0f / 44100.0f;
      }
      {                                /* the bridge's tape echo: a dotted eighth that feeds back on itself, each repeat darker, the tape wowing; and a spring reverb splashed on random hits */
          float in, fb;
          static const uint8_t APL[3] = {67u, 101u, 127u};
          if (!td_ok) {
              uint32_t q;
              for (q = 0; q < TD_N; q++)
                  eo_td_buf[q] = 0;
              for (q = 0; q < SP_N; q++)
                  eo_sp_buf[q] = 0.0f;
              for (q = 0; q < 3u * 128u; q++)
                  eo_sp_ap[q / 128u][q % 128u] = 0.0f;
              td_ok = 1;
          }
          td_dv += ((float)eo_rg_dub - td_dv) * (eo_rg_dub ? 0.0005f : 0.00003f);
          td_gate += ((eo_rg_dub ? 1.0f : 0.0f) - td_gate) * 0.002f;
          in = (ds + rg_rim * 1.4f + pp_lp_b * 0.35f) * td_gate;
          td_acc += in;
          if (++td_ph >= 2u) {
              float rp, fr, y, v2;
              uint32_t i0, i1, d = eo_rg_td_len < TD_N - 64u ? eo_rg_td_len : TD_N - 64u;
              td_ph = 0;
              td_wob += 0.55f / 22050.0f;
              if (td_wob >= 1.0f)
                  td_wob -= 1.0f;
              rp = (float)td_w + (float)TD_N - (float)d - 14.0f * (1.0f + fm_sinf(6.2831853f * td_wob));
              i0 = (uint32_t)rp;
              fr = rp - (float)i0;
              i0 %= TD_N;
              i1 = i0 + 1u >= TD_N ? 0u : i0 + 1u;
              y = ((float)eo_td_buf[i0] + ((float)eo_td_buf[i1] - (float)eo_td_buf[i0]) * fr) * (1.0f / 8192.0f);
              td_lp += 0.30f * (y - td_lp);            /* each pass darker, */
              td_hp += 0.02f * (td_lp - td_hp);        /* and thinner at the bottom */
              td_out = td_lp - td_hp;
              fb = 0.30f + 0.55f * td_dv;              /* (the bridge: about 0.85, a long dub tail; it lets go slowly after) */
              v2 = td_acc * 0.5f + td_out * fb;
              v2 = v2 > 1.8f ? 1.8f : v2 < -1.8f ? -1.8f : v2;   /* (a tape's soft ceiling: it can never run away) */
              eo_td_buf[td_w] = (int16_t)(v2 * 8192.0f);
              td_acc = 0.0f;
              if (++td_w >= TD_N)
                  td_w = 0;
          }
          fkm += td_out * 1.2f;
          if (sp_seen != eo_rg_spr_trig) {
              sp_seen = eo_rg_spr_trig;
              sp_gate = 1.0f;
          }
          sp_gate *= 0.99985f;
          {                            /* the spring: dispersing all-passes (the chirp), then a tank that rings and drips */
              float x = (ds + rg_rim * 1.5f) * (sp_gate > 0.05f ? sp_gate : 0.0f) + sp_lp * 0.78f;
              uint32_t q;
              for (q = 0; q < 3u; q++) {
                  float z = eo_sp_ap[q][sp_api[q]], o = z - 0.62f * x;
                  eo_sp_ap[q][sp_api[q]] = x + 0.62f * o;
                  if (++sp_api[q] >= APL[q])
                      sp_api[q] = 0;
                  x = o;
              }
              sp_out = eo_sp_buf[sp_i];
              eo_sp_buf[sp_i] = x > 2.0f ? 2.0f : x < -2.0f ? -2.0f : x;
              if (++sp_i >= SP_N - 150u + (uint32_t)(60.0f * td_wob))
                  sp_i = 0;
              sp_lp += 0.4f * (sp_out - sp_lp);
              fkm += (sp_out - 0.5f * sp_lp) * 2.2f;
          }
      }
      {                                /* the horns: three parts in harmony, each two slightly apart saws, a bright blat at the front of each note that mellows */
          float tg = (eo_rg_horn && eo_rg_hn[0] >= 0) ? 1.0f : 0.0f;
          hn_lev += (tg - hn_lev) * (tg > hn_lev ? 0.004f : 0.0012f);
          if (hn_seen != eo_mtrig) {
              hn_seen = eo_mtrig;
              hn_br = 1.0f;
          }
          hn_br *= 0.9998f;
          if (hn_lev > 0.0005f) {
              float xh = 0.0f, a;
              uint32_t k;
              static const float HG[3] = {1.0f, 0.75f, 0.85f};
              for (k = 0; k < 3u; k++) {
                  float inc;
                  if (eo_rg_hn[k] < 0)
                      continue;
                  inc = eo_note_inc(eo_rg_hn[k]);
                  hn_p1[k] += inc;
                  hn_p2[k] += inc * 1.005f;
                  hn_p1[k] -= (float)(int32_t)hn_p1[k];
                  hn_p2[k] -= (float)(int32_t)hn_p2[k];
                  xh += (eo_lookup(eo_wt_saw, hn_p1[k]) + eo_lookup(eo_wt_saw, hn_p2[k])) * HG[k];
              }
              a = 0.10f + 0.30f * hn_br;
              hn_l1 += a * (xh - hn_l1);
              hn_l2 += a * (hn_l1 - hn_l2);
              fkm += hn_l2 * hn_lev * 0.05f;
              rs += hn_l2 * hn_lev * 0.02f;
              ds += hn_l2 * hn_lev * 0.03f;
          }
      }
      rg_thr += ((float)eo_rg_throw - rg_thr) * (eo_rg_throw ? 0.002f : 0.00004f);   /* a throw opens fast and lets go slowly: the repeats ring on */
      rg_ds = (ds + rg_rim) * (0.15f + 1.4f * rg_thr);
      rg_rs = rs + rg_rim * (0.4f + 1.2f * rg_thr);
    *o_fkm += fkm;
    (void)bend;
}
static void __attribute__((noinline)) pp_voice_bossa(float *o_fkm, float *o_rs, float *o_ds)   /* one sample of bossa's own voices (its own function: the render had grown too long for the FM-1's compiler) */
{
    float fkm = 0.0f, rg_rs = 0.0f, rg_ds = 0.0f;
    static PLAT_POOL uint32_t bg_seen, bf_seen, br_seen, bh_seen, bg_rr;
    static uint32_t bn_s = 0xB055Au;
    static PLAT_POOL float bg_ph[8], bg_inc[8], bg_e[8], bg_lp, bf_ph, bf_inc, bf_tinc, bf_lev, bf_vib, bf_nl, bf_nb, bf_age, br_ph, br_ph2, bh_v, bh_l, bh_l2;   /* bossa: the guitar, the flute, the rim, the shaker */
    static float br_age = 9.0f, bh_age = 9.0f;
    static PLAT_POOL uint8_t bf_on;
    static PLAT_POOL float cm_inc, cm_tinc, cm_lev, cm_p1, cm_p2, cm_l1, cm_l2, cm_vib;   /* bossa: the counter-melody */
    static PLAT_POOL float bf_br, bg_fc[8], bg_vl[8];   /* bossa guitar: each pluck's decay, filter and its state */
    static float bg_dk[8] = {0.999f, 0.999f, 0.999f, 0.999f, 0.999f, 0.999f, 0.999f, 0.999f};
    static PLAT_POOL uint32_t bk_w[8], bk_len[8];
    static PLAT_POOL float bk_fr[8], bk_prev[8], bk_lp[8], bk_on[8];   /* bossa: the nylon strings (plucked-string models) */
    {
      uint32_t k;
      float gx = 0.0f;
      if (bg_seen != eo_bn_gt_trig) {      /* a pluck of the chord (the fingers), a hair apart from the bottom up, like a thumb and three fingers */
          bg_seen = eo_bn_gt_trig;
          for (k = 0; k < 4u; k++) {
              uint32_t v;
              if (eo_bn_gt[k] < 0)
                  continue;
              v = bg_rr++ & 7u;
              bg_inc[v] = eo_note_inc(eo_bn_gt[k]);
              bg_ph[v] = -0.35f * (float)k;    /* (a negative phase holds the note back a little: a roll of a few ms) */
              bg_e[v] = eo_bn_gt_v;
              bg_dk[v] = 0.999925f - 0.00009f * eo_bn_gt_mute;   /* (half way between always half-muted and the full palm: open rings about a third of a second, muted about a sixth) */
              bg_fc[v] = 0.425f - 0.20f * eo_bn_gt_mute;          /* (open: a little brighter; muted: a little dark) */
          }
      }
      for (k = 0; k < 8u; k++) {               /* the plucks: palm-muted, pizzicato: a soft tone that is gone in about a tenth of a second */
          float p, q2;
          if (bg_e[k] < 0.002f)
              continue;
          bg_ph[k] += bg_inc[k];
          if (bg_ph[k] < 0.0f)
              continue;
          p = bg_ph[k] - (float)(int32_t)bg_ph[k];
          bg_ph[k] = p;
          q2 = p * 2.0f;
          q2 -= (float)(int32_t)q2;
          bg_vl[k] += bg_fc[k] * ((eo_lookup(eo_wt_tri, p) + 0.3f * bg_e[k] * eo_lookup(eo_wt_sn, q2)) * bg_e[k] - bg_vl[k]);   /* (each pluck through its own filter: how much the palm mutes it) */
          gx += bg_vl[k];
          bg_e[k] *= bg_dk[k];
      }
      (void)bk_w;
      (void)bk_len;
      (void)bk_fr;
      (void)bk_prev;
      (void)bk_lp;
      (void)bk_on;
      bg_lp += 0.6f * (gx - bg_lp);
      fkm += bg_lp * 0.09f;
      rg_rs += bg_lp * 0.02f;
      if (bf_seen != eo_bn_fl_trig) {      /* the flute: legato, a little scoop into each note */
          bf_seen = eo_bn_fl_trig;
          if (eo_bn_fl >= 0) {
              bf_tinc = eo_note_inc(eo_bn_fl);
              if (!bf_on || bf_inc <= 0.0f)
                  bf_inc = bf_tinc;
              bf_on = 1;
              bf_age = 0.0f;
              bf_br = 1.0f;
          } else {
              bf_on = 0;
          }
      }
      bf_lev += ((bf_on ? 1.0f : 0.0f) - bf_lev) * (bf_on ? 0.004f : 0.002f);
      if (bf_lev > 0.0005f) {
          float nzf, x, vb;
          bf_inc += (bf_tinc - bf_inc) * 0.003f;
          bf_vib += 5.0f / 44100.0f;
          if (bf_vib >= 1.0f)
              bf_vib -= 1.0f;
          vb = 1.0f + (bf_age > 0.25f ? 0.004f : 0.0f) * fm_sinf(6.2831853f * bf_vib);
          bf_ph += bf_inc * vb;
          bf_ph -= (float)(int32_t)bf_ph;
          bn_s ^= bn_s << 13;
          bn_s ^= bn_s >> 17;
          bn_s ^= bn_s << 5;
          nzf = (float)(int32_t)(bn_s >> 8) / 8388608.0f - 1.0f;
          bf_nl += 0.3f * (nzf - bf_nl);
          bf_nb += 0.05f * (bf_nl - bf_nb);
          x = eo_lookup(eo_wt_sn, bf_ph) + 0.08f * eo_lookup(eo_wt_tri, bf_ph) + (bf_nl - bf_nb) * (0.04f + 0.6f * bf_br);   /* (a breath: a puff at the start of each note that dies away fast, then only a trace) */
          bf_br *= 0.9992f;
          fkm += x * bf_lev * 0.055f;
          rg_rs += x * bf_lev * 0.03f;
          bf_age += 1.0f / 44100.0f;
      }
      {                                /* the counter-melody: a soft bowed line (two saws a hair apart, dark, a slow swell and a gentle vibrato), long notes under the flute */
          float tg = eo_bn_cm >= 0 ? 1.0f : 0.0f;
          if (eo_bn_cm >= 0) {
              cm_tinc = eo_note_inc(eo_bn_cm);
              if (cm_inc <= 0.0f || cm_lev < 0.01f)
                  cm_inc = cm_tinc;
          }
          cm_lev += (tg - cm_lev) * (tg > cm_lev ? 0.00012f : 0.0003f);
          if (cm_lev > 0.0005f) {
              float x, vb;
              cm_inc += (cm_tinc - cm_inc) * 0.0008f;   /* (it slides gently from note to note) */
              cm_vib += 4.8f / 44100.0f;
              if (cm_vib >= 1.0f)
                  cm_vib -= 1.0f;
              vb = 1.0f + 0.003f * fm_sinf(6.2831853f * cm_vib);
              cm_p1 += cm_inc * vb;
              cm_p2 += cm_inc * vb * 1.004f;
              cm_p1 -= (float)(int32_t)cm_p1;
              cm_p2 -= (float)(int32_t)cm_p2;
              x = eo_lookup(eo_wt_saw, cm_p1) + eo_lookup(eo_wt_saw, cm_p2);
              cm_l1 += 0.10f * (x - cm_l1);
              cm_l2 += 0.10f * (cm_l1 - cm_l2);
              fkm += cm_l2 * cm_lev * 0.045f;
              rg_rs += cm_l2 * cm_lev * 0.03f;
          }
      }
      if (br_seen != eo_bn_rim_trig) {
          br_seen = eo_bn_rim_trig;
          br_age = 0.0f;
      }
      if (br_age < 0.05f) {           /* the rim: the clave's woody click */
          float e = 1.0f - br_age * 20.0f;
          br_ph += 1750.0f / 44100.0f;
          br_ph2 += 560.0f / 44100.0f;
          br_ph -= (float)(int32_t)br_ph;
          br_ph2 -= (float)(int32_t)br_ph2;
          fkm += (fm_sinf(6.2831853f * br_ph) * e * e * e * 0.6f + fm_sinf(6.2831853f * br_ph2) * e * e * 0.5f) * 0.36f;
          br_age += 1.0f / 44100.0f;
      }
      if (bh_seen != eo_bn_sh_trig) {
          bh_seen = eo_bn_sh_trig;
          bh_age = 0.0f;
          bh_v = eo_bn_sh_v;
      }
      if (bh_age < 0.06f) {           /* the shaker: a soft swish of high noise that rises and falls */
          float e = bh_age < 0.015f ? bh_age * 66.0f : 1.0f - (bh_age - 0.015f) * 22.2f, nzs;
          bn_s ^= bn_s << 13;
          bn_s ^= bn_s >> 17;
          bn_s ^= bn_s << 5;
          nzs = (float)(int32_t)(bn_s >> 8) / 8388608.0f - 1.0f;
          bh_l += 0.55f * (nzs - bh_l);
          bh_l2 += 0.25f * (bh_l - bh_l2);
          fkm += (bh_l - bh_l2) * e * bh_v * 0.13f;
          bh_age += 1.0f / 44100.0f;
      }
    }
    *o_fkm += fkm;
    *o_rs += rg_rs;
    *o_ds += rg_ds;
    (void)rg_ds;
}

static float pp_gs_nz(uint32_t *st)          /* a white-noise sample, -1 to 1 */
{
    *st ^= *st << 13;
    *st ^= *st >> 17;
    *st ^= *st << 5;
    return (float)(int32_t)(*st >> 8) / 8388608.0f - 1.0f;
}
static void __attribute__((noinline)) pp_voice_baroque(float *o_fkm, float *o_rs)   /* one sample of Level 10's own voices (a Switched-On Bach sound: each part its own clean synth voice, played with dynamics, swells and vibrato) */
{
    float fkm = 0.0f, rs = 0.0f, dy;
    static PLAT_POOL uint32_t hp_seen, hp_rr, vn_seen[3], bs_seen, br_seen;
    static PLAT_POOL float hp_ph[6], hp_inc[6], hp_e[6], hp_a[6], hp_fe[6], hp_l[6], hp_b[6];
    static float dyn = 0.5f;
    static PLAT_POOL float vn_inc[3], vn_tinc[3], vn_lev[3], vn_p1[3], vn_p2[3], vn_p3[3], vn_l[3], vn_b[3], vn_fe[3], vn_vib[3], vn_age[3];
    static PLAT_POOL float br_p1[4], br_p2[4], br_inc[4], br_lev[4], br_l[4], br_b[4], br_age[4], br_rz;
    static float br_int = 0.3f;
    static uint32_t br_nz = 0x3B1D7u;
    static int32_t br_n[4] = {-1, -1, -1, -1};
    static PLAT_POOL uint32_t tr_seen;
    static PLAT_POOL float tr_next, tr_d, tr_len, tr_ui, tr_mi, tr_li, br_bt[4], br_bs[4];
    static float tr_t = 9.0f;
    static PLAT_POOL uint8_t tr_on, tr_up;
    static PLAT_POOL float bs_inc, bs_tinc, bs_lev, bs_ph, bs_ph2, bs_l1, bs_l2, bs_fe, bs_age, bs_vib;
    uint32_t k;
    dyn += (eo_bq_dyn - dyn) * eo_bq_dyn_k;   /* (the dynamics move smoothly: a crescendo, never a step; Level 13's step, as baroque echoes do) */
    dy = dyn;
    if (hp_seen != eo_bq_hp_trig) {          /* a pluck of the arpeggio */
        hp_seen = eo_bq_hp_trig;
        if (eo_bq_hp >= 0) {
            uint32_t v = hp_rr++ % 6u;
            hp_inc[v] = eo_note_inc(eo_bq_hp);
            hp_e[v] = eo_bq_hp_v;
            hp_a[v] = 0.0f;
            hp_fe[v] = 1.0f;
        }
    }
    {
        float hx = 0.0f;
        for (k = 0; k < 6u; k++) {           /* the arpeggio: a saw through a clean low-pass that closes after the pluck; brighter when the music is louder */
            float x, fc, f, hi;
            if (hp_e[k] < 0.001f)
                continue;
            hp_ph[k] += hp_inc[k];
            hp_ph[k] -= (float)(int32_t)hp_ph[k];
            x = eo_lookup(eo_wt_saw, hp_ph[k]);
            fc = (300.0f + 2800.0f * hp_fe[k] * hp_e[k]) * (0.55f + 0.6f * dy);
            f = fc * 1.4247e-4f;
            hp_l[k] += f * hp_b[k];
            hi = x - hp_l[k] - 0.95f * hp_b[k];
            hp_b[k] += f * hi;
            hp_a[k] += (1.0f - hp_a[k]) * 0.02f;   /* (a 1 ms start: no click) */
            hx += hp_l[k] * hp_e[k] * hp_a[k];
            hp_e[k] *= eo_bq_hp_dk;
            hp_fe[k] *= 0.99935f;
        }
        fkm += hx * 0.065f * (0.3f + 0.7f * dy) * eo_bq_hp_g;
        rs += hx * 0.008f;
    }
    for (k = 0; k < 3u; k++) {               /* the tune (0: a singing pulse lead, 2: a string section) and the round (1: a hollow synth clarinet): each long note swells a little and its vibrato blooms only as it is held */
        float tg = eo_bq_vn[k] >= 0 ? 1.0f : 0.0f, x, vb, fc, f, hi, dv, sw;
        if (vn_seen[k] != eo_bq_vn_trig[k]) {
            vn_seen[k] = eo_bq_vn_trig[k];
            if (eo_bq_vn[k] >= 0) {
                vn_tinc[k] = eo_note_inc(eo_bq_vn[k]);
                if (vn_inc[k] <= 0.0f || vn_lev[k] < 0.02f)
                    vn_inc[k] = vn_tinc[k];
                vn_fe[k] = 1.0f;
                vn_age[k] = 0.0f;
            }
        }
        if (k == 0u) {                       /* the trill: it leans on the upper note, starts slower and speeds up, slurred (one bow, no new attacks); at a cadence it closes with a turn (the note below, then home) */
            if (tr_seen != eo_bq_tr_trig) {
                tr_seen = eo_bq_tr_trig;
                if (eo_bq_tr_up >= 0 && eo_bq_vn[0] >= 0) {
                    tr_ui = eo_note_inc(eo_bq_tr_up);
                    tr_mi = eo_note_inc(eo_bq_vn[0]);
                    tr_li = eo_bq_tr_lo >= 0 ? eo_note_inc(eo_bq_tr_lo) : 0.0f;
                    tr_len = eo_bq_tr_len;
                    tr_on = 1;
                    tr_up = 1;
                    tr_t = 0.0f;
                    tr_d = 0.16f;                /* (the lean on the upper note) */
                    tr_next = tr_d;
                    vn_tinc[0] = tr_ui;
                }
            }
            if (tr_on) {
                if (eo_bq_vn[0] < 0 || vn_seen[0] != eo_bq_vn_trig[0]) {
                    tr_on = 0;
                } else if (tr_t >= tr_len) {     /* the close */
                    if (tr_li > 0.0f && tr_t < tr_len + 0.075f)
                        vn_tinc[0] = tr_li;
                    else {
                        vn_tinc[0] = tr_mi;
                        tr_on = 0;
                    }
                } else if (tr_t >= tr_next) {
                    tr_up = (uint8_t)!tr_up;
                    tr_d = tr_d > 0.075f ? 0.095f - 0.04f * (tr_t / tr_len) : 0.055f + 0.02f * (1.0f - tr_t / tr_len);   /* (slower at first, then faster) */
                    if (tr_d < 0.05f)
                        tr_d = 0.05f;
                    tr_next = tr_t + tr_d;
                    vn_tinc[0] = tr_up ? tr_ui : tr_mi;
                }
                tr_t += 1.0f / 44100.0f;
            }
        }
        vn_lev[k] += (tg - vn_lev[k]) * (tg > vn_lev[k] ? (k == 2u ? 0.0012f : 0.003f) : (k == 2u ? 0.0004f : 0.0008f));   /* (the strings bow in and let go more slowly) */
        if (vn_lev[k] < 0.0005f)
            continue;
        vn_inc[k] += (vn_tinc[k] - vn_inc[k]) * (k == 0u ? (tr_on || eo_bq_ld_fast ? 0.012f : 0.0025f) : 0.004f);   /* (a trill moves fast but smoothly, a finger, not a jump) */
        vn_vib[k] += (5.2f + 0.6f * dy) / 44100.0f;
        if (vn_vib[k] >= 1.0f)
            vn_vib[k] -= 1.0f;
        dv = vn_age[k] < 0.2f ? 0.0f : vn_age[k] > 0.8f ? 1.0f : (vn_age[k] - 0.2f) / 0.6f;
        if (k == 0u && tr_on)
            dv = 0.0f;                       /* (no vibrato while it trills) */
        vb = 1.0f + dv * (k == 0u ? 0.0065f : 0.004f) * fm_sinf(6.2831853f * vn_vib[k]);
        sw = 0.82f + 0.3f * (vn_age[k] > 0.9f ? 1.0f : vn_age[k] / 0.9f);   /* (the swell on a held note) */
        vn_p1[k] += vn_inc[k] * vb;
        vn_p1[k] -= (float)(int32_t)vn_p1[k];
        if (k == 0u) {
            float q = vn_p1[k] + 0.3f;
            q -= (float)(int32_t)q;
            x = eo_lookup(eo_wt_saw, vn_p1[k]) - eo_lookup(eo_wt_saw, q);
            fc = (700.0f + 1800.0f * vn_fe[k] + 900.0f * dv) * (0.6f + 0.6f * dy);   /* (it opens up as the note swells, and with the dynamics) */
        } else if (k == 1u) {
            vn_p2[k] += vn_inc[k] * vb * 1.002f;
            vn_p2[k] -= (float)(int32_t)vn_p2[k];
            x = eo_lookup(eo_wt_sq, vn_p1[k]) * 0.7f + eo_lookup(eo_wt_tri, vn_p2[k]) * 0.4f;
            fc = (600.0f + 700.0f * vn_fe[k] + 400.0f * dv) * (0.6f + 0.6f * dy);
        } else {                             /* the string section: three saws a little apart (a section, not one player), warm */
            vn_p2[k] += vn_inc[k] * vb * 1.004f;
            vn_p2[k] -= (float)(int32_t)vn_p2[k];
            vn_p3[k] += vn_inc[k] * vb * 0.9962f;
            vn_p3[k] -= (float)(int32_t)vn_p3[k];
            x = 0.5f * (eo_lookup(eo_wt_saw, vn_p1[k]) + eo_lookup(eo_wt_saw, vn_p2[k]) + eo_lookup(eo_wt_saw, vn_p3[k]));
            fc = (1100.0f + 500.0f * vn_fe[k] + 500.0f * dv) * (0.6f + 0.6f * dy);
        }
        f = fc * 1.4247e-4f;
        vn_l[k] += f * vn_b[k];
        hi = x - vn_l[k] - 0.85f * vn_b[k];
        vn_b[k] += f * hi;
        fkm += vn_l[k] * vn_lev[k] * sw * (0.35f + 0.65f * dy) * (k == 0u ? 0.05f : (k == 1u ? 0.036f : 0.04f) * eo_bq_cm_g);
        rs += vn_l[k] * vn_lev[k] * (k == 2u ? 0.03f : 0.012f);
        vn_fe[k] *= 0.99985f;
        vn_age[k] += 1.0f / 44100.0f;
    }
    if (br_seen != eo_bq_br_trig) {          /* a new brass chord: a voice that keeps its note just carries on (no new attack) */
        br_seen = eo_bq_br_trig;
        for (k = 0; k < 4u; k++) {
            if (eo_bq_br[k] >= 0 && (eo_bq_br[k] != br_n[k] || br_lev[k] < 0.3f || eo_bq_br_rebite)) {   /* (a new note, or the same one played again after a rest, or any new stroke on Level 13) */
                br_inc[k] = eo_note_inc(eo_bq_br[k]);
                br_age[k] = 0.0f;
                br_bt[k] = eo_bq_br_rebite ? eo_bq_br_v : 1.0f;   /* (a small bite at the start of each new note; on Level 13 as hard as the stroke is accented) */
                if (eo_bq_br_rebite && k == 0u)
                    br_rz = eo_bq_br_v;          /* (and the rosin: a scratch of the bow biting the string) */
            }
            if (eo_bq_br[k] >= 0)
                br_n[k] = eo_bq_br[k];
        }
    }
    for (k = 0; k < 4u; k++) {               /* the synth brass: two saws a little apart; the filter opens over the first tenth of a second (the brassy "bwah") and settles; a soft swell in */
        float tg = eo_bq_br[k] >= 0 ? 1.0f : 0.0f, x, fc, f, hi, op;
        br_lev[k] += (tg - br_lev[k]) * (tg > br_lev[k] ? eo_bq_br_att : eo_bq_br_rel);
        if (br_lev[k] < 0.0005f)
            continue;
        br_p1[k] += br_inc[k];
        br_p1[k] -= (float)(int32_t)br_p1[k];
        br_p2[k] += br_inc[k] * 1.003f;
        br_p2[k] -= (float)(int32_t)br_p2[k];
        x = eo_lookup(eo_wt_saw, br_p1[k]) + eo_lookup(eo_wt_saw, br_p2[k]);
        br_bs[k] += (br_bt[k] - br_bs[k]) * 0.006f;   /* (the bite rises in a few ms: an edge, not a click) */
        br_bt[k] *= 0.99965f;                /* (and is gone in about a tenth of a second: a soft sforzando, then piano) */
        op = br_bs[k];
        if (eo_bq_br_rebite) {               /* Level 13's strings: the harder they play, the brighter, the sharper the bite and the grittier the tone; soft, they are muffled */
            float it = br_int;
            fc = 200.0f + 650.0f * it + (350.0f + 3000.0f * it * it) * op;
            if (k == 0u) {
                br_int += (eo_bq_br_int - br_int) * 0.002f;
                x += pp_gs_nz(&br_nz) * br_rz * it * 1.4f;
                br_rz *= 0.985f;
            }
            x *= 1.0f + 2.2f * it;
            x = x / (1.0f + (x < 0.0f ? -x : x) * 0.5f);   /* (a soft clip: the muscle of a section digging in) */
        } else
            fc = 260.0f + 1400.0f * op + 200.0f * dy + eo_bq_br_brt;   /* (dark and soft, a little brighter in the bite) */
        f = fc * 1.4247e-4f;
        br_l[k] += f * br_b[k];
        hi = x - br_l[k] - 0.9f * br_b[k];
        br_b[k] += f * hi;
        fkm += br_l[k] * br_lev[k] * (eo_bq_br_rebite ? (0.4f + 0.6f * op) * (0.22f + 0.78f * br_int) * 0.55f : (0.55f + 0.45f * op) * (0.5f + 0.5f * dy)) * 0.0085f * eo_bq_br_g;
        rs += br_l[k] * br_lev[k] * 0.006f;
        br_age[k] += 1.0f / 44100.0f;
    }
    {   /* the bass: a warm bowed synth bass (two saws a hair apart and a triangle under them, a gentle two-stage low-pass that opens a little at each note); legato, no hard starts or stops (no clicks) */
        float tg, x, a;
        if (bs_seen != eo_bq_bs_trig) {
            bs_seen = eo_bq_bs_trig;
            if (eo_bq_bs >= 0) {
                bs_tinc = eo_note_inc(eo_bq_bs);
                if (bs_lev < 0.02f)
                    bs_inc = bs_tinc;
                bs_fe = 1.0f;
                bs_age = 0.0f;
            }
        }
        tg = eo_bq_bs >= 0 ? 1.0f : 0.0f;
        bs_lev += (tg - bs_lev) * (tg > bs_lev ? 0.002f : 0.0006f);
        if (bs_lev > 0.0005f) {
            float vb = 1.0f + (bs_age > 0.5f ? 0.0025f : 0.0f) * fm_sinf(6.2831853f * bs_vib);
            bs_inc += (bs_tinc - bs_inc) * 0.006f;   /* (a quick, smooth move between notes) */
            bs_vib += 4.8f / 44100.0f;
            if (bs_vib >= 1.0f)
                bs_vib -= 1.0f;
            bs_ph += bs_inc * vb;
            bs_ph -= (float)(int32_t)bs_ph;
            bs_ph2 += bs_inc * vb * 1.0025f;
            bs_ph2 -= (float)(int32_t)bs_ph2;
            x = 0.4f * (eo_lookup(eo_wt_saw, bs_ph) + eo_lookup(eo_wt_saw, bs_ph2)) + 0.6f * eo_lookup(eo_wt_tri, bs_ph);
            a = (220.0f + 520.0f * bs_fe + 260.0f * dy) * 1.4247e-4f * 6.2831853f;
            bs_l1 += a * (x - bs_l1);
            bs_l2 += a * (bs_l1 - bs_l2);
            fkm += bs_l2 * bs_lev * (0.82f + 0.18f * bs_fe) * (0.5f + 0.5f * dy) * 0.11f;
            bs_fe *= 0.99975f;
            bs_age += 1.0f / 44100.0f;
        }
    }
    *o_fkm += fkm;
    *o_rs += rs;
}
static void __attribute__((noinline)) pp_voice_gospel(float *o_fkm, float *o_rs)   /* one sample of Level 12's own voices: a Hammond organ through a Leslie, a gospel piano, a lead singer, a choir, a round bass, claps, a tambourine */
{
    float fkm = 0.0f, rs = 0.0f, dy;
    static PLAT_POOL uint32_t og_seen, pn_seen, rn_seen, ld_seen, ch_seen, bs_seen, cl_seen, tb_seen, pn_rr;
    static uint32_t nzs = 0x6A55E1u;
    static PLAT_POOL float les_ph, og_ph[4], og_inc[4], og_lev[4];
    static float dyn = 0.6f, swl = 0.6f, les_r = 0.8f, og_ck = 0.0f, og_pc = 0.0f;
    static PLAT_POOL float pn_ph[8], pn_inc[8], pn_e[8], pn_hm[8];
    static PLAT_POOL float ld_ph, ld_inc, ld_tinc, ld_lev, ld_age, ld_vib, ld_b1, ld_l1, ld_b2, ld_l2, ld_b3, ld_l3;
    static PLAT_POOL float ch_ph[3][2], ch_inc[3], ch_tinc[3], ch_lev[3], ch_vib, ch_b1, ch_l1, ch_b2, ch_l2;
    static float ch_f1 = 0.06f, ch_f2 = 0.12f;
    static PLAT_POOL float bs_ph, bs_inc, bs_tinc, bs_lev, bs_l1, bs_l2, bs_age;
    static PLAT_POOL float cl_b, cl_l, tb_v, tb_h, tb_ph;
    static float cl_age = 9.0f, tb_age = 9.0f;
    uint32_t k;
    dyn += (eo_gs_dyn - dyn) * 0.00006f;
    dy = dyn;
    swl += (dy - swl) * 0.0002f;             /* (the organ's swell pedal: a foot, a little slower than the band) */
    les_r += ((eo_gs_fast ? 6.6f : 0.8f) - les_r) * (eo_gs_fast ? 0.00004f : 0.000025f);   /* (the Leslie's horn speeds up and slows down over a second or two) */
    les_ph += les_r / 44100.0f;
    if (les_ph >= 1.0f)
        les_ph -= 1.0f;
    {   /* the Hammond: drawbars 16', 8', 5 1/3', 4', 2 2/3', 2' (a gospel registration: full and warm), a key click and the percussion on each strike, all through the Leslie (a swirl of loudness and pitch) */
        float s1 = fm_sinf(6.2831853f * les_ph), x = 0.0f, am = 1.0f + 0.22f * s1, pm = 1.0f + 0.0016f * fm_sinf(6.2831853f * les_ph + 1.3f);
        static const float DB[6] = {0.55f, 1.0f, 0.6f, 0.55f, 0.28f, 0.35f}, RT[6] = {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f};
        if (og_seen != eo_gs_org_trig) {
            og_seen = eo_gs_org_trig;
            for (k = 0; k < 4u; k++)
                if (eo_gs_org[k] >= 0)
                    og_inc[k] = eo_note_inc(eo_gs_org[k]) * 0.5f;   /* (the phase runs at the 16' pitch; every drawbar is a multiple of it) */
            og_ck = 1.0f;
            og_pc = 1.0f;
        }
        for (k = 0; k < 4u; k++) {
            float tg = eo_gs_org[k] >= 0 ? 1.0f : 0.0f, p;
            uint32_t d;
            og_lev[k] += (tg - og_lev[k]) * 0.004f;
            if (og_lev[k] < 0.0005f)
                continue;
            og_ph[k] += og_inc[k] * pm;
            og_ph[k] -= (float)(int32_t)og_ph[k];
            for (d = 0; d < 6u; d++) {
                p = og_ph[k] * RT[d];
                p -= (float)(int32_t)p;
                x += eo_lookup(eo_wt_sn, p) * DB[d] * og_lev[k];
            }
            p = og_ph[k] * 6.0f;             /* (the percussion: the third harmonic struck, then gone) */
            p -= (float)(int32_t)p;
            x += eo_lookup(eo_wt_sn, p) * og_pc * 0.5f * og_lev[k];
        }
        og_pc *= 0.99985f;
        x += pp_gs_nz(&nzs) * og_ck * 0.35f;   /* (the key click) */
        og_ck *= 0.993f;
        fkm += x * am * (0.35f + 0.65f * swl) * 0.011f;
        rs += x * am * 0.005f;
    }
    if (pn_seen != eo_gs_pn_trig) {          /* the piano: a chord */
        pn_seen = eo_gs_pn_trig;
        for (k = 0; k < 4u; k++)
            if (eo_gs_pn[k] >= 0) {
                uint32_t v = pn_rr++ & 7u;
                pn_inc[v] = eo_note_inc(eo_gs_pn[k]);
                pn_e[v] = eo_gs_pn_v;
                pn_hm[v] = 1.0f;
                pn_ph[v] = 0.0f;
            }
    }
    if (rn_seen != eo_gs_run_trig) {         /* the piano: a note of a church run */
        rn_seen = eo_gs_run_trig;
        if (eo_gs_run >= 0) {
            uint32_t v = pn_rr++ & 7u;
            pn_inc[v] = eo_note_inc(eo_gs_run);
            pn_e[v] = 0.75f;
            pn_hm[v] = 1.0f;
            pn_ph[v] = 0.0f;
        }
    }
    {
        float x = 0.0f;
        for (k = 0; k < 8u; k++) {           /* a bright upright: the note, its octave and twelfth, the upper ones dying first; a felt hammer's thump */
            float p, q, r;
            if (pn_e[k] < 0.001f)
                continue;
            pn_ph[k] += pn_inc[k];
            pn_ph[k] -= (float)(int32_t)pn_ph[k];
            p = pn_ph[k];
            q = p * 2.0f;
            q -= (float)(int32_t)q;
            r = p * 3.0f;
            r -= (float)(int32_t)r;
            x += (eo_lookup(eo_wt_sn, p) + (0.5f * eo_lookup(eo_wt_sn, q) + 0.22f * eo_lookup(eo_wt_sn, r)) * pn_hm[k]) * pn_e[k];
            pn_e[k] *= 0.99993f;
            pn_hm[k] *= 0.99975f;
        }
        fkm += x * (0.4f + 0.6f * dy) * 0.028f;
        rs += x * 0.012f;
    }
    {   /* the lead singer: a voice (a saw through the formants of "ah"), scooping up into each note, a vibrato that blooms on long notes */
        float tg;
        if (ld_seen != eo_gs_ld_trig) {
            ld_seen = eo_gs_ld_trig;
            if (eo_gs_ld >= 0) {
                ld_tinc = eo_note_inc(eo_gs_ld);
                ld_inc = ld_lev < 0.05f ? ld_tinc * 0.944f : ld_inc * 0.985f + ld_tinc * 0.015f;   /* (from silence: a scoop from a tone below; between notes: a slide) */
                ld_age = 0.0f;
            }
        }
        tg = eo_gs_ld >= 0 ? 1.0f : 0.0f;
        ld_lev += (tg - ld_lev) * (tg > ld_lev ? 0.0025f : 0.0007f);
        if (ld_lev > 0.0005f) {
            float dv = ld_age < 0.25f ? 0.0f : ld_age > 0.8f ? 1.0f : (ld_age - 0.25f) / 0.55f, x, h;
            ld_inc += (ld_tinc - ld_inc) * 0.0016f;
            ld_vib += 5.4f / 44100.0f;
            if (ld_vib >= 1.0f)
                ld_vib -= 1.0f;
            ld_ph += ld_inc * (1.0f + dv * 0.009f * fm_sinf(6.2831853f * ld_vib));
            ld_ph -= (float)(int32_t)ld_ph;
            x = eo_lookup(eo_wt_saw, ld_ph);
            h = x - ld_l1 - 0.16f * ld_b1;       /* (formant 1, about 700 Hz) */
            ld_b1 += 0.0995f * h;
            ld_l1 += 0.0995f * ld_b1;
            h = x - ld_l2 - 0.18f * ld_b2;       /* (formant 2, about 1150 Hz) */
            ld_b2 += 0.163f * h;
            ld_l2 += 0.163f * ld_b2;
            h = x - ld_l3 - 0.25f * ld_b3;       /* (formant 3, about 2600 Hz) */
            ld_b3 += 0.36f * h;
            ld_l3 += 0.36f * ld_b3;
            x = ld_b1 * 0.11f + ld_b2 * 0.07f + ld_b3 * 0.03f;
            fkm += x * ld_lev * (0.6f + 0.4f * dy) * (0.95f + 0.15f * dv) * 0.26f;
            rs += x * ld_lev * 0.08f;
            ld_age += 1.0f / 44100.0f;
        }
    }
    {   /* the choir: three parts, two singers each (a little apart), through one shared set of formants: "ooh" for the pads, "ah" when it sings out */
        float x = 0.0f, h, a1 = eo_gs_vow ? 0.0995f : 0.055f, a2 = eo_gs_vow ? 0.163f : 0.11f;
        if (ch_seen != eo_gs_ch_trig) {
            ch_seen = eo_gs_ch_trig;
            for (k = 0; k < 3u; k++)
                if (eo_gs_ch[k] >= 0) {
                    ch_tinc[k] = eo_note_inc(eo_gs_ch[k]);
                    if (ch_lev[k] < 0.05f)
                        ch_inc[k] = ch_tinc[k];
                }
        }
        ch_f1 += (a1 - ch_f1) * 0.0005f;
        ch_f2 += (a2 - ch_f2) * 0.0005f;
        ch_vib += 5.1f / 44100.0f;
        if (ch_vib >= 1.0f)
            ch_vib -= 1.0f;
        for (k = 0; k < 3u; k++) {
            float tg = eo_gs_ch[k] >= 0 ? 1.0f : 0.0f, vb = 1.0f + 0.004f * fm_sinf(6.2831853f * ch_vib + (float)k * 2.1f);
            ch_lev[k] += (tg - ch_lev[k]) * (tg > ch_lev[k] ? 0.0009f : 0.0005f);
            if (ch_lev[k] < 0.0005f)
                continue;
            ch_inc[k] += (ch_tinc[k] - ch_inc[k]) * 0.002f;
            ch_ph[k][0] += ch_inc[k] * vb;
            ch_ph[k][0] -= (float)(int32_t)ch_ph[k][0];
            ch_ph[k][1] += ch_inc[k] * vb * 1.006f;
            ch_ph[k][1] -= (float)(int32_t)ch_ph[k][1];
            x += (eo_lookup(eo_wt_saw, ch_ph[k][0]) + eo_lookup(eo_wt_saw, ch_ph[k][1])) * ch_lev[k];
        }
        h = x - ch_l1 - 0.2f * ch_b1;
        ch_b1 += ch_f1 * h;
        ch_l1 += ch_f1 * ch_b1;
        h = x - ch_l2 - 0.22f * ch_b2;
        ch_b2 += ch_f2 * h;
        ch_l2 += ch_f2 * ch_b2;
        x = ch_b1 * 0.07f + ch_b2 * 0.04f;
        fkm += x * (0.45f + 0.55f * dy) * 0.12f;
        rs += x * 0.05f;
    }
    {   /* the bass: round (a sine and a soft triangle, a low-pass), sliding up into the downbeats */
        float tg;
        if (bs_seen != eo_gs_bs_trig) {
            bs_seen = eo_gs_bs_trig;
            if (eo_gs_bs >= 0) {
                bs_tinc = eo_note_inc(eo_gs_bs);
                if (bs_lev < 0.05f || eo_gs_bs < 0)
                    bs_inc = bs_tinc;
                bs_age = 0.0f;
            }
        }
        tg = eo_gs_bs >= 0 ? 1.0f : 0.0f;
        bs_lev += (tg - bs_lev) * (tg > bs_lev ? 0.004f : 0.0008f);
        if (bs_lev > 0.0005f) {
            float x, a;
            bs_inc += (bs_tinc - bs_inc) * 0.003f;
            bs_ph += bs_inc;
            bs_ph -= (float)(int32_t)bs_ph;
            x = eo_lookup(eo_wt_sn, bs_ph) + 0.35f * eo_lookup(eo_wt_tri, bs_ph);
            a = (bs_age < 0.05f ? 0.2f : 0.09f);
            bs_l1 += a * (x - bs_l1);
            bs_l2 += 0.12f * (bs_l1 - bs_l2);
            fkm += bs_l2 * bs_lev * (0.6f + 0.4f * dy) * 0.12f;
            bs_age += 1.0f / 44100.0f;
        }
    }
    if (cl_seen != eo_gs_cl_trig) {
        cl_seen = eo_gs_cl_trig;
        cl_age = 0.0f;
    }
    if (cl_age < 0.12f) {                    /* the clap: a room full of hands (three quick bursts, then a short tail), around 1.2 kHz */
        float e = cl_age < 0.004f ? 1.0f : cl_age < 0.008f ? 0.5f : cl_age < 0.012f ? 0.9f : cl_age < 0.016f ? 0.45f : 0.8f * (1.0f - (cl_age - 0.016f) / 0.104f), h, n = pp_gs_nz(&nzs);
        h = n - cl_l - 0.6f * cl_b;
        cl_b += 0.17f * h;
        cl_l += 0.17f * cl_b;
        fkm += cl_b * e * e * (0.5f + 0.5f * dy) * 0.09f;
        rs += cl_b * e * 0.03f;
        cl_age += 1.0f / 44100.0f;
    }
    if (tb_seen != eo_gs_tb_trig) {
        tb_seen = eo_gs_tb_trig;
        tb_age = 0.0f;
        tb_v = eo_gs_tb_v;
    }
    if (tb_age < 0.09f) {                    /* the tambourine: jingles (bright noise, a ring) */
        float e = tb_age < 0.003f ? tb_age * 333.0f : 1.0f - (tb_age - 0.003f) / 0.087f, n = pp_gs_nz(&nzs), h;
        h = n - tb_h;
        tb_h += 0.35f * h;
        tb_ph += 7300.0f / 44100.0f;
        tb_ph -= (float)(int32_t)tb_ph;
        fkm += (h * 0.8f + h * fm_sinf(6.2831853f * tb_ph) * 0.6f) * e * e * tb_v * 0.05f;
        tb_age += 1.0f / 44100.0f;
    }
    *o_fkm += fkm * 0.78f;   /* (the whole band a little down: it is a big sound) */
    *o_rs += rs;
}
static void __attribute__((noinline)) pp_voice_vang(float *o_fkm, float *o_rs)   /* one sample of Level 14's own voices, after Vangelis: a CS-80 brass pad that swells and glides, a "Chariots" pulse, a singing lead that swoops in, a glassy sequencer arpeggio, bells, timpani, a gong swell, a deep bass; all into a big reverb. Everything stays clear of the player's notes (F3 to E4): the bass under them, the rest above */
{
    float fkm = 0.0f, rs = 0.0f, dy;
    static PLAT_POOL uint32_t pd_seen, ld_seen, bs_seen, pl_seen, ar_seen, bl_seen, tm_seen, gg_seen, pl_rr, ar_rr;
    static uint32_t nz = 335479u;
    static PLAT_POOL float pd_p1[4], pd_p2[4], pd_inc[4], pd_tinc[4], pd_lev[4], pd_age, pd_l1, pd_l2, pd_vib;
    static float dyn = 0.5f;
    static PLAT_POOL float ld_p1, ld_p2, ld_inc, ld_tinc, ld_lev, ld_age, ld_vib, ld_l1, ld_l2, ld_sw;
    static PLAT_POOL uint8_t ld_fall;
    static PLAT_POOL float bs_ph, bs_inc, bs_tinc, bs_lev, bs_l;
    static PLAT_POOL float pl_ph[4], pl_inc[4], pl_e[4], ar_ph[4], ar_inc[4], ar_e[4], ar_dk[6], ar_l[6], ar_f[6], bl_ph, bl_inc, bl_e, bl_mp;
    static PLAT_POOL float tm_ph, tm_v, gg_l, gg_b;
    static float tm_age = 9.0f, gg_age = 99.0f, gg_len = 2.0f;
    uint32_t k;
    dyn += (eo_vg_dyn - dyn) * 0.00005f;
    dy = dyn;
    if (pd_seen != eo_vg_pad_trig) {         /* a new chord: the pad's voices glide to their new notes (a CS-80's portamento), and the filter swells again */
        pd_seen = eo_vg_pad_trig;
        for (k = 0; k < 4u; k++)
            if (eo_vg_pad[k] >= 0) {
                pd_tinc[k] = eo_note_inc(eo_vg_pad[k]);
                if (pd_lev[k] < 0.05f)
                    pd_inc[k] = pd_tinc[k];
            }
        pd_age = 0.0f;
    }
    {
        float x = 0.0f, op, a, vb, pr;
        pd_vib += (4.2f + 1.2f * dy) / 44100.0f;
        if (pd_vib >= 1.0f)
            pd_vib -= 1.0f;
        pr = (pd_age > 1.6f ? 1.0f : pd_age / 1.6f) * (0.5f + 0.5f * dy);   /* (the aftertouch: he leans into each chord as it sounds, and lets up for the next) */
        vb = 1.0f + (0.0008f + 0.0045f * dy) * pr * fm_sinf(6.2831853f * pd_vib);   /* (the vibrato comes with the pressure, wider as it gets louder) */
        for (k = 0; k < 4u; k++) {
            float tg = eo_vg_pad[k] >= 0 ? 1.0f : 0.0f;
            pd_lev[k] += (tg - pd_lev[k]) * (tg > pd_lev[k] ? 0.00015f : 0.00006f);   /* (a slow swell in, a long release) */
            if (pd_lev[k] < 0.0005f)
                continue;
            pd_inc[k] += (pd_tinc[k] - pd_inc[k]) * 0.0004f;
            pd_p1[k] += pd_inc[k] * vb;
            pd_p1[k] -= (float)(int32_t)pd_p1[k];
            pd_p2[k] += pd_inc[k] * vb * 1.0045f;
            pd_p2[k] -= (float)(int32_t)pd_p2[k];
            x += (eo_lookup(eo_wt_saw, pd_p1[k]) + eo_lookup(eo_wt_saw, pd_p2[k])) * pd_lev[k];
        }
        op = pd_age < 0.5f ? pd_age / 0.5f : pd_age < 1.6f ? 1.0f - 0.45f * (pd_age - 0.5f) / 1.1f : 0.55f;   /* (the brassy swell: the filter opens over half a second, then settles) */
        a = (220.0f + (350.0f + 2200.0f * dy) * op + 1500.0f * pr * dy) * 1.4247e-4f;   /* (a one-pole's coefficient: 2 pi f over the rate; dark when soft, bright when big, opening with the pressure) */
        pd_l1 += a * (x - pd_l1);
        pd_l2 += a * (pd_l1 - pd_l2);
        fkm += pd_l2 * (0.04f + 0.96f * dy * dy) * 0.021f;   /* (a wide range: soft is really soft) */
        rs += pd_l2 * 0.03f;
        pd_age += 1.0f / 44100.0f;
    }
    {   /* the lead: two saws, a warm low-pass; it swoops up into a note from silence (the CS-80's ribbon), glides between notes, and its vibrato blooms as it is held; it swells a little on a long note */
        float tg;
        if (ld_seen != eo_vg_ld_trig) {
            ld_seen = eo_vg_ld_trig;
            if (eo_vg_ld >= 0) {
                ld_tinc = eo_note_inc(eo_vg_ld);
                ld_inc = ld_lev < 0.05f ? ld_tinc * 0.94f : ld_inc;   /* (from silence it swoops up a tone; between notes it glides) */
                ld_age = 0.0f;
                ld_fall = 0;
            } else if (ld_lev > 0.1f) {
                ld_tinc *= 0.8909f;              /* (letting go of a phrase: the ribbon drops two half steps as the note fades) */
                ld_fall = 1;
            }
        }
        tg = eo_vg_ld >= 0 ? 1.0f : 0.0f;
        ld_lev += (tg - ld_lev) * (tg > ld_lev ? 0.0015f : 0.0003f);
        if (ld_lev > 0.0005f) {
            float dv = ld_age < 0.35f ? 0.0f : ld_age > 1.1f ? 1.0f : (ld_age - 0.35f) / 0.75f, vb, x, a;
            ld_inc += (ld_tinc - ld_inc) * (ld_fall ? 0.00018f : 0.0012f);
            ld_vib += (4.7f + 1.4f * dy) / 44100.0f;   /* (the vibrato quickens as it gets louder) */
            if (ld_vib >= 1.0f)
                ld_vib -= 1.0f;
            vb = 1.0f + dv * (0.004f + 0.009f * dy) * fm_sinf(6.2831853f * ld_vib);   /* (and widens) */
            ld_p1 += ld_inc * vb;
            ld_p1 -= (float)(int32_t)ld_p1;
            ld_p2 += ld_inc * vb * 1.003f;
            ld_p2 -= (float)(int32_t)ld_p2;
            x = eo_lookup(eo_wt_saw, ld_p1) + 0.8f * eo_lookup(eo_wt_saw, ld_p2);
            ld_sw = 0.85f + 0.3f * (ld_age > 1.2f ? 1.0f : ld_age / 1.2f);
            a = (600.0f + 1800.0f * dy * dy + 1500.0f * dv * dy) * 1.4247e-4f;   /* (the held note opens up as he presses into it) */
            ld_l1 += a * (x - ld_l1);
            ld_l2 += a * (ld_l1 - ld_l2);
            fkm += ld_l2 * ld_lev * ld_sw * (0.15f + 0.85f * dy * dy) * 0.062f;
            rs += ld_l2 * ld_lev * 0.05f;
            ld_age += 1.0f / 44100.0f;
        }
    }
    {   /* the bass: deep and round (a sine and a little triangle), gliding; it holds the chord's lowest note, which is often not its root */
        float tg;
        if (bs_seen != eo_vg_bs_trig) {
            bs_seen = eo_vg_bs_trig;
            if (eo_vg_bs >= 0) {
                bs_tinc = eo_note_inc(eo_vg_bs);
                if (bs_lev < 0.05f)
                    bs_inc = bs_tinc;
            }
        }
        tg = eo_vg_bs >= 0 ? 1.0f : 0.0f;
        bs_lev += (tg - bs_lev) * (tg > bs_lev ? 0.0008f : 0.0002f);
        if (bs_lev > 0.0005f) {
            float x;
            bs_inc += (bs_tinc - bs_inc) * 0.0008f;
            bs_ph += bs_inc;
            bs_ph -= (float)(int32_t)bs_ph;
            x = eo_lookup(eo_wt_sn, bs_ph) + 0.3f * eo_lookup(eo_wt_tri, bs_ph);
            bs_l += 0.08f * (x - bs_l);
            fkm += bs_l * bs_lev * (0.6f + 0.4f * dy) * 0.13f;
        }
    }
    if (pl_seen != eo_vg_pl_trig) {          /* the pulse: a bright synth-piano note, repeated in eighths (the Chariots heartbeat), high above you */
        pl_seen = eo_vg_pl_trig;
        if (eo_vg_pl >= 0) {
            uint32_t v = pl_rr++ & 3u;
            pl_inc[v] = eo_note_inc(eo_vg_pl);
            pl_e[v] = 1.0f;
            pl_ph[v] = 0.0f;
        }
    }
    if (ar_seen != eo_vg_ar_trig) {          /* the sequencer: a glassy note (a sine and a ringing partial a twelfth up) */
        ar_seen = eo_vg_ar_trig;
        if (eo_vg_ar >= 0) {
            uint32_t v = ar_rr++ & 3u;
            ar_inc[v] = eo_note_inc(eo_vg_ar);
            ar_e[v] = eo_vg_ar_v;
            ar_dk[v] = eo_vg_ar_dk;
            ar_f[v] = 1.0f;
            ar_ph[v] = 0.0f;
        }
    }
    {
        float x = 0.0f, y = 0.0f;
        for (k = 0; k < 4u; k++) {
            if (pl_e[k] > 0.001f) {
                float p, q;
                pl_ph[k] += pl_inc[k];
                pl_ph[k] -= (float)(int32_t)pl_ph[k];
                p = pl_ph[k];
                q = p * 2.0f;
                q -= (float)(int32_t)q;
                x += (eo_lookup(eo_wt_sn, p) + 0.4f * eo_lookup(eo_wt_sn, q) * pl_e[k]) * pl_e[k];
                pl_e[k] *= 0.99988f;
            }
            if (ar_e[k] > 0.001f) {          /* the arpeggio: a plucked string (a saw through a filter that closes after the pluck) with a glassy sine in it: a clavier, in a synth's clothes */
                float p, q, c;
                ar_ph[k] += ar_inc[k];
                ar_ph[k] -= (float)(int32_t)ar_ph[k];
                p = ar_ph[k];
                q = p * 3.0f;
                q -= (float)(int32_t)q;
                c = (220.0f + (800.0f + 3800.0f * dy) * ar_f[k]) * 1.4247e-4f;   /* (the pluck darker when soft, brighter when big) */
                ar_l[k] += c * (eo_lookup(eo_wt_saw, p) - ar_l[k]);
                y += (0.7f * eo_lookup(eo_wt_sn, p) + 0.15f * eo_lookup(eo_wt_sn, q) + 0.55f * ar_l[k]) * ar_e[k];
                ar_e[k] *= ar_dk[k];
                ar_f[k] *= 0.9993f;
            }
        }
        fkm += x * (0.1f + 0.9f * dy * dy) * 0.032f + y * (0.12f + 0.88f * dy * dy) * 0.06f;
        rs += x * 0.02f + y * 0.03f;
    }
    if (bl_seen != eo_vg_bl_trig) {          /* a bell (two operators: a sine bent by another at 3.5 times its pitch, the bend dying away: a CS-80 bell) */
        bl_seen = eo_vg_bl_trig;
        if (eo_vg_bl >= 0) {
            bl_inc = eo_note_inc(eo_vg_bl);
            bl_e = 1.0f;
            bl_ph = bl_mp = 0.0f;
        }
    }
    if (bl_e > 0.001f) {
        float m;
        bl_ph += bl_inc;
        bl_ph -= (float)(int32_t)bl_ph;
        bl_mp += bl_inc * 3.5f;
        bl_mp -= (float)(int32_t)bl_mp;
        m = eo_lookup(eo_wt_sn, bl_mp) * 1.6f * bl_e;
        fkm += fm_sinf(6.2831853f * bl_ph + m) * bl_e * 0.035f;
        rs += fm_sinf(6.2831853f * bl_ph + m) * bl_e * 0.05f;
        bl_e *= 0.99994f;
    }
    if (tm_seen != eo_vg_tm_trig) {
        tm_seen = eo_vg_tm_trig;
        tm_age = 0.0f;
        tm_v = eo_vg_tm_v;
    }
    if (tm_age < 1.2f) {                     /* the timpani: a skin that drops from about 110 Hz to 95, a soft mallet thud, a long ring */
        float f = 95.0f + 15.0f * fm_exp2f(-tm_age * 25.0f), e = (tm_age < 0.004f ? tm_age * 250.0f : 1.0f) * fm_exp2f(-tm_age * 3.2f);
        tm_ph += f / 44100.0f;
        tm_ph -= (float)(int32_t)tm_ph;
        fkm += (eo_lookup(eo_wt_sn, tm_ph) + 0.25f * pp_gs_nz(&nz) * fm_exp2f(-tm_age * 60.0f)) * e * tm_v * 0.16f;
        rs += eo_lookup(eo_wt_sn, tm_ph) * e * tm_v * 0.05f;
        tm_age += 1.0f / 44100.0f;
    }
    if (gg_seen != eo_vg_gg_trig) {
        gg_seen = eo_vg_gg_trig;
        gg_age = 0.0f;
        gg_len = eo_vg_gg_len;
    }
    if (gg_age < gg_len + 3.0f) {            /* the gong: a wash of noise that swells up (a cymbal played backwards) and then strikes and rings away */
        float n = pp_gs_nz(&nz), e, h;
        e = gg_age < gg_len ? (gg_age / gg_len) * (gg_age / gg_len) : fm_exp2f(-(gg_age - gg_len) * 1.4f);
        h = n - gg_l - 0.5f * gg_b;
        gg_b += 0.25f * h;
        gg_l += 0.25f * gg_b;
        fkm += gg_b * e * 0.035f;
        rs += gg_b * e * 0.05f;
        gg_age += 1.0f / 44100.0f;
    }
    *o_fkm += fkm;
    *o_rs += rs;
}
static void __attribute__((noinline)) pp_voice_box(float *o_fkm, float *o_rs)   /* one sample of Level 15's own voices: a music box, a theremin, dark strings, dusty trip-hop drums, vinyl crackle, a plucky bass. The player's notes (F3 to E4) stay clear: the bass under them, the rest above */
{
    float fkm = 0.0f, rs = 0.0f, dy, sm = 0.0f;   /* (sm: everything that is "sampled" off a record goes through the lo-fi bus) */
    static PLAT_POOL uint32_t bx_seen, th_seen, st_seen, bs_seen, kk_seen, sn_seen, hh_seen, bx_rr;
    static uint32_t nz = 0x7C3A1u;
    static PLAT_POOL float bx_ph[6], bx_p2[6], bx_inc[6], bx_e[6], wow;
    static float dyn = 0.4f, wind = 1.0f;
    static PLAT_POOL float th_ph, th_inc, th_tinc, th_lev, th_age, th_vib;
    static PLAT_POOL float st_p1[3], st_p2[3], st_inc[3], st_tinc[3], st_lev[3], st_l1, st_l2, st_vib;
    static PLAT_POOL float bs_ph, bs_inc, bs_e, bs_l;
    static PLAT_POOL float kk_ph, sn_b, sn_l, sn_ph, hh_h, crk_h, crk_l;
    static float kk_age = 9.0f, sn_age = 9.0f, hh_age = 9.0f;
    static PLAT_POOL float bus_sh, bus_l1, bus_l2, smp;
    static float flt = 0.3f, chop = 1.0f;
    static PLAT_POOL uint32_t bus_n;
    uint32_t k;
    dyn += (eo_mb_dyn - dyn) * 0.00005f;
    dy = dyn;
    wind += (eo_mb_wind - wind) * (eo_mb_wind < wind ? 0.00012f : 0.01f);   /* (a tape-stop grinds down; the record catches at once) */
    wow += 0.6f / 44100.0f;
    if (wow >= 1.0f)
        wow -= 1.0f;
    if (bx_seen != eo_mb_bx_trig) {          /* a tine plucked by the drum's pin */
        bx_seen = eo_mb_bx_trig;
        if (eo_mb_bx >= 0) {
            uint32_t v = bx_rr++ % 6u;
            bx_inc[v] = eo_note_inc(eo_mb_bx);
            bx_e[v] = eo_mb_bx_v;
            bx_ph[v] = bx_p2[v] = 0.0f;
        }
    }
    {   /* the music box: a tine (its note, and a bright partial a little above two octaves up that dies first), a slight wobble of its old spring, slowing as it winds down */
        float x = 0.0f, sp = wind * (1.0f + 0.003f * fm_sinf(6.2831853f * wow));
        for (k = 0; k < 6u; k++) {
            if (bx_e[k] < 0.001f)
                continue;
            bx_ph[k] += bx_inc[k] * sp;
            bx_ph[k] -= (float)(int32_t)bx_ph[k];
            bx_p2[k] += bx_inc[k] * sp * 4.2f;
            bx_p2[k] -= (float)(int32_t)bx_p2[k];
            x += (eo_lookup(eo_wt_sn, bx_ph[k]) + 0.35f * eo_lookup(eo_wt_sn, bx_p2[k]) * bx_e[k]) * bx_e[k];
            bx_e[k] *= 0.99993f;
        }
        sm += x * (0.3f + 0.7f * dy) * 0.045f;
        rs += x * 0.03f;
    }
    {   /* the theremin: a pure tone with a little of its octave, gliding everywhere, a wide singing vibrato that grows as a note is held, a slow swell in and out */
        float tg;
        if (th_seen != eo_mb_th_trig) {
            th_seen = eo_mb_th_trig;
            if (eo_mb_th >= 0) {
                th_tinc = eo_note_inc(eo_mb_th);
                if (th_lev < 0.05f)
                    th_inc = th_tinc * 0.97f;
                th_age = 0.0f;
            }
        }
        tg = eo_mb_th >= 0 ? 1.0f : 0.0f;
        th_lev += (tg - th_lev) * (tg > th_lev ? 0.0006f : 0.0002f);
        if (th_lev > 0.0005f) {
            float dv = th_age < 0.2f ? 0.3f : th_age > 1.0f ? 1.0f : 0.3f + 0.7f * (th_age - 0.2f) / 0.8f, p, q;
            th_inc += (th_tinc - th_inc) * 0.0007f;
            th_vib += (5.4f + 1.0f * dy) / 44100.0f;
            if (th_vib >= 1.0f)
                th_vib -= 1.0f;
            th_ph += th_inc * wind * (1.0f + dv * (0.007f + 0.008f * dy) * fm_sinf(6.2831853f * th_vib));
            th_ph -= (float)(int32_t)th_ph;
            p = th_ph;
            q = p * 2.0f;
            q -= (float)(int32_t)q;
            sm += (eo_lookup(eo_wt_sn, p) + 0.18f * eo_lookup(eo_wt_sn, q)) * th_lev * (0.15f + 0.85f * dy * dy) * 0.07f;
            rs += eo_lookup(eo_wt_sn, p) * th_lev * 0.05f;
            th_age += 1.0f / 44100.0f;
        }
    }
    if (st_seen != eo_mb_st_trig) {
        st_seen = eo_mb_st_trig;
        for (k = 0; k < 3u; k++)
            if (eo_mb_st[k] >= 0) {
                st_tinc[k] = eo_note_inc(eo_mb_st[k]);
                if (st_lev[k] < 0.05f)
                    st_inc[k] = st_tinc[k];
            }
    }
    {   /* the strings: dark, slow, a section of two saws a part, gliding between chords; darker and softer when the dynamics drop */
        float x = 0.0f, a, vb;
        st_vib += 5.0f / 44100.0f;
        if (st_vib >= 1.0f)
            st_vib -= 1.0f;
        vb = 1.0f + 0.003f * dy * fm_sinf(6.2831853f * st_vib);
        for (k = 0; k < 3u; k++) {
            float tg = eo_mb_st[k] >= 0 ? 1.0f : 0.0f;
            st_lev[k] += (tg - st_lev[k]) * (tg > st_lev[k] ? 0.0002f : 0.00008f);
            if (st_lev[k] < 0.0005f)
                continue;
            st_inc[k] += (st_tinc[k] - st_inc[k]) * 0.0005f;
            st_p1[k] += st_inc[k] * vb * wind;
            st_p1[k] -= (float)(int32_t)st_p1[k];
            st_p2[k] += st_inc[k] * vb * 1.004f * wind;
            st_p2[k] -= (float)(int32_t)st_p2[k];
            x += (eo_lookup(eo_wt_saw, st_p1[k]) + eo_lookup(eo_wt_saw, st_p2[k])) * st_lev[k];
        }
        a = (350.0f + 1700.0f * dy * dy) * 1.4247e-4f;
        st_l1 += a * (x - st_l1);
        st_l2 += a * (st_l1 - st_l2);
        sm += st_l2 * (0.1f + 0.9f * dy * dy) * 0.02f;
        rs += st_l2 * 0.03f;
    }
    if (bs_seen != eo_mb_bs_trig) {          /* the bass: plucked (an upright, dusty), round, it dies away; never a held drone */
        bs_seen = eo_mb_bs_trig;
        if (eo_mb_bs >= 0) {
            bs_inc = eo_note_inc(eo_mb_bs);
            bs_e = 1.0f;
        }
    }
    if (bs_e > 0.001f) {
        float x;
        bs_ph += bs_inc * wind;
        bs_ph -= (float)(int32_t)bs_ph;
        x = eo_lookup(eo_wt_sn, bs_ph) + 0.4f * eo_lookup(eo_wt_tri, bs_ph);
        bs_l += 0.1f * (x - bs_l);
        fkm += bs_l * bs_e * (0.35f + 0.65f * dy) * 0.12f;
        bs_e *= 0.99992f;
    }
    if (kk_seen != eo_mb_kk_trig) {
        kk_seen = eo_mb_kk_trig;
        kk_age = 0.0f;
        kk_ph = 0.0f;
    }
    if (kk_age < 0.4f) {                     /* the kick: dusty and round (a sine that drops from about 90 Hz to 50, soft at the front) */
        float f = 50.0f + 40.0f * fm_exp2f(-kk_age * 30.0f), e = (kk_age < 0.003f ? kk_age * 333.0f : 1.0f) * fm_exp2f(-kk_age * 9.0f);
        kk_ph += f * wind * eo_keymul / 44100.0f;   /* (the kick's pitch follows the key, as a producer tunes a kick to the song) */
        kk_ph -= (float)(int32_t)kk_ph;
        sm += eo_lookup(eo_wt_sn, kk_ph) * e * (0.5f + 0.5f * dy) * 0.34f;
        kk_age += 1.0f / 44100.0f;
    }
    if (sn_seen != eo_mb_sn_trig) {
        sn_seen = eo_mb_sn_trig;
        sn_age = 0.0f;
    }
    if (sn_age < 0.22f) {                    /* the snare: a crack off an old funk record (noise around 1.6 kHz and a low ring), dark like an old record */
        float n = pp_gs_nz(&nz), h, e = fm_exp2f(-sn_age * 11.0f);
        h = n - sn_l - 0.5f * sn_b;
        sn_b += 0.2f * h;
        sn_l += 0.2f * sn_b;
        sn_ph += 185.0f * wind / 44100.0f;
        sn_ph -= (float)(int32_t)sn_ph;
        sm += (sn_b * 0.9f + eo_lookup(eo_wt_sn, sn_ph) * fm_exp2f(-sn_age * 30.0f) * 0.6f) * e * eo_mb_sn_v * (0.5f + 0.5f * dy) * 0.13f;
        rs += sn_b * e * eo_mb_sn_v * 0.05f;
        sn_age += 1.0f / 44100.0f;
    }
    if (hh_seen != eo_mb_hh_trig) {
        hh_seen = eo_mb_hh_trig;
        hh_age = 0.0f;
    }
    if (hh_age < 0.05f) {                    /* the hat: a short tick of bright noise */
        float n = pp_gs_nz(&nz), h = n - hh_h;
        hh_h += 0.5f * h;
        sm += h * fm_exp2f(-hh_age * 90.0f) * eo_mb_hh_v * 0.035f;
        hh_age += 1.0f / 44100.0f;
    }
    {   /* the record: a quiet hiss and the odd pop */
        float n = pp_gs_nz(&nz), h = n - crk_h, pop = 0.0f;
        crk_h += 0.3f * h;
        if ((nz & 0x3FFFu) == 7u)
            pop = 1.0f;
        crk_l += 0.3f * (pop * 4.0f - crk_l);
        fkm += (h * 0.004f + crk_l * 0.02f) * eo_mb_crk;
    }
    {   /* the record: everything sampled runs through it: a lower sample rate (held every fourth sample), a little crunch (fewer steps of level), the DJ's filter riding it open and shut, the chop gate, and the tape-stop's fade */
        float a, q;
        flt += (eo_mb_flt - flt) * 0.00008f;
        chop += (eo_mb_chop - chop) * 0.02f;
        if ((bus_n++ & 3u) == 0u)
            bus_sh = sm;
        q = (float)(int32_t)(bus_sh * 160.0f) / 160.0f;
        a = (380.0f + 7500.0f * flt * flt) * 1.4247e-4f;
        bus_l1 += a * (q - bus_l1);
        bus_l2 += a * (bus_l1 - bus_l2);
        smp = bus_l2 * chop * (wind < 0.98f ? wind : 1.0f) * 1.15f;
        fkm += smp;
    }
    *o_fkm += fkm;
    *o_rs += rs;
}
static void __attribute__((noinline)) pp_voice_wave(float *o_fkm, float *o_rs)   /* one sample of Level 16's own voices, 80s synthwave: a pumping octave bass, a punchy kick, a gated-reverb snare, sixteenth hats, toms, a Juno-style pad with chorus, an echoing arpeggio, a gliding saw lead, a riser. The player's notes (F3 to E4) stay clear */
{
    float fkm = 0.0f, rs = 0.0f, dy, br, duck;
    static PLAT_POOL uint32_t pd_seen, ld_seen, bs_seen, ar_seen, kk_seen, sn_seen, hh_seen, tm_seen, rs_seen, ar_rr;
    static uint32_t nz = 0x2D9F3u;
    static PLAT_POOL float pd_p1[3], pd_p2[3], pd_inc[3], pd_tinc[3], pd_lev[3], pd_l1, pd_l2, cho;
    static float dyn = 0.5f, brt = 0.3f;
    static PLAT_POOL float ld_p1, ld_p2, ld_inc, ld_tinc, ld_lev, ld_age, ld_vib, ld_l1, ld_l2;
    static PLAT_POOL float bs_ph, bs_p2, bs_inc, bs_e, bs_f, bs_l1, bs_l2;
    static PLAT_POOL float ar_ph[6], ar_inc[6], ar_e[6], ar_f[6], ar_l[6];
    static PLAT_POOL float kk_ph, sn_b, sn_l, sn_ph, sn_v, hh_h, hh_v, tm_ph, tm_f, rs_b, rs_l;
    static float kk_age = 9.0f, sn_age = 9.0f, hh_age = 9.0f, tm_age = 9.0f, rs_age = 99.0f, rs_len = 2.0f;
    uint32_t k;
    dyn += (eo_sw_dyn - dyn) * 0.00005f;
    dy = dyn;
    brt += (eo_sw_br - brt) * 0.00004f;
    br = brt;
    duck = kk_age < 0.18f ? 0.35f + 0.65f * kk_age / 0.18f : 1.0f;   /* (the pump: everything ducks under the kick and breathes back) */
    if (kk_seen != eo_sw_kk_trig) {
        kk_seen = eo_sw_kk_trig;
        kk_age = 0.0f;
        kk_ph = 0.0f;
    }
    if (kk_age < 0.35f) {                    /* the kick: an 80s drum machine's, a click and a sine that drops from 150 Hz to 50 */
        float f = 50.0f + 100.0f * fm_exp2f(-kk_age * 40.0f), e = fm_exp2f(-kk_age * 9.0f);
        kk_ph += f * eo_keymul / 44100.0f;
        kk_ph -= (float)(int32_t)kk_ph;
        fkm += (eo_lookup(eo_wt_sn, kk_ph) + (kk_age < 0.002f ? 0.6f : 0.0f)) * e * (0.6f + 0.4f * dy) * 0.3f;
        kk_age += 1.0f / 44100.0f;
    }
    if (sn_seen != eo_sw_sn_trig) {
        sn_seen = eo_sw_sn_trig;
        sn_age = 0.0f;
        sn_v = eo_sw_sn_v;
    }
    if (sn_age < 0.4f) {                     /* the snare: a crack and a big gated reverb (the tail holds level, then cuts off: the 80s) */
        float n = pp_gs_nz(&nz), h, e = sn_age < 0.03f ? 1.0f : sn_age < 0.28f ? 0.55f : 0.55f * (1.0f - (sn_age - 0.28f) / 0.12f);
        h = n - sn_l - 0.6f * sn_b;
        sn_b += 0.3f * h;
        sn_l += 0.3f * sn_b;
        sn_ph += 200.0f / 44100.0f;
        sn_ph -= (float)(int32_t)sn_ph;
        fkm += (sn_b * 0.9f + eo_lookup(eo_wt_sn, sn_ph) * fm_exp2f(-sn_age * 40.0f) * 0.7f) * e * sn_v * (0.5f + 0.5f * dy) * 0.1f;
        sn_age += 1.0f / 44100.0f;
    }
    if (hh_seen != eo_sw_hh_trig) {
        hh_seen = eo_sw_hh_trig;
        hh_age = 0.0f;
        hh_v = eo_sw_hh_v;
    }
    if (hh_age < 0.06f) {                    /* the hat: a tick of bright noise */
        float n = pp_gs_nz(&nz), h = n - hh_h;
        hh_h += 0.55f * h;
        fkm += h * fm_exp2f(-hh_age * 80.0f) * hh_v * (0.5f + 0.5f * dy) * 0.03f;
        hh_age += 1.0f / 44100.0f;
    }
    if (tm_seen != eo_sw_tm_trig) {
        tm_seen = eo_sw_tm_trig;
        tm_age = 0.0f;
        tm_f = eo_sw_tm >= 0 ? (float)eo_sw_tm : 110.0f;
    }
    if (tm_age < 0.45f) {                    /* a tom: a big electronic tom, pitch dropping, with its own gated tail */
        float f = tm_f * (0.7f + 0.3f * fm_exp2f(-tm_age * 12.0f)), e = tm_age < 0.3f ? fm_exp2f(-tm_age * 4.0f) : fm_exp2f(-tm_age * 4.0f) * (1.0f - (tm_age - 0.3f) / 0.15f);
        tm_ph += f / 44100.0f;
        tm_ph -= (float)(int32_t)tm_ph;
        fkm += eo_lookup(eo_wt_sn, tm_ph) * e * 0.16f;
        rs += eo_lookup(eo_wt_sn, tm_ph) * e * 0.05f;
        tm_age += 1.0f / 44100.0f;
    }
    if (rs_seen != eo_sw_rs_trig) {
        rs_seen = eo_sw_rs_trig;
        rs_age = 0.0f;
        rs_len = eo_sw_rs_len;
    }
    if (rs_age < rs_len) {                   /* the riser: a wash of noise whose filter sweeps up, into the sunrise */
        float u = rs_age / rs_len, n = pp_gs_nz(&nz), h, f = 0.02f + 0.5f * u * u;
        h = n - rs_l - 0.4f * rs_b;
        rs_b += f * h;
        rs_l += f * rs_b;
        fkm += rs_b * u * u * 0.05f;
        rs += rs_b * u * 0.04f;
        rs_age += 1.0f / 44100.0f;
    }
    if (bs_seen != eo_sw_bs_trig) {          /* the bass: a saw and a square, plucked through a filter (the octave bounce) */
        bs_seen = eo_sw_bs_trig;
        if (eo_sw_bs >= 0) {
            bs_inc = eo_note_inc(eo_sw_bs);
            bs_e = 1.0f;
            bs_f = 1.0f;
        }
    }
    if (bs_e > 0.001f) {
        float x, a;
        bs_ph += bs_inc;
        bs_ph -= (float)(int32_t)bs_ph;
        bs_p2 += bs_inc * 1.004f;
        bs_p2 -= (float)(int32_t)bs_p2;
        x = eo_lookup(eo_wt_saw, bs_ph) + 0.6f * eo_lookup(eo_wt_sq, bs_p2);
        a = (180.0f + (500.0f + 900.0f * br) * bs_f) * 1.4247e-4f;
        bs_l1 += a * (x - bs_l1);
        bs_l2 += a * (bs_l1 - bs_l2);
        fkm += bs_l2 * bs_e * duck * (0.5f + 0.5f * dy) * 0.1f;
        bs_e *= 0.99975f;
        bs_f *= 0.9992f;
    }
    if (pd_seen != eo_sw_pad_trig) {
        pd_seen = eo_sw_pad_trig;
        for (k = 0; k < 3u; k++)
            if (eo_sw_pad[k] >= 0) {
                pd_tinc[k] = eo_note_inc(eo_sw_pad[k]);
                if (pd_lev[k] < 0.05f)
                    pd_inc[k] = pd_tinc[k];
            }
    }
    {   /* the pad: a Juno's, two saws a part with a slow chorus swirl, gliding between chords, dark in minor and opening for the sunrise */
        float x = 0.0f, a, c;
        cho += 0.5f / 44100.0f;
        if (cho >= 1.0f)
            cho -= 1.0f;
        c = 1.0f + 0.004f * fm_sinf(6.2831853f * cho);
        for (k = 0; k < 3u; k++) {
            float tg = eo_sw_pad[k] >= 0 ? 1.0f : 0.0f;
            pd_lev[k] += (tg - pd_lev[k]) * (tg > pd_lev[k] ? 0.0004f : 0.00015f);
            if (pd_lev[k] < 0.0005f)
                continue;
            pd_inc[k] += (pd_tinc[k] - pd_inc[k]) * 0.002f;
            pd_p1[k] += pd_inc[k];
            pd_p1[k] -= (float)(int32_t)pd_p1[k];
            pd_p2[k] += pd_inc[k] * c;
            pd_p2[k] -= (float)(int32_t)pd_p2[k];
            x += (eo_lookup(eo_wt_saw, pd_p1[k]) + eo_lookup(eo_wt_saw, pd_p2[k])) * pd_lev[k];
        }
        a = (400.0f + 2600.0f * br * dy) * 1.4247e-4f;
        pd_l1 += a * (x - pd_l1);
        pd_l2 += a * (pd_l1 - pd_l2);
        fkm += pd_l2 * duck * (0.2f + 0.8f * dy) * 0.02f;
        rs += pd_l2 * 0.03f;
    }
    if (ar_seen != eo_sw_ar_trig) {          /* the arpeggio: a plucked square through a closing filter, its echoes are separate quieter notes */
        ar_seen = eo_sw_ar_trig;
        if (eo_sw_ar >= 0) {
            uint32_t v = ar_rr++ % 6u;
            ar_inc[v] = eo_note_inc(eo_sw_ar);
            ar_e[v] = eo_sw_ar_v;
            ar_f[v] = 1.0f;
            ar_ph[v] = 0.0f;
        }
    }
    {
        float y = 0.0f;
        for (k = 0; k < 6u; k++) {
            float a;
            if (ar_e[k] < 0.001f)
                continue;
            ar_ph[k] += ar_inc[k];
            ar_ph[k] -= (float)(int32_t)ar_ph[k];
            a = (300.0f + (1200.0f + 3000.0f * br) * ar_f[k]) * 1.4247e-4f;
            ar_l[k] += a * (eo_lookup(eo_wt_sq, ar_ph[k]) - ar_l[k]);
            y += ar_l[k] * ar_e[k];
            ar_e[k] *= 0.9998f;
            ar_f[k] *= 0.9992f;
        }
        fkm += y * (0.3f + 0.7f * dy) * 0.035f;
        rs += y * 0.03f;
    }
    {   /* the lead: two saws a little apart, gliding, a vibrato that blooms on held notes, opening up with the sunrise */
        float tg;
        static const int8_t *fg;
        static PLAT_POOL uint32_t fg_seen, fg_i;
        static PLAT_POOL float fg_t;
        static float fg_off = -1.0f;
        (void)ld_seen;
        if (fg_seen != eo_sw_fig_trig) {     /* a new bar: its figure (the hook in rhythmic figures: triplet stabs, quick runs, held notes) */
            fg_seen = eo_sw_fig_trig;
            fg = eo_sw_fig;
            fg_i = 0;
            fg_t = 0.0f;
            if (!fg)
                fg_off = 0.0f;
        }
        if (fg && fg[fg_i * 3u] >= 0 && fg_t >= (float)fg[fg_i * 3u] * eo_sw_bar_smp / 48.0f) {
            ld_tinc = eo_note_inc(fg[fg_i * 3u + 2u]);
            if (ld_lev < 0.05f)
                ld_inc = ld_tinc;
            else
                ld_inc += (ld_tinc - ld_inc) * 0.6f;   /* (a quick slide, not a long glide: the figures must speak) */
            ld_age = 0.0f;
            fg_off = (float)(fg[fg_i * 3u] + fg[fg_i * 3u + 1u]) * eo_sw_bar_smp / 48.0f;
            fg_i++;
        }
        tg = (fg_off >= 0.0f && fg_t < fg_off) ? 1.0f : 0.0f;
        fg_t += 1.0f;
        ld_lev += (tg - ld_lev) * (tg > ld_lev ? 0.006f : 0.004f);   /* (each note detached: a quick start and a quick stop) */
        if (ld_lev > 0.0005f) {
            float dv = ld_age < 0.3f ? 0.0f : ld_age > 0.9f ? 1.0f : (ld_age - 0.3f) / 0.6f, vb, x, a;
            ld_inc += (ld_tinc - ld_inc) * 0.0015f;
            ld_vib += 5.6f / 44100.0f;
            if (ld_vib >= 1.0f)
                ld_vib -= 1.0f;
            vb = 1.0f + dv * 0.007f * fm_sinf(6.2831853f * ld_vib);
            ld_p1 += ld_inc * vb;
            ld_p1 -= (float)(int32_t)ld_p1;
            ld_p2 += ld_inc * vb * 1.006f;
            ld_p2 -= (float)(int32_t)ld_p2;
            x = eo_lookup(eo_wt_saw, ld_p1) + eo_lookup(eo_wt_saw, ld_p2);
            a = (900.0f + 2200.0f * br + 800.0f * dv) * 1.4247e-4f;
            ld_l1 += a * (x - ld_l1);
            ld_l2 += a * (ld_l1 - ld_l2);
            fkm += ld_l2 * ld_lev * (0.3f + 0.7f * dy) * 0.045f;
            rs += ld_l2 * ld_lev * 0.06f;
            ld_age += 1.0f / 44100.0f;
        }
    }
    *o_fkm += fkm;
    *o_rs += rs;
}
#define TW_GAIN 1.15f                        /* (the theme's level, against the other levels' voices: set by ear and the meter) */
#define TW_FOLD(k) ((k) >= 53 && (k) <= 64 ? (k) + 12 : (k))   /* (the player's notes, F3 to E4, stay clear: anything of the band's that lands there goes up an octave) */
static volatile uint32_t pp_tw_note_n, pp_tw_run_n;   /* Level 18's voice: notes started, and samples run (the tests count them) */
static void __attribute__((noinline)) pp_voice_theme(eo_theme_t *th, float *o_fkm, float *o_rs)   /* one sample of Level 18's band: the intro theme's own synth (lead, brass, bass, drums), played by hand from the figures */
{
    static PLAT_POOL uint32_t rs_seen, bar_seen, dr_seen, bs_seen, lo, le, bo, be, bj[3], bn[3], bcc;
    static PLAT_POOL float bar_t, unit;
    static PLAT_POOL int32_t tr;
    float out, send, ph, m = 1.0f;
    uint32_t k;
    if (rs_seen != eo_tw_rs_trig) {
        rs_seen = eo_tw_rs_trig;
        bar_seen = eo_tw_bar_trig - 1u;     /* (so the first bar's figure loads: the first draft lost its first notes here) */
        eo_theme_start_free(th);
        lo = le = bo = be = 0u;
        bar_t = 0.0f;
        unit = 1000.0f;
    }
    if (bar_seen != eo_tw_bar_trig) {
        uint32_t f = eo_tw_fig;
        bar_seen = eo_tw_bar_trig;
        bar_t = 0.0f;
        unit = eo_tw_bar_smp / 64.0f;
        tr = eo_tw_tr;
        if (f >= TWF_N)
            f = 0u;
        lo = eo_twl_off[f];
        le = eo_twl_off[f + 1u];
        bo = eo_twb_off[f];
        be = eo_twb_off[f + 1u];
        for (k = 0; k < 3u; k++) {
            bj[k] = eo_twbo[f * 3u + k];
            bn[k] = eo_twbo[f * 3u + k + 1u];
        }
    }
    while (lo < le && (float)eo_twl[lo] * unit <= bar_t) {         /* the lead's next note */
        if (!eo_tw_mute) {
            int32_t key = (int32_t)eo_twl[lo + 2u] + tr;
            th_note(th, 0u, (uint32_t)TW_FOLD(key), eo_twl[lo + 3u], (uint32_t)eo_twl[lo + 1u] * 10u);
            pp_tw_note_n++;
        }
        lo += 4u;
    }
    while (bo < be && (float)eo_twb[bo] * unit <= bar_t) {         /* the brass's next stab */
        if (!eo_tw_mute)
            for (k = 0; k < 3u; k++)
                if (eo_twb[bo + 3u + k]) {
                    int32_t key = (int32_t)eo_twb[bo + 3u + k] + tr;
                    th_note(th, 1u, (uint32_t)TW_FOLD(key), eo_twb[bo + 2u], (uint32_t)eo_twb[bo + 1u] * 10u);
                }
        bo += 6u;
    }
    if (dr_seen != eo_tw_dr_trig) {                                 /* this sixteenth's drums */
        uint32_t d = eo_tw_dr;
        dr_seen = eo_tw_dr_trig;
        if (d & 1u)
            th_drum(th, 36u, 108u);
        if (d & 2u)
            th_drum(th, 38u, 100u);
        if (d & 4u)
            th_drum(th, 42u, (uint32_t)(eo_tw_hv * 127.0f));
        if (d & 8u)
            th_drum(th, 46u, 85u);
        if (d & 16u)
            th_drum(th, 49u, 100u);
        if (d & 32u)
            th_drum(th, 45u, 110u);
    }
    if (bs_seen != eo_tw_bs_trig) {                                 /* the bass: the pulse and its octave layer */
        bs_seen = eo_tw_bs_trig;
        for (k = 0; k < 2u; k++)
            if (eo_tw_bs[k] >= 0)
                th_note(th, 2u, (uint32_t)TW_FOLD(eo_tw_bs[k]), (uint32_t)(eo_tw_bsv[k] * 127.0f), (uint32_t)eo_tw_bl);
    }
    ph = bar_t / (unit * 64.0f);
    if ((bcc++ & 31u) == 0u) {                                      /* the pitch bends of the intro (the lead's scoops and wobble, the brass's fall, the bass's dive) and the new ones: a straight line between points */
        float x = ph * 256.0f;
        for (k = 0; k < 3u; k++) {
            float c = 0.0f;
            if (bn[k] > bj[k]) {
                while (bj[k] + 1u < bn[k] && (float)eo_twbt[bj[k] + 1u] <= x)
                    bj[k]++;
                if (x >= (float)eo_twbt[bj[k]]) {
                    c = (float)eo_twbc[bj[k]];
                    if (bj[k] + 1u < bn[k] && eo_twbt[bj[k] + 1u] > eo_twbt[bj[k]])
                        c += (float)(eo_twbc[bj[k] + 1u] - eo_twbc[bj[k]]) * (x - (float)eo_twbt[bj[k]]) / (float)(eo_twbt[bj[k] + 1u] - eo_twbt[bj[k]]);
                }
            }
            th->bm[k] = th_exp2(c * (1.0f / 1200.0f));
        }
    }
    if (eo_tw_swell) {                                              /* the brass under the climb: down to almost nothing and back (the intro's own curve, 5.84 to 6.92 s) */
        float cc = ph < 0.014f ? 87.0f + 23.0f * ph / 0.014f : ph < 0.266f ? 110.0f - 79.0f * (ph - 0.014f) / 0.252f : ph < 0.327f ? 31.0f + 1.0f * (ph - 0.266f) / 0.061f : ph < 0.64f ? 32.0f + 77.0f * (ph - 0.327f) / 0.313f : 109.0f - 22.0f * (ph - 0.64f) / 0.36f;
        m = cc * (1.0f / 110.0f);
        m *= m;
    }
    th->vol[0] = eo_tw_vol[0];
    th->vol[1] = eo_tw_vol[1] * m;
    th->vol[2] = eo_tw_vol[2];
    th->vol[3] = eo_tw_vol[3];
    bar_t += 1.0f;
    pp_tw_run_n++;
    out = eo_theme_next(th, &send);
    *o_fkm += out * TW_GAIN;
    *o_rs += send * TW_GAIN;
}
static void __attribute__((noinline)) pp_voice_disco(float *o_fkm, float *o_rs, float *o_ds)   /* one sample of disco's own voices (its own function: the render had grown too long for the FM-1's compiler) */
{
    float fkm = 0.0f, rg_rs = 0.0f, rg_ds = 0.0f;
    static PLAT_POOL float ds_ao;
    static PLAT_POOL uint32_t db_seen, da_seen, dh_seen, dc_seen;
    static uint32_t ds_s = 0xD15C0u;
    static PLAT_POOL float db_ph, db_ph2, db_inc, db_acc, db_l, db_b, da_ph, da_ph2, da_inc, da_l, da_b, dh_len, dh_v, dh_hp, dh_hp2, dc_lp, dc_lp2, dp_ph3[3][2], dp_v, dp_l, dp_l2, ds_sw;   /* disco: the bass, the arpeggio, the hats, the clap, the strings */
    static float db_age = 9.0f, da_age = 9.0f, dh_age = 9.0f, dc_age = 9.0f;
    {
      uint32_t k;
      ds_sw += (eo_ds_sweep - ds_sw) * 0.0002f;
      if (db_seen != eo_ds_bs_trig) {
          db_seen = eo_ds_bs_trig;
          db_inc = eo_note_inc(eo_ds_bs_n);
          db_age = 0.0f;
          db_acc = eo_ds_bs_acc;
      }
      if (db_age < 0.11f) {           /* the bass: a saw and a square an octave under, through a resonant filter that snaps shut on every note (short, gated, bubbling) */
          float env = (db_age < 0.002f ? db_age * 500.0f : 1.0f) * (db_age > 0.08f ? (0.11f - db_age) * 33.0f : 1.0f), fc, x, h;
          db_ph += db_inc;
          db_ph2 += db_inc * 0.5f;
          db_ph -= (float)(int32_t)db_ph;
          db_ph2 -= (float)(int32_t)db_ph2;
          x = eo_lookup(eo_wt_saw, db_ph) + 0.6f * eo_lookup(eo_wt_sq, db_ph2);
          fc = (180.0f + (900.0f + 1400.0f * ds_sw) * db_acc * (1.0f - db_age * 9.0f > 0.0f ? 1.0f - db_age * 9.0f : 0.0f)) * 1.4247e-4f;
          h = x - db_l - 0.35f * db_b;
          db_b += fc * h;
          db_l += fc * db_b;
          fkm += db_l * env * 0.065f;
          db_age += 1.0f / 44100.0f;
      }
      if (da_seen != eo_ds_ar_trig) {
          da_seen = eo_ds_ar_trig;
          da_inc = eo_note_inc(eo_ds_ar_n);
          da_age = 0.0f;
      }
      if (da_age < 0.10f) {           /* the arpeggio: two saws a hair apart, a short pluck; its filter opens as the song goes (and sweeps up through the breakdown); into the echo */
          float env = (da_age < 0.002f ? da_age * 500.0f : 1.0f) * (1.0f - da_age * 10.0f), fc, x, h;
          da_ph += da_inc;
          da_ph2 += da_inc * 1.006f;
          da_ph -= (float)(int32_t)da_ph;
          da_ph2 -= (float)(int32_t)da_ph2;
          x = eo_lookup(eo_wt_saw, da_ph) + eo_lookup(eo_wt_saw, da_ph2);
          fc = (400.0f + 3600.0f * ds_sw * ds_sw) * 1.4247e-4f;
          h = x - da_l - 0.30f * da_b;
          da_b += fc * h;
          da_l += fc * da_b;
          ds_ao = da_l * env;
          da_age += 1.0f / 44100.0f;
      } else {
          ds_ao = 0.0f;
      }
      fkm += ds_ao * 0.040f;           /* (the fast arpeggio stays dry: the phaser is on the slower lead) */
      rg_ds += ds_ao * 0.05f;
      if (dh_seen != eo_ds_hh_trig) {
          dh_seen = eo_ds_hh_trig;
          dh_age = 0.0f;
          dh_len = eo_ds_hh_open ? 0.20f : 0.035f;
          dh_v = eo_ds_hh_v;
      }
      if (dh_age < dh_len) {          /* the hats: bright noise, the lows cut; closed a tick, open a hiss */
          float e = 1.0f - dh_age / dh_len, nzh, o;
          ds_s ^= ds_s << 13;
          ds_s ^= ds_s >> 17;
          ds_s ^= ds_s << 5;
          nzh = (float)(int32_t)(ds_s >> 8) / 8388608.0f - 1.0f;
          dh_hp += 0.6f * (nzh - dh_hp);
          o = nzh - dh_hp;
          dh_hp2 += 0.8f * (o - dh_hp2);
          fkm += dh_hp2 * e * e * dh_v * 0.30f;
          dh_age += 1.0f / 44100.0f;
      }
      if (dc_seen != eo_ds_cp_trig) {
          dc_seen = eo_ds_cp_trig;
          dc_age = 0.0f;
      }
      if (dc_age < 0.17f) {           /* the clap, on 2 and 4 */
          float en = pp_clap_env(dc_age) + 0.6f * pp_clap_env(dc_age - 0.012f), nzc;
          ds_s ^= ds_s << 13;
          ds_s ^= ds_s >> 17;
          ds_s ^= ds_s << 5;
          nzc = (float)(int32_t)(ds_s >> 8) / 8388608.0f - 1.0f;
          dc_lp += 0.30f * (nzc - dc_lp);
          dc_lp2 += 0.09f * (dc_lp - dc_lp2);
          fkm += (dc_lp - dc_lp2) * en * 0.30f;
          rg_rs += (dc_lp - dc_lp2) * en * 0.06f;
          dc_age += 1.0f / 44100.0f;
      }
      dp_v += (eo_ds_pd_vol - dp_v) * 0.00006f;   /* the string machine: detuned saws, dark, swelling in */
      if (dp_v > 0.0005f) {
          float x = 0.0f;
          for (k = 0; k < 3u; k++) {
              float inc;
              if (eo_ds_pd[k] < 0)
                  continue;
              inc = eo_note_inc(eo_ds_pd[k]);
              dp_ph3[k][0] += inc;
              dp_ph3[k][1] += inc * 1.007f;
              dp_ph3[k][0] -= (float)(int32_t)dp_ph3[k][0];
              dp_ph3[k][1] -= (float)(int32_t)dp_ph3[k][1];
              x += eo_lookup(eo_wt_saw, dp_ph3[k][0]) + eo_lookup(eo_wt_saw, dp_ph3[k][1]);
          }
          dp_l += 0.15f * (x - dp_l);
          dp_l2 += 0.15f * (dp_l - dp_l2);
          fkm += dp_l2 * dp_v * 0.014f;
          rg_rs += dp_l2 * dp_v * 0.01f;
      }
    }
    *o_fkm += fkm;
    *o_rs += rg_rs;
    *o_ds += rg_ds;
    (void)rg_ds;
}

static void __attribute__((noinline)) pp_voice_storm(float *o_fkm, float *o_rs, float *o_ds)   /* one sample of storm's own voices (its own function: the render had grown too long for the FM-1's compiler) */
{
    float fkm = 0.0f, rg_rs = 0.0f, rg_ds = 0.0f;
    static PLAT_POOL uint32_t ri_seen, sw_seen;
    static PLAT_POOL float sw_l1, sw_l2;   /* the brush swell */
    static float sw_age = 99.0f, sw_len = 1.0f;
    static PLAT_POOL float ri_v, ri_p[6], ri_hp, ri_hp2, ri_tr;   /* the ride cymbal */
    static float ri_age = 9.0f;
    static PLAT_POOL uint32_t rh_seen, rso_seen, th_seen, rh_rr, rh_gate[9];
    static uint32_t st_s = 0x5704Bu;
    static PLAT_POOL float rh_pc[9], rh_pm[9], rh_inc[9], rh_env[9], rh_idx[9], rh_rel[9], rh_trem, st_rain, st_rl1, st_rl2, th_v, th_l1, th_l2, th_cr, st_dph, dp_f;   /* storm: the Rhodes' six voices, the rain, the thunder, the drips */
    static float th_age = 99.0f, dp_age = 9.0f;
    {
      uint32_t k;
      float x = 0.0f, tr;
      if (rh_seen != eo_st_rh_trig) {      /* a chord: up to four notes into the next free voices (voice 8 is the solo's own) */
          rh_seen = eo_st_rh_trig;
          for (k = 0; k < 4u; k++) {
              uint32_t v;
              if (eo_st_rh[k] < 0)
                  continue;
              v = rh_rr++ % 8u;
              rh_inc[v] = eo_note_inc(eo_st_rh[k]);
              rh_env[v] = eo_st_rh_v;
              rh_idx[v] = 1.0f;
              rh_gate[v] = eo_st_rh_len;
              rh_rel[v] = 1.0f;
          }
      }
      if (rso_seen != eo_st_so_trig) {     /* the solo: one voice, legato, let go on a rest */
          rso_seen = eo_st_so_trig;
          if (eo_st_so >= 0) {
              rh_inc[8] = eo_note_inc(eo_st_so);
              rh_env[8] = 0.9f;
              rh_idx[8] = 0.8f;
              rh_gate[8] = 0xFFFFFFu;
              rh_rel[8] = 1.0f;
          } else {
              rh_gate[8] = 0;
          }
      }
      rh_trem += 4.2f / 44100.0f;
      if (rh_trem >= 1.0f)
          rh_trem -= 1.0f;
      tr = 0.72f + 0.28f * fm_sinf(6.2831853f * rh_trem);
      for (k = 0; k < 9u; k++) {
          float m, c;
          if (rh_env[k] * rh_rel[k] < 0.0005f)
              continue;
          rh_pm[k] += rh_inc[k];
          rh_pm[k] -= (float)(int32_t)rh_pm[k];
          m = eo_lookup(eo_wt_sn, rh_pm[k]);
          rh_pc[k] += rh_inc[k] * (1.0f + rh_idx[k] * 0.55f * m * 0.01f);
          rh_pc[k] += 0.0f;
          rh_pc[k] -= (float)(int32_t)rh_pc[k];
          c = rh_pc[k] + (0.25f + 0.9f * rh_idx[k]) * 0.16f * m;
          c -= (float)(int32_t)c;
          if (c < 0.0f)
              c += 1.0f;
          x += eo_lookup(eo_wt_sn, c) * rh_env[k] * rh_rel[k];
          rh_idx[k] *= 0.99975f;
          rh_env[k] *= 0.99998f;
          if (rh_gate[k])
              rh_gate[k]--;
          else
              rh_rel[k] *= 0.9993f;
      }
      fkm += x * tr * 0.10f;
      rg_rs += x * tr * 0.035f;
      if (ri_seen != eo_st_ride_trig) {    /* the ride: six square waves at clashing pitches (a metal plate), high-passed, a ping on the front and a long shimmer */
          ri_seen = eo_st_ride_trig;
          ri_age = 0.0f;
          ri_tr = 1.0f;
          ri_v = eo_st_ride_v;
      }
      if (ri_age < 1.1f) {             /* the ride: sizzle, bright noise with the lows cut, a long wash */
          float e = 1.0f - ri_age * (1.0f / 1.1f), nz9, sz, bel;
          st_s ^= st_s << 13;
          st_s ^= st_s >> 17;
          st_s ^= st_s << 5;
          nz9 = (float)(int32_t)(st_s >> 8) / 8388608.0f - 1.0f;
          ri_hp += 0.55f * (nz9 - ri_hp);
          sz = nz9 - ri_hp;                /* (only the top: about 6 kHz and up) */
          ri_tr *= 0.9995f;                 /* a low-pass that starts open and closes (a bright stick hit, then a darker wash) */
          ri_hp2 += (0.12f + 0.80f * ri_tr) * (sz - ri_hp2);
          ri_p[0] += 2950.0f / 44100.0f;
          ri_p[1] += 3180.0f / 44100.0f;
          ri_p[0] -= (float)(int32_t)ri_p[0];
          ri_p[1] -= (float)(int32_t)ri_p[1];
          bel = (fm_sinf(6.2831853f * ri_p[0]) + 0.6f * fm_sinf(6.2831853f * ri_p[1])) * (ri_age < 0.25f ? (1.0f - ri_age * 4.0f) : 0.0f);
          fkm += ri_hp2 * e * (0.6f + 0.4f * e) * ri_v * (ri_age < 0.002f ? ri_age * 500.0f : 1.0f) * 0.11f;   /* (pure sizzle, "tsssss": no bell, no ping) */
          (void)bel;
          rg_rs += ri_hp2 * e * e * ri_v * 0.006f;
          ri_age += 1.0f / 44100.0f;
      }
      if (sw_seen != eo_st_sw_trig) {
          sw_seen = eo_st_sw_trig;
          sw_age = 0.0f;
          sw_len = (float)eo_st_sw_len / 44100.0f;
      }
      if (sw_age < sw_len + 0.04f) {   /* the swell: soft noise that grows (and brightens a little) to the downbeat, then lets go */
          float t = sw_age / sw_len, e = t < 1.0f ? t * t : 1.0f - (sw_age - sw_len) * 25.0f, nzs;
          st_s ^= st_s << 13;
          st_s ^= st_s >> 17;
          st_s ^= st_s << 5;
          nzs = (float)(int32_t)(st_s >> 8) / 8388608.0f - 1.0f;
          sw_l1 += (0.12f + 0.15f * (t < 1.0f ? t : 1.0f)) * (nzs - sw_l1);
          sw_l2 += 0.04f * (sw_l1 - sw_l2);
          fkm += (sw_l1 - sw_l2) * e * 0.035f;
          sw_age += 1.0f / 44100.0f;
      }
      st_rain += ((float)eo_st_rain * 0.5f - st_rain) * 0.00005f;   /* the rain: a soft hiss of filtered noise, and now and then a drip */
      if (st_rain > 0.002f) {
          float nz7;
          st_s ^= st_s << 13;
          st_s ^= st_s >> 17;
          st_s ^= st_s << 5;
          nz7 = (float)(int32_t)(st_s >> 8) / 8388608.0f - 1.0f;
          st_rl1 += 0.30f * (nz7 - st_rl1);
          st_rl2 += 0.03f * (st_rl1 - st_rl2);
          fkm += (st_rl1 - st_rl2) * st_rain * 0.020f;
          if (dp_age > 0.03f && (st_s & 4095u) == 9u) {
              dp_age = 0.0f;
              dp_f = 1800.0f + (float)((st_s >> 12) & 2047u);
          }
      }
      if (dp_age < 0.03f) {
          float e = 1.0f - dp_age * 33.0f;
          st_dph += dp_f * (1.0f - dp_age * 8.0f) / 44100.0f;
          st_dph -= (float)(int32_t)st_dph;
          fkm += fm_sinf(6.2831853f * st_dph) * e * e * st_rain * 0.03f;
          dp_age += 1.0f / 44100.0f;
      }
      if (th_seen != eo_st_th_trig) {      /* thunder: a crack, then a long low rumble that rolls away over three seconds */
          th_seen = eo_st_th_trig;
          th_age = 0.0f;
          th_v = eo_st_th_v;
      }
      if (th_age < 3.5f) {
          float nz8, e = th_age < 0.12f ? th_age * 8.3f : 1.0f - (th_age - 0.12f) * 0.296f, rl;
          st_s ^= st_s << 13;
          st_s ^= st_s >> 17;
          st_s ^= st_s << 5;
          nz8 = (float)(int32_t)(st_s >> 8) / 8388608.0f - 1.0f;
          th_l1 += 0.012f * (nz8 - th_l1);
          th_l2 += 0.012f * (th_l1 - th_l2);
          th_cr += 0.2f * (nz8 - th_cr);
          rl = 0.6f + 0.4f * fm_sinf(6.2831853f * th_age * 1.7f);   /* (it rolls) */
          fkm += (th_l2 * 9.0f * e * e * rl + (th_age < 0.3f ? th_cr * (1.0f - th_age * 3.3f) * 0.6f : 0.0f)) * th_v * 0.10f;
          th_age += 1.0f / 44100.0f;
      }
    }
    *o_fkm += fkm;
    *o_rs += rg_rs;
    *o_ds += rg_ds;
    (void)rg_ds;
}
static void __attribute__((noinline)) pp_voice_solina(float *o_fkm, float bend)   /* one sample of Level 6's bridge Solina (its own function: the render had grown too long for the FM-1's compiler) */
{
    float fkm = 0.0f;
      static PLAT_POOL float so_v, so_p[3][3], so_l1, so_l2, so_hp, so_lfo[2];
      uint32_t k, m;
      so_v += (eo_dr_sol_vol - so_v) * 0.00004f;
      if (so_v > 0.0005f) {
          float x = 0.0f, l0, l1;
          so_lfo[0] += 0.63f / 44100.0f;
          so_lfo[1] += 5.7f / 44100.0f;
          if (so_lfo[0] >= 1.0f)
              so_lfo[0] -= 1.0f;
          if (so_lfo[1] >= 1.0f)
              so_lfo[1] -= 1.0f;
          for (k = 0; k < 3u; k++) {
              float inc;
              if (eo_dr_sol[k] < 0)
                  continue;
              inc = eo_note_inc(eo_dr_sol[k]) * bend;
              for (m = 0; m < 3u; m++) {
                  l0 = fm_sinf(6.2831853f * (so_lfo[0] + 0.33f * (float)m));
                  l1 = fm_sinf(6.2831853f * (so_lfo[1] + 0.33f * (float)m));
                  so_p[k][m] += inc * (1.0f + 0.0035f * l0 + 0.0012f * l1);
                  so_p[k][m] -= (float)(int32_t)so_p[k][m];
                  x += eo_lookup(eo_wt_saw, so_p[k][m]);
              }
          }
          so_l1 += 0.22f * (x - so_l1);
          so_l2 += 0.22f * (so_l1 - so_l2);
          so_hp += 0.03f * (so_l2 - so_hp);
          fkm += (so_l2 - so_hp) * so_v * 0.011f;
      }
    *o_fkm += fkm;
}
static void __attribute__((noinline)) pp_voice_check(float *o_fkm, float bend)   /* one sample of the sound check's organ pad (its own function: the render had grown too long for the FM-1's compiler) */
{
    float fkm = 0.0f;
    static int32_t ck_n[3] = {-1, -1, -1};
    static PLAT_POOL float ck_inc[3], ck_ph[3], ck_lev[3], ck_rot;   /* the sound check's organ pad */
      uint32_t k;
      float x = 0.0f;
      ck_rot += 5.5f / 44100.0f;
      if (ck_rot >= 1.0f)
          ck_rot -= 1.0f;
      for (k = 0; k < 3u; k++) {
          int32_t nt = eo_chord_note[k];
          if (nt >= 0 && nt != ck_n[k]) {
              ck_n[k] = nt;
              ck_inc[k] = eo_note_inc(nt);
          }
          ck_lev[k] += ((nt >= 0 ? 1.0f : 0.0f) - ck_lev[k]) * (nt >= 0 ? 0.0015f : 0.0005f);
          if (ck_lev[k] > 0.0005f) {
              float p = ck_ph[k] + ck_inc[k] * bend, q2, q3;
              p -= (float)(int32_t)p;
              ck_ph[k] = p;
              q2 = p * 2.0f;
              q2 -= (float)(int32_t)q2;
              q3 = p * 3.0f;
              q3 -= (float)(int32_t)q3;
              x += (eo_lookup(eo_wt_sn, p) + 0.45f * eo_lookup(eo_wt_sn, q2) + 0.2f * eo_lookup(eo_wt_sn, q3)) * ck_lev[k];
          } else if (nt < 0) {
              ck_n[k] = -1;
          }
      }
      fkm += x * (1.0f + 0.08f * fm_sinf(6.2831853f * ck_rot)) * 0.06f;
    *o_fkm += fkm;
}
static void rend_part(int32_t *lr, uint32_t n, uint32_t master_q12, uint32_t part)
{
    static int32_t last_note = -1;
    static PLAT_POOL float age, e1, e2, e3, ph2, ph3, s1l, s1b, s2l, s2b;
    static PLAT_POOL float batk;                   /* the bell's strike ramp: 0 to 1 over 4 ms at each new note */
    uint32_t i, pkt;
    int port;
    int32_t note = voice_note, dnote = eo_drone_note;
    uint32_t vc = voice_fx < VOICES_ALL ? voice_fx : eo_voice < VOICES ? eo_voice : 0u;
    static uint32_t jam_vc = V_WARM;
    float target = note >= 0 ? VOICE_GAIN * voice_vel * eo_voice_gain[vc] * eo_voice_trim : 0.0f;
    if (eo_jam_fx && (part & 1u)) {
        if (note >= 0)
            jam_vc = vc;
        else
            vc = jam_vc;
    }
    float dtarget = dnote >= 0 ? DRONE_GAIN * eo_drone_vol : 0.0f;
    static PLAT_POOL float last_inc;               /* a released note keeps its pitch while it fades: a frozen phase would leave a thump */
    float inc = note >= 0 ? eo_note_inc0(note) * eo_fine : last_inc;
    float vk = eo_soft_env ? 0.0006f : 0.002f;
    if (eo_jam_fx && (vc == V_WARM || vc == V_EPIANO))   /* the jam's instruments (yours and his): a gentle attack (about 20 ms) and release (about 60 ms), so no clicks */
        vk = target > voice_level ? 0.0011f : 0.0004f;
    if (eo_jam_fx && vc == V_MEOW)       /* Meow in the jam: a gentle ADSR, a soft attack (about 35 ms) and a longer release (about 90 ms), so there are no clicks */
        vk = target > voice_level ? 0.0007f : 0.00025f;
    if (eo_ppmode && vc == V_WARM)       /* Pitch Please, your part: it eases in (about 10 ms since 0.55.206: it felt late) and out (about 80 ms): no bite, but quick enough to pulse a rhythm */
        vk = target > voice_level ? 0.0025f : 0.00028f;
    if (vc == V_GONG)                    /* the gong: a soft strike (~7 ms) and a long release, ringing on */
        vk = target > voice_level ? 0.003f : 0.00006f;
    if (vc == V_BELL && !eo_soft_env)    /* the bell: a quick strike (~5 ms) and a softer release (~25 ms), so it never clicks */
        vk = target > voice_level ? 0.005f : 0.0009f;
    static PLAT_POOL float lfo_ph;                 /* the ostinato swells in volume and fades back, about every 3.5 s */
    if (eo_soft_env && (part & 1u)) {
        lfo_ph += 0.28f * (float)n / 44100.0f;
        if (lfo_ph >= 1.0f)
            lfo_ph -= 1.0f;
        target *= 0.65f + 0.35f * fm_sinf(6.2831853f * lfo_ph);
    }
    float dinc = dnote >= 0 ? eo_note_inc0(dnote) : 0.0f;
    if (note >= 0 && (part & 1u))
        last_inc = inc;
    float gain = (float)master_q12 / 4096.0f * 8300000.0f;   /* MASTER, read once a block */
    float f1 = 0.0f, f2 = 0.0f, mamp = 1.0f, inc_m = inc;
    const uint8_t ad = (uint8_t)(eo_ppmode && eo_ad_gain < 0.99f);   /* an ad break: its jingle plays on the lead, but plain: not the level's glides, scoops, echo or reverb */
    pp_gen_t pgl = PPG[eo_ppmode && eo_pplvl < PP_NLVL ? eo_pplvl : PP_NLVL];   /* Pitch Please: this level's instruments (or the usual ones) */
    static PLAT_POOL float fk_soup;                /* 0 to 1: the funk bridge's soupy sound (the lead and the pad go dark, deep in reverb and echo) */
    if ((part & 2u) && !ad && eo_ppmode && eo_pplvl == 2u)
        fk_soup += ((float)eo_fk_soup - fk_soup) * 0.015f;
    else if (part & 2u)
        fk_soup *= 0.9f;
    if (fk_soup > 0.001f && !ad) {
        pgl.mel_snd += 0.6f * fk_soup;
        pgl.mel_dly += 0.4f * fk_soup;
        pgl.mel_lp = pgl.mel_lp * (1.0f - 0.65f * fk_soup);
    }
    if (eo_ppmode && eo_pplvl == 3u && eo_rg_horn)   /* (the melodica steps back under the horns) */
        pgl.mel_g *= 0.35f;
    if (ad) {
        pgl.mel_dly = 0.0f;
        pgl.mel_snd *= 0.25f;
    }
    const pp_gen_t *pg = &pgl;
    const uint8_t pop = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 1u);   /* Level 2 (pop): the piano, the strings, the chorused lead */
    const uint8_t fk = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 2u);   /* Level 3 (funk) */
    const uint8_t rg = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 3u);   /* Level 4 (reggae) */
    const uint8_t chk = (uint8_t)(eo_ppmode && eo_ppchk && eo_pplvl == PP_NLVL);   /* the sound check's organ pad */
    const uint8_t rk = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 4u);
    const uint8_t st = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 6u);   /* Level 7 (storm) */
    const uint8_t ds = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 7u);   /* Level 8 (disco) */
    const uint8_t gs = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 11u);   /* Level 12 (gospel) */
    const uint8_t bq = (uint8_t)(eo_ppmode && !ad && (eo_pplvl == 9u || eo_pplvl == 10u || eo_pplvl == 12u));   /* (and Level 13, vivace) */
    const uint8_t vg = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 13u);
    const uint8_t mb = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 14u);   /* Level 15 (music box) */
    const uint8_t thm = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 17u);   /* Level 18 (the Ear Olympics theme) */
    const uint8_t sw = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 15u);   /* Level 16 (synthwave) */   /* Level 14 (prelude, in a Vangelis sound) */   /* Levels 10 (baroque) and 11 (waltz): the synth orchestra */
    const uint8_t bn = (uint8_t)(eo_ppmode && !ad && eo_pplvl == 8u);   /* Level 9 (bossa) */   /* Level 5 (rock) */
    static PLAT_POOL uint32_t beep_seen, smp_seen, smp_hseen, stop_seen, go_seen, up_seen, blub_seen, bass_seen;
    static PLAT_POOL float blub_pm, blub_mode, nz_lp, nz_lp2, nz_lp3, nz_lev, hm_lev, hm_p1, hm_p2, hm_p3, tn_lev, tn_p1, tn_p2;
    static float bend_s = 1.0f, blub_age = 1.0f, blub_dur = 0.07f, blub_up = 0.9f;
    static PLAT_POOL uint32_t rd_t, rd_step, rd_loops, rd_prog;
    static uint32_t nz_s = 0x2545F491u, rd_s = 0x9E3779B9u, rd_hold = 2u;
    static PLAT_POOL int32_t rd_tr;
    static PLAT_POOL float rd_mel, rd_wob, rd_lev, rd_duck, rd_lp, rd_lp2, rd_ph[9], rd_inc[9], rd_e[9], rd_g[9], rd_ac[9], rd_dc[9], rd_br, cr_ph;   /* nine voices: 0-7 chords, pads or bells, 8 the bass; gain, attack, decay each */
    static float cr_age = 9.0f;
    static PLAT_POOL uint8_t rd_w[9], rd_rr;
    static uint8_t rd_cur = 255u;
    static PLAT_POOL float dp_amp[4], dp_ph[4], dp_inc[4], dp_nz[4];   /* the raindrop voices */
    static PLAT_POOL uint32_t dp_seen, dp_next;
    static PLAT_POOL float sc_lev, sc_ph, sc_n1, sc_crk, sc_lp, sc_hp, sc_vp, sc_g, sc_a1[2], sc_a2[2], sc_y1[2], sc_y2[2], sc_env, sc_f0, sc_pe[6], sc_pp[6], sc_pc, sc_ci[3], sc_cenv, sc_cph, sc_wl;
    static PLAT_POOL uint32_t sc_cseen, sc_t, sc_syl, sc_nsyl, sc_pst, sc_ptick;
    static uint32_t sc_s = 0x1F2E3D4Cu;
    static uint32_t rd_len = 10176u;
    static PLAT_POOL uint32_t cr_seen;
    static PLAT_POOL uint32_t fb_seen;
    static PLAT_POOL float fr_lev, fr_p[16];
    static PLAT_POOL uint32_t sg_seen, sb_seen;
    static uint32_t sg_s = 2463534242u;
    static PLAT_POOL float sb_ph, sb_inc, sb_lp, mf_lev, mf_lp;
    static float sb_age = 9.0f;
    static PLAT_POOL int16_t mf_buf[2048];
    static PLAT_POOL float rd_prev;                                  /* the radio's last sample, sent into the reverb one sample late (the drifting-away wash) */
    static PLAT_POOL float fb_prev;                                  /* the last bubble sample, sent into the reverb one sample late */
    static PLAT_POOL float rv_env, rv_tgt, rv_p[3];                  /* a footstep's floor: the gliding level, its target, and three tones' phases */
    static PLAT_POOL uint32_t rv_par;
    static const float RV_F[3] = {82.0f, 131.0f, 196.0f}, RV_A[3] = {1.0f, 0.7f, 0.45f};
    static PLAT_POOL uint32_t mf_i;
    static PLAT_POOL float sg_ph, sg_pm, sg_note, sg_det;
    static float sg_age = 9.0f, sg_dur = 0.1f;
    static PLAT_POOL uint8_t sg_long;
    static PLAT_POOL float fb_ph, fb_inc;
    static float fb_age = 1.0f, fb_dur = 0.07f, fb_up = 0.9f, fb_gain = 0.5f;
    static PLAT_POOL float lf_ph[6], lf_lev[6], lf_d, lf_w1, lf_w2, lf_w3, lf_pph[3], lf_pinc[3], lf_plev[3], lf_plp, lf_kn, lf_hp;   /* Level 1's lo-fi voices: the Rhodes tines, the wow and flutter, the pad, and the sidechain */
    static float lf_a = 1.0f, lf_scd = 1.0f;
    static PLAT_POOL uint8_t lf_was;
    static PLAT_POOL float bass_tinc, fk_bph2, fk_bl, fk_bb, fk_benv, fk_swv, fk_vph, fk_lfo, fk_pl, fk_pb, fk_pvol, fk_brl1, fk_brl2, fk_brcut, fk_blen, fk_bvel, fk_bsc, fk_cenv, fk_clp, fk_chp;   /* Level 3 (funk): the squelchy bass, the filter sweep, the lead's vibrato, the clav, the brass, the pad */
    static float bass_len = 0.16f, fk_pf = 0.2f, fk_bage = 9.0f, fk_bfall = 1.0f;
    static PLAT_POOL float fk_cph[3], fk_cinc[3], fk_bp1[3], fk_bp2[3], fk_binc[3], fk_pph[3], fk_pph2[3], fk_pinc[3];
    static PLAT_POOL uint32_t fk_cseen, fk_bseen, fk_pcnt;
    static PLAT_POOL uint8_t fk_scoop;
    static PLAT_POOL float mg_len, mg_inc, mg_tinc, mg_ph, mg_ph2, mg_ph3, mg_vph, mg_l, mg_b;   /* Level 3's sustained synth line */
    static float mg_age = 9.0f;
    static PLAT_POOL uint32_t mg_seen;
    static PLAT_POOL uint32_t vc_seen, cp_seen, dv_seen;
    static uint32_t md_s = 0x51ED27u;
    static PLAT_POOL uint32_t so_seen, sy_seen;
    static PLAT_POOL float ds_phl, ds_phx[6], ds_phy[6], ds_phfb;
   /* disco: the lead's phaser */
    static PLAT_POOL float sy_inc, sy_m, sy_sl, sy_lp;   /* the synth riff */
    static float sy_age = 9.0f;
    static PLAT_POOL uint8_t so_on, so_fl;
    static PLAT_POOL float rk_pre, so_tinc, so_inc, so_lev, so_ph, so_ph2, so_ph3, so_vph, so_pick, so_age, so_c1, so_c2;   /* the amp's input filter; the solo guitar */
    static PLAT_POOL uint32_t ks_seen, ks_i[3], ks_len[3], tp_seen, tp_cnt, cr_seen2;
    static uint32_t tp_k = 12u, rk_s = 0xC0FFEEu;
    static PLAT_POOL float ks_fr[3], ks_prev[3], ks_mlp, ks_lev[3], rk_cab1, rk_cab2, rk_hp, rk_pres, tp_inc, tp_ph, tp_ph2, tp_env, cr_hp, cr_v;   /* rock: the strings, the cabinet, the tapping, the crash */
    static float ks_damp = 0.999f, cr_age2 = 9.0f;
    static PLAT_POOL float dr_brs_out;                 /* the backbeat swish, a sample late (dreamy sends it to the reverb) */
    static PLAT_POOL float vc_ph, vc_inc, vc_l1, vc_b1, vc_l2, vc_b2;   /* the vocoder chant */
    static float vc_age = 9.0f, vc_f1 = 0.05f, vc_f2 = 0.12f;
    static PLAT_POOL float cp_vel, cp_lp, cp_lp2;                                                 /* the handclap */
    static float cp_age = 9.0f;
    static PLAT_POOL float dv_ph, oo_l1, oo_b1, oo_l2, oo_b2, fk_phl, fk_phx[4], fk_phy[4];        /* the dive-bomb, the pad's choir, the phaser */
    static float dv_age = 9.0f;
    static PLAT_POOL float tk_l1, tk_b1, tk_l2, tk_b2;   /* the line's vibrato depth; the lead's talk box (two moving vowel filters) */
    static float mg_depth = 1.0f, tk_f1 = 0.04f, tk_f2 = 0.12f;
    static PLAT_POOL float fk_kf, fk_kae, fk_kph;   /* the 808 kick: its pitch drop, its level, its phase */
    static PLAT_POOL uint32_t lf_cc;
    static float lf_wob = 1.0f, lf_wp = 1.0f, lf_trm = 1.0f;
    static PLAT_POOL uint32_t wsh_seen;
    static uint32_t wsh_s = 0xBEEF123u;
    static PLAT_POOL float wsh_lo, wsh_bd;     /* the whoosh: white noise through a resonant filter that sweeps up */
    static float wsh_age = 9.0f;
    static PLAT_POOL uint32_t step_seen, knock_seen;
    static uint32_t knock_s = 22222u;
    static PLAT_POOL float step_ph, knock_ph, knock_lp;
    static float step_age = 1.0f, knock_age = 1.0f;
    static PLAT_POOL uint32_t snr_seen;
    static uint32_t snr_s = 0x1234567u;
    static PLAT_POOL float snr_ph, snr_lp, snr_lp2, kck_lp;
    static float snr_age = 1.0f, snr_v = 0.7f, pp_duck = 1.0f;
    static PLAT_POOL float g_inc, dl_buf[3859], dl_acc;   /* the jam: the gliding pitch of your notes, and an echo line (350 ms, kept at a quarter of the sample rate: 15 KB) */
    static PLAT_POOL uint32_t g_sil, dl_wp, dl_ph;
    static PLAT_POOL uint8_t dl_on;
    static PLAT_POOL float pop_s1, pn_ph[3], pn_inc[3], pn_e, pn_a, pop_pl, pop_ppl;   /* pop: the lead's chorus voice, the piano's notes, the strings' filters */
    static PLAT_POOL uint8_t pn_was;
    static PLAT_POOL float pop_og, hp_ph[6], hp_inc[6], hp_e[6];   /* pop: the octave double's level, and the harp's six voices */
    static PLAT_POOL uint32_t hp_seen, hp_left, hp_cnt, hp_rr;
    static PLAT_POOL int32_t hp_note;
    static PLAT_POOL uint32_t ch_seen, ch_t, ch_i, ch_gate;   /* the chant's clock, which of its six notes is next, and how long this one is held */
    static PLAT_POOL float ch_inc, ch_inc2, ch_inc3, ch_ph5, ch_ph, ch_ph2, ch_ph3, ch_ph4, ch_env, ch_nz, ch_nlp;
    static PLAT_POOL uint32_t ms_seen;             /* the first core's own copy of the kick's age (for Level 1's sidechain): the band owns the real one */
    static float ms_age = 1.0f;
    static PLAT_POOL uint32_t brs_seen;
    static uint32_t brs_s = 7771u;
    static PLAT_POOL float brs_lp, brs_lp2;
    static float brs_age = 1.0f, brs_v = 1.0f, brs_len = 0.1f;
    static PLAT_POOL uint32_t clk_seen;
    static uint32_t clk_s = 9181u;
    static PLAT_POOL float clk_ph, clk_lp;
    static float clk_age = 1.0f;
    static PLAT_POOL float blub_ph, blub_inc, bass_ph, bass_inc, bass_lp, bass_v, gong_ph[5], gong_e[5], gong_inc;
    static float bass_age = 1.0f, gong_age = 9.0f;
    static PLAT_POOL uint32_t gong_seen;
    static PLAT_POOL float pad_ph[3], pad_ph2[3], pad_inc[3], pad_lev, pad_lp, pad_lp2, pad_lfo;
    static float pad_w[3] = {0.5f, 0.5f, 0.5f};
    static PLAT_POOL uint32_t pad_cnt;
    static PLAT_POOL uint8_t stopping, rising;
    static PLAT_POOL float smp_g;        /* the intro music's level (it fades out over a few ms when stopped) */
    static PLAT_POOL uint8_t smp_run, smp_stop;
    static PLAT_POOL eo_theme_t th_st;   /* the intro theme's synth */
    static PLAT_POOL float th_send;      /* what it sends into the reverb, a sample late */
    static PLAT_POOL float beep_ph;
    static float beep_age = 1.0f;
    float cinc[CHORD_VOICES], ctgt[CHORD_VOICES];
    for (i = 0; i < CHORD_VOICES; i++) {
        int32_t cn = eo_chord_note[i];
        ctgt[i] = cn >= 0 ? CHORD_GAIN : 0.0f;
        cinc[i] = cn >= 0 ? eo_note_inc(cn) : 0.0f;
    }
    float xinc[3], pinc[3];
    for (i = 0; i < 3; i++) {
        int32_t xn = eo_xnote[i], pn = eo_padnote[i];
        xinc[i] = xn >= 0 ? eo_note_inc(xn) : 0.0f;
        pinc[i] = pn >= 0 ? eo_note_inc(pn) : 0.0f;
    }
    if (part & 2u) {                     /* the band's triggers */
    if (bass_seen != eo_bass_trig) {     /* a bass note: restart its pluck (a new note starts from silence, so no click) */
        bass_seen = eo_bass_trig;
        bass_age = 0.0f;
        bass_tinc = eo_note_inc(eo_bass_note);
        if (!(fk && eo_bass_slide))   /* (a funk bass note can slide in from the one before) */
            bass_inc = bass_tinc;
        bass_len = fk && eo_bass_len > 0.0f ? eo_bass_len : pg->b_len;
        fk_benv = 1.0f;
        bass_v = eo_bass_vel;
    }
    if (brs_seen != eo_brush_trig) {
        brs_seen = eo_brush_trig;
        brs_age = 0.0f;
        brs_v = eo_brush_vel;
        brs_len = (fk || rg) && eo_brush_open ? 0.24f : pg->brs_len;
    }
    if (snr_seen != eo_snare_trig) {
        snr_seen = eo_snare_trig;
        snr_age = 0.0f;
        snr_ph = 0.0f;
        snr_v = eo_snare_vel;
    }
    if (step_seen != eo_step_trig) {
        step_seen = eo_step_trig;
        step_age = 0.0f;
        step_ph = 0.0f;
        fk_kf = 1.0f;
        fk_kae = 1.0f;
        fk_kph = 0.0f;
        rv_tgt = 1.0f;
        rv_par = eo_step_trig & 1u;
    }
    }
    if (part & 1u) {
    if (ms_seen != eo_step_trig) {
        ms_seen = eo_step_trig;
        ms_age = 0.0f;
    }
    if (smp_seen != eo_smp_trig) {       /* the intro music starts from the top */
        smp_seen = eo_smp_trig;
        smp_g = 1.0f;
        smp_run = 1;
        smp_stop = 0;
        th_send = 0.0f;
        eo_theme_start(&th_st);          /* every play starts clean: its notes, levels and bends from the top */
    }
    if (eo_smp_kill) {                   /* silence now (app_panic); the theme needs nothing from the resource region */
        eo_smp_kill = 0;
        smp_run = 0;
    }
    if (smp_hseen != eo_smp_halt) {      /* and stops, fading out over a few ms */
        smp_hseen = eo_smp_halt;
        smp_stop = 1;
        eo_theme_halt(&th_st);           /* its notes go into their releases and the bends go back to the middle */
    }
    if (go_seen != eo_rec_go) {          /* the record is whole again */
        go_seen = eo_rec_go;
        stopping = 0;
        rising = 0;
        bend_s = 1.0f;
    }
    if (up_seen != eo_rec_up) {          /* the record spins up: very low, rising to full speed */
        up_seen = eo_rec_up;
        stopping = 0;
        rising = 1;
        bend_s = 0.04f;
    }
    if (stop_seen != eo_rec_stop) {      /* the record is slowing down */
        stop_seen = eo_rec_stop;
        stopping = 1;
    }
    if (gong_seen != eo_gong_trig) {     /* the gong: struck once, then left to ring */
        gong_seen = eo_gong_trig;
        gong_age = 0.0f;
        gong_ph[0] = gong_ph[1] = gong_ph[2] = gong_ph[3] = gong_ph[4] = 0.0f;
        gong_e[0] = gong_e[1] = gong_e[2] = gong_e[3] = gong_e[4] = 1.0f;
        gong_inc = eo_note_inc(eo_gong_note);
    }
    if (sg_seen != eo_sing_trig) {      /* Van sings a note: his own FM voice, held; a bad singer: scoops up into it, drifts flat, a wobbly vibrato that comes in late */
        sg_seen = eo_sing_trig;
        if (eo_sing_ms == 0u) {
            if (sg_age + 0.07f < sg_dur)
                sg_dur = sg_age + 0.07f;
        } else {
            sg_s ^= sg_s << 13;
            sg_s ^= sg_s >> 17;
            sg_s ^= sg_s << 5;
            sg_det = ((float)(sg_s >> 8) * (1.0f / 16777216.0f) - 0.5f) * 0.7f;   /* each note a little off, up to a third of a semitone */
            sg_note = (float)eo_sing_note;
            sg_dur = (float)eo_sing_ms * 0.001f;
            sg_long = eo_sing_long;
            sg_age = 0.0f;
            sg_ph = sg_pm = 0.0f;
        }
    }
    if (sb_seen != eo_sbass_trig) {
        sb_seen = eo_sbass_trig;
        sb_inc = eo_note_inc(eo_sbass_note);
        sb_age = 0.0f;
        sb_ph = 0.0f;
    }
    if (fb_seen != eo_fb_trig) {
        fb_seen = eo_fb_trig;
        fb_age = 0.0f;
        fb_ph = 0.0f;
        fb_inc = eo_note_inc(eo_fb_note);
        fb_dur = eo_fb_note < 70 ? 0.14f : 0.07f;   /* a low note is a rounder, slower plop; a high one a quick blip */
        fb_up = eo_fb_note < 70 ? 0.45f : 0.9f;
        fb_gain = (eo_fb_note < 70 ? 1.7f : 0.5f) * eo_fb_vol;     /* the low plops come up, the high blips go down */
    }
    if (blub_seen != eo_blub_trig) {
        blub_seen = eo_blub_trig;
        if (eo_blub_soft && blub_age < blub_dur) {   /* Van: never cut a bubble short: this letter stays silent */
        } else {
            blub_age = 0.0f;
            blub_ph = 0.0f;
            blub_inc = eo_note_inc(eo_blub_note);
            blub_mode = (float)eo_blub_soft;   /* latched: the voice never flips in the middle of a bubble (that was a click) */
            blub_dur = eo_blub_soft == 1 ? 0.11f : 0.07f;
            blub_up = eo_blub_soft ? eo_blub_glide : 0.9f;
            blub_pm = 0.0f;
        }
    }
    if (knock_seen != eo_knock_trig) {
        knock_seen = eo_knock_trig;
        knock_age = 0.0f;
        knock_ph = 0.0f;
        knock_lp = 0.0f;
    }
    if (wsh_seen != eo_wsh_trig) {
        wsh_seen = eo_wsh_trig;
        wsh_age = 0.0f;
        wsh_lo = wsh_bd = 0.0f;
    }
    if (clk_seen != eo_clock_trig) {
        clk_seen = eo_clock_trig;
        clk_age = 0.0f;
        clk_ph = 0.0f;
        clk_lp = 0.0f;
    }
    if (beep_seen != eo_beep_trig) {
        beep_seen = eo_beep_trig;
        beep_age = 0.0f;
        beep_ph = 0.0f;
    }
    if (note != last_note) {             /* a new note: the voices that change over time start again */
        if (note >= 0) {                 /* (a release restarts nothing: the tail just fades, or the partials would jump back up: a tap) */
            age = 0.0f;
            e1 = e2 = e3 = 1.0f;
            batk = 0.0f;
            ph2 = ph3 = 0.0f;
            s1l = s1b = s2l = s2b = 0.0f;
        }
        last_note = note;
    }
    if (vc == V_CATSAD && note >= 0) {   /* the fail sound: a long sad "meeeow", the pitch sagging and wobbling */
        float u = age * (1.0f / 0.8f);
        u = u > 1.0f ? 1.0f : u;
        f1 = 2.0f * fm_sinf(3.1415927f * (850.0f - 300.0f * u) / 44100.0f);
        f2 = 2.0f * fm_sinf(3.1415927f * (1500.0f - 600.0f * u) / 44100.0f);
        mamp = 1.0f - 0.3f * u;
        inc_m = inc * (1.0f - 0.45f * u) * (1.0f + 0.03f * u * fm_sinf(6.2831853f * 6.0f * age));
    } else if (vc == V_HOWL && note >= 0) {   /* a happy "awoooo": the pitch swoops up, holds with a little vibrato, and falls away */
        float u = age < 0.5f ? age * 2.0f : 1.0f, g = age < 0.35f ? age * (1.0f / 0.35f) : 1.0f, fall = age > 0.8f ? (age - 0.8f) * (1.0f / 0.35f) : 0.0f;
        fall = fall > 1.0f ? 1.0f : fall;
        f1 = 2.0f * fm_sinf(3.1415927f * (520.0f - 200.0f * u) / 44100.0f);     /* "aw" closing to "oo" */
        f2 = 2.0f * fm_sinf(3.1415927f * (1050.0f - 300.0f * u) / 44100.0f);
        mamp = 1.0f - 0.5f * fall;
        inc_m = inc * (0.72f + 0.28f * g) * (1.0f + 0.013f * g * fm_sinf(6.2831853f * 5.5f * age)) * (1.0f - 0.12f * fall);
    } else if ((vc == V_MEOW || vc == V_CATFX) && note >= 0) {
        /* "mee-ow": two resonances sweep from ee to ow. The pitch hardly moves for a melody's notes (you must copy
         * them), and rises and falls a lot for the cat's own success meow. */
        float u = age * (1.0f / 0.42f), sw;
        u = u > 1.0f ? 1.0f : u;
        sw = fm_sinf(3.1415927f * u);
        f1 = 2.0f * fm_sinf(3.1415927f * (400.0f + 500.0f * sw) / 44100.0f);
        f2 = 2.0f * fm_sinf(3.1415927f * (2200.0f - 1300.0f * u) / 44100.0f);
        mamp = 0.7f + 0.3f * sw;
        inc_m = inc * (1.0f + (vc == V_CATFX ? 0.14f : 0.006f) * sw);
        if (eo_jam_fx && vc == V_MEOW && age > 0.3f) {   /* a held note in the jam: the vibrato comes in slowly (about 0.5 s) and settles, 5.5 Hz */
            float vg = (age - 0.3f) * 2.0f;
            vg = vg > 1.0f ? 1.0f : vg;
            inc_m *= 1.0f + 0.011f * vg * fm_sinf(6.2831853f * 5.5f * age);
        }
    }
    while (plat_midi_in(&pkt, &port)) {  /* a MIDI keyboard plays the keys: notes 53 to 79 (F3 to G5) are the FM-1's 27 */
        uint32_t st = (pkt >> 8) & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if ((st == 0x90u || st == 0x80u) && d1 >= (uint32_t)KEY_NOTE0 && d1 < (uint32_t)(KEY_NOTE0 + NKEYS)) {
            uint32_t bit = 1u << (d1 - (uint32_t)KEY_NOTE0);
            if (st == 0x90u && d2)
                eo_midi_keys |= bit;
            else
                eo_midi_keys &= ~bit;
        }
    }
    }
    if (part & 1u) {                     /* the record's speed bend, a line for the block: the band reads it too */
        for (i = 0; i < n; i++) {
            if (rising) {                                        /* 1.1 s from a low growl up to the real pitch */
                bend_s += 1.0f / (44100.0f * 1.1f);
                if (bend_s >= 1.0f) {
                    bend_s = 1.0f;
                    rising = 0;
                }
            }
            if (stopping && bend_s > 0.0f) {                     /* 0.7 s from full speed to a stop */
                bend_s -= 1.0f / (44100.0f * 0.7f);
                if (bend_s < 0.0f)
                    bend_s = 0.0f;
            }
            rn_bnd[i] = bend_s;
        }
    }
    int job_ok = 0;
    if (part == 1u) {                    /* hand the band to the second core */
        rn_n = n;
        rn_q12 = master_q12;
        job_ok = plat_cpu2_run(rend_job, 0);
    }
    for (i = 0; i < n; i++) {
        float s, v = 0.0f, bend = rn_bnd[i];
        if (part & 1u) {
        voice_level += (target - voice_level) * vk;          /* ~10 ms attack and release (the ostinato: ~30 ms) */
        eo_drone_level += (dtarget - eo_drone_level) * 0.002f;
        gain_now += (gain - gain_now) * 0.004f;              /* ~5 ms: turning MASTER does not click */
        {
            float vinc = (vc == V_MEOW || vc == V_CATFX || vc == V_CATSAD || vc == V_HOWL) ? inc_m : inc;
            if (eo_jam_fx) {             /* portamento on your notes: the pitch slides to the next note (about 45 ms), unless it has been quiet for a good while */
                if (voice_level > 0.0005f)
                    g_sil = 0;
                else if (g_sil < 30000u)
                    g_sil++;
                if (g_sil >= 17640u || vc != V_WARM)
                    g_inc = vinc;
                else
                    g_inc += (vinc - g_inc) * 0.0005f;
                if (vc == V_WARM)
                    vinc = g_inc;
            }
            voice_phase += vinc * bend;
        }
        if (voice_phase >= 1.0f)
            voice_phase -= 1.0f;
        eo_drone_phase += dinc * bend;
        if (eo_drone_phase >= 1.0f)
            eo_drone_phase -= 1.0f;
        if (voice_level > 0.00002f) {
            switch (vc) {
            case V_WARM:
                if (eo_ppmode) {         /* Pitch Please: your part is a bass: the warm tone for weight plus a saw rounded off at about 800 Hz, so the harmonics still carry on the small speaker */
                    static PLAT_POOL float pbl;
                    float full = VOICE_GAIN * voice_vel * eo_voice_gain[vc] * eo_voice_trim, op = full > 0.0f ? voice_level / full : 0.0f;
                    op = op > 1.0f ? 1.0f : op;
                    pbl += (0.03f + 0.09f * op) * (eo_lookup(eo_wt_saw, voice_phase) - pbl);   /* the filter opens as the note comes in (about 400 Hz to 1.5 kHz) and closes as it lets go */
                    v = 0.6f * eo_lookup(eo_wt, voice_phase) + 0.9f * pbl;
                } else {
                    v = eo_lookup(eo_wt, voice_phase);
                }
                break;
            case V_TRI:
                v = eo_lookup(eo_wt_tri, voice_phase);
                break;
            case V_SQUARE:
                v = eo_lookup(eo_wt_sq, voice_phase);
                break;
            case V_PING:                 /* Chord Dogtor's soft bell: the same, but quieter */
            case V_BELL:                 /* inharmonic partials that die away at different speeds */
                ph2 += inc * 2.76f;
                ph3 += inc * 5.40f;
                if (ph2 >= 1.0f)
                    ph2 -= 1.0f;
                if (ph3 >= 1.0f)
                    ph3 -= 1.0f;
                if (batk < 1.0f)
                    batk += 1.0f / (44100.0f * 0.004f);
                if (batk > 1.0f)
                    batk = 1.0f;
                if (eo_rev) {            /* reversed: no decay, a swell that grows for 0.45 s (and stops when the key lifts) */
                    float g = age * (1.0f / 0.45f);
                    g = g > 1.0f ? 1.0f : g;
                    e1 = e2 = e3 = g * g;
                } else {
                    e1 *= 0.99993f;
                    e2 *= 0.99985f;
                    e3 *= 0.99970f;
                }
                v = 0.55f * batk * (fm_sinf(6.2831853f * voice_phase) * e1 + 0.5f * fm_sinf(6.2831853f * ph2) * e2 +
                             0.3f * fm_sinf(6.2831853f * ph3) * e3);
                break;
            case V_GONG: {               /* a low gong: inharmonic partials that die away slowly at different speeds, shimmering */
                float sh = 1.0f + 0.18f * fm_sinf(6.2831853f * 4.6f * age);
                ph2 += inc * 2.012f;
                ph3 += inc * 3.38f;
                if (ph2 >= 1.0f)
                    ph2 -= 1.0f;
                if (ph3 >= 1.0f)
                    ph3 -= 1.0f;
                if (batk < 1.0f)
                    batk += 1.0f / (44100.0f * 0.012f);
                if (batk > 1.0f)
                    batk = 1.0f;
                e1 *= 0.999990f;
                e2 *= 0.999972f;
                e3 *= 0.999930f;
                v = 0.55f * batk * sh * (fm_sinf(6.2831853f * voice_phase) * e1 + 0.55f * fm_sinf(6.2831853f * ph2) * e2 +
                                         0.35f * fm_sinf(6.2831853f * ph3) * e3);
                break;
            }
            case V_EPIANO: {             /* two-operator FM: a bright tine that settles into a soft tone */
                float m = fm_sinf(6.2831853f * voice_phase);
                e1 *= 0.99989f;
                e2 *= 0.99978f;
                v = 0.8f * e1 * fm_sinf(6.2831853f * voice_phase + 1.6f * e2 * m);
                break;
            }
            case V_PURR: {               /* a low rumble pulsing about 25 times a second */
                float in = eo_lookup(eo_wt_saw, voice_phase), pulse = 0.5f + 0.5f * fm_sinf(6.2831853f * 25.0f * age);
                s1l += 0.12f * (in - s1l);
                v = 0.9f * pulse * pulse * s1l;
                break;
            }
            default: {                   /* V_MEOW, V_CATFX, V_CATSAD: a bright saw through two moving resonances */
                float in = eo_lookup(eo_wt_saw, voice_phase), hp;
                hp = in - s1l - 0.25f * s1b;
                s1b += f1 * hp;
                s1l += f1 * s1b;
                hp = in - s2l - 0.25f * s2b;
                s2b += f2 * hp;
                s2l += f2 * s2b;
                v = 0.30f * mamp * (s1b + 0.8f * s2b);
                break;
            }
            }
        }
        age += 1.0f / 44100.0f;
        }
        {   /* Chord Dogtor: the chord's notes (a soft pad), and the heart monitor's beep (1 kHz, 0.1 s, fading) */
            uint32_t j;
            float cs = 0.0f, bv = 0.0f, tb = 0.0f, tw = 0.0f;
            static PLAT_POOL float pp_lp_a, pp_lp_b, pp_glide;
            static float mel_env = 1.0f;
            static PLAT_POOL uint32_t mseen;
            for (j = 0; (part & 2u) && j < CHORD_VOICES; j++) {
                eo_clev[j] += (ctgt[j] - eo_clev[j]) * (eo_pppad ? 0.0003f : 0.0012f);
                if (j == 3u && eo_ppmode) {      /* the top voice glides from note to note (portamento, about a third of a second) */
                    if (eo_clev[3] < 0.0005f || cinc[3] <= 0.0f)
                        pp_glide = cinc[3] > 0.0f ? cinc[3] : pp_glide;
                    else
                        pp_glide += (cinc[3] - pp_glide) * (eo_ppglide == 3u ? 0.0007f : eo_ppglide == 2u ? 0.00022f : eo_ppglide ? 0.00006f : 1.0f);   /* 2: a quick slide into the note (about 0.1 s), 1: the bridge's slow one (about 0.4 s) */
                    if (fk_scoop && eo_clev[3] >= 0.0005f) {   /* a scoop: the note starts two semitones under and slides up into place */
                        pp_glide *= 0.8909f;
                        fk_scoop = 0;
                    }
                    if (rk) {                    /* the lead guitar: a wide vibrato that comes in as the note holds (a whammy shake) */
                        fk_vph += 6.0f / 44100.0f;
                        if (fk_vph >= 1.0f)
                            fk_vph -= 1.0f;
                        eo_cph[j] += pp_glide * bend * (1.0f + 0.012f * (1.0f - mel_env) * fm_sinf(6.2831853f * fk_vph));
                    } else if (rg) {                    /* the melodica: a small, slow wavering */
                        fk_vph += 4.6f / 44100.0f;
                        if (fk_vph >= 1.0f)
                            fk_vph -= 1.0f;
                        eo_cph[j] += pp_glide * bend * (1.0f + 0.0025f * fm_sinf(6.2831853f * fk_vph));
                    } else if (pop) {                   /* the lead: a gentle vibrato, like a singer */
                        fk_vph += 5.2f / 44100.0f;
                        if (fk_vph >= 1.0f)
                            fk_vph -= 1.0f;
                        eo_cph[j] += pp_glide * bend * (1.0f + 0.0035f * fm_sinf(6.2831853f * fk_vph));
                    } else if (fk) {                    /* the lead's vibrato comes in as each note rings on */
                        fk_vph += 5.6f / 44100.0f;
                        if (fk_vph >= 1.0f)
                            fk_vph -= 1.0f;
                        eo_cph[j] += pp_glide * bend * (1.0f + 0.004f * (1.0f - mel_env) * fm_sinf(6.2831853f * fk_vph));
                    } else {
                        eo_cph[j] += pp_glide * bend;
                    }
                } else {
                    eo_cph[j] += cinc[j] * bend;
                }
                if (eo_cph[j] >= 1.0f)
                    eo_cph[j] -= 1.0f;
                if (eo_clev[j] > 0.00002f) {
                    if (eo_ppmode) {
                        float w;
                        if (j == 3u) {
                            if (mseen != eo_mtrig) {
                                mseen = eo_mtrig;
                                mel_env = 1.0f;
                                if (fk && eo_ppglide == 3u)
                                    fk_scoop = 1;
                            }
                            mel_env *= pg->mel_dec;
                            if (pg->steel) {     /* a steel drum: the note, its octave and its twelfth, dying away */
                                float ph = 6.2831853f * eo_cph[3];
                                w = (fm_sinf(ph) + 0.5f * fm_sinf(2.0f * ph) + 0.25f * fm_sinf(3.0f * ph)) * 0.6f;
                            } else {
                                w = eo_lookup(pp_wtsel(pg->mel_wt), eo_cph[3]);
                                if (ds) {        /* disco's lead (the slower line that comes in around 9 s): through a slow phaser (six all-pass stages swept by a slow wave, fed back a little, half dry, half through): the swirl */
                                    float lf, a2, y = w + ds_phfb * 0.65f;
                                    uint32_t q;
                                    ds_phl += 0.22f / 44100.0f;
                                    if (ds_phl >= 1.0f)
                                        ds_phl -= 1.0f;
                                    lf = 0.5f + 0.5f * fm_sinf(6.2831853f * ds_phl);
                                    a2 = 0.10f + 0.82f * lf;
                                    for (q = 0; q < 6u; q++) {
                                        float o = a2 * y + ds_phx[q] - a2 * ds_phy[q];
                                        ds_phx[q] = y;
                                        ds_phy[q] = o;
                                        y = o;
                                    }
                                    ds_phfb = y;
                                    w = 0.40f * w + 0.40f * y;   /* (deep: the notches sweep right through the sound) */
                                }
                                if (rk) {        /* the lead guitar: two saws a hair apart and an octave-down square, driven hard below (then the cabinet) */
                                    pop_s1 += pp_glide * bend * 1.004f;
                                    if (pop_s1 >= 1.0f)
                                        pop_s1 -= 1.0f;
                                    w = 0.6f * w + 0.5f * eo_lookup(eo_wt_saw, pop_s1);
                                }
                                if (rg) {        /* a melodica (Augustus Pablo): a reedy square and saw, a breath of air on it */
                                    float nb;
                                    md_s ^= md_s << 13;
                                    md_s ^= md_s >> 17;
                                    md_s ^= md_s << 5;
                                    nb = (float)(int32_t)(md_s >> 8) / 8388608.0f - 1.0f;
                                    md_lp += 0.25f * (nb - md_lp);
                                    w = 0.55f * eo_lookup(eo_wt_sq, eo_cph[3]) + 0.45f * eo_lookup(eo_wt_saw, eo_cph[3]) + 0.18f * md_lp;
                                }
                                if (fk) {        /* a talk box (Roger Troutman): the lead sings a vowel that changes with every note (oo, ah, ee, oh) */
                                    static const float VW[4][2] = {{300.0f, 870.0f}, {730.0f, 1090.0f}, {270.0f, 2290.0f}, {570.0f, 840.0f}};
                                    uint32_t vi = eo_mtrig & 3u;
                                    float h1, h2;
                                    tk_f1 += (VW[vi][0] * 1.4247e-4f - tk_f1) * 0.0012f;
                                    tk_f2 += (VW[vi][1] * 1.4247e-4f - tk_f2) * 0.0012f;
                                    h1 = w - tk_l1 - 0.22f * tk_b1;
                                    tk_b1 += tk_f1 * h1;
                                    tk_l1 += tk_f1 * tk_b1;
                                    h2 = w - tk_l2 - 0.22f * tk_b2;
                                    tk_b2 += tk_f2 * h2;
                                    tk_l2 += tk_f2 * tk_b2;
                                    w = 0.30f * w + 0.8f * (tk_b1 + 0.8f * tk_b2);
                                }
                                if (pop) {       /* a warm lead like a layered voice: a triangle and a soft sine, doubled a few cents sharp */
                                    pop_s1 += pp_glide * bend * 1.0052f;
                                    if (pop_s1 >= 1.0f)
                                        pop_s1 -= 1.0f;
                                    w = (0.6f * eo_lookup(eo_wt_tri, eo_cph[3]) + 0.45f * eo_lookup(eo_wt_tri, pop_s1) + 0.35f * eo_lookup(eo_wt_sn, eo_cph[3]) + 0.12f * w) * 0.85f;
                                    pop_og += ((eo_pop_oct ? 1.0f : 0.0f) - pop_og) * 0.0008f;   /* the octave double eases in and out (never a click) */
                                    if (pop_og > 0.001f) {
                                        float q = eo_cph[3] * 2.0f;
                                        q -= (float)(int32_t)q;
                                        w += pop_og * 0.55f * (eo_lookup(eo_wt_tri, q) + 0.3f * eo_lookup(eo_wt_sn, q));
                                    }
                                }
                            }
                            tw += w * eo_clev[3] * mel_env;
                        } else {
                            static PLAT_POOL float pp_c2[3];       /* a second, slightly sharp copy of each chord note: a unison that thickens a single oscillator */
                            pp_c2[j] += cinc[j] * bend * 1.0045f;
                            if (pp_c2[j] >= 1.0f)
                                pp_c2[j] -= 1.0f;
                            if (!pg->lofi && !fk && !pop && !chk)
                            tb += (eo_lookup(pp_wtsel(pg->st_wt), eo_cph[j]) + 0.6f * eo_lookup(pp_wtsel(pg->st_wt), pp_c2[j])) * 0.8f * eo_clev[j];
                        }
                    } else {
                        cs += eo_lookup(eo_wt, eo_cph[j]) * eo_clev[j];
                    }
                }
            }
            if (eo_ppmode && (part & 2u)) {
                static PLAT_POOL float pp_stenv;
                static PLAT_POOL uint8_t pp_stwas;
                float sa, fkm = 0.0f;
                {                                    /* a stab is a pluck: the filter opens on each new chord and closes again (about 150 ms) */
                    uint8_t on = ctgt[0] > 0.01f;
                    if (on && !pp_stwas)
                        pp_stenv = 1.0f;
                    pp_stwas = on;
                    pp_stenv *= 0.99985f;
                }
                sa = pg->st_lp * (1.0f + 1.6f * pp_stenv);
                if (pg->lofi) {                      /* Level 1: a Rhodes-style electric piano (two-operator tines with a bell on the front, a soft 10 ms attack, a long natural decay, a slow tremolo and a little wow and flutter), and a pad high above */
                    float wob, trm, wp, sm = 0.0f, pd = 0.0f, idx = (0.14f + 0.50f * pp_stenv) * 0.15915f;
                    uint32_t k;
                    uint8_t on2 = ctgt[0] > 0.01f;
                    if (on2 && !lf_was) {
                        lf_a = 0.0f;
                        lf_d = 1.0f;
                    }
                    lf_was = on2;
                    lf_a += (1.0f - lf_a) * 0.0025f;
                    lf_d *= 0.999988f;
                    lf_w1 += 0.31f / 44100.0f;
                    lf_w2 += 5.1f / 44100.0f;
                    lf_w3 += 4.6f / 44100.0f;
                    if (lf_w1 >= 1.0f)
                        lf_w1 -= 1.0f;
                    if (lf_w2 >= 1.0f)
                        lf_w2 -= 1.0f;
                    if (lf_w3 >= 1.0f)
                        lf_w3 -= 1.0f;
                    if ((lf_cc++ & 31u) == 0u) {         /* the slow wobbles are worked out once every 32 samples: nobody can hear the difference, and the chip has less to do */
                        lf_wob = 1.0f + 0.0011f * eo_lookup(eo_wt_sn, lf_w1) + 0.0006f * eo_lookup(eo_wt_sn, lf_w2);
                        lf_wp = 1.0f + 0.0030f * eo_lookup(eo_wt_sn, lf_w1) + 0.0016f * eo_lookup(eo_wt_sn, lf_w2);
                        lf_trm = 1.0f + 0.10f * eo_lookup(eo_wt_sn, lf_w3);
                    }
                    wob = lf_wob;
                    wp = lf_wp;
                    trm = lf_trm;
                    for (k = 0; k < 6u; k++) {
                        float tg = (k < 3u ? ctgt[k] > 0.01f : xinc[k - 3u] > 0.0f) ? 1.0f : 0.0f, inc = k < 3u ? cinc[k] : xinc[k - 3u], ph;
                        if (tg == 0.0f && lf_lev[k] <= 0.0002f) {   /* a silent voice costs nothing */
                            lf_lev[k] = 0.0f;
                            continue;
                        }
                        lf_lev[k] += (tg - lf_lev[k]) * (tg > lf_lev[k] ? 0.01f : 0.0004f);
                        if (inc > 0.0f)
                            lf_ph[k] += inc * bend * wob * (1.0f + (float)(k & 1u) * 0.0008f);
                        if (lf_ph[k] >= 1.0f)
                            lf_ph[k] -= 1.0f;
                        ph = lf_ph[k];
                        if (lf_lev[k] > 0.0002f) {       /* a tine: a sine bent by a sine of its own pitch (two table lookups; the bend dies away with the note) */
                            float q = ph + 4.0f + idx * eo_lookup(eo_wt_sn, ph);
                            q -= (float)(int32_t)q;
                            sm += eo_lookup(eo_wt_sn, q) * lf_lev[k] * (k < 3u ? 1.0f : 0.65f);
                        }
                    }
                    tb = sm * lf_a * lf_d * trm * 0.28f;
                    lf_hp += 0.0285f * (tb - lf_hp);   /* a low shelf: about 8 dB off below 200 Hz, so the bass and your note own the bottom */
                    tb -= 0.6f * lf_hp;
                    sa = 0.24f * (1.0f + 0.5f * pp_stenv);
                    for (k = 0; k < 3u; k++) {
                        float tg = pinc[k] > 0.0f ? 1.0f : 0.0f;
                        if (tg == 0.0f && lf_plev[k] <= 0.0002f) {
                            lf_plev[k] = 0.0f;
                            continue;
                        }
                        lf_plev[k] += (tg - lf_plev[k]) * (tg > lf_plev[k] ? 0.00006f : 0.0001f);
                        if (pinc[k] > 0.0f)
                            lf_pinc[k] += (lf_pinc[k] > 0.0f ? (pinc[k] - lf_pinc[k]) * 0.0004f : pinc[k]);
                        lf_pph[k] += lf_pinc[k] * bend * wp * (1.0f + (float)k * 0.0006f);
                        if (lf_pph[k] >= 1.0f)
                            lf_pph[k] -= 1.0f;
                        if (lf_plev[k] > 0.0002f)
                            pd += eo_lookup(eo_wt_pad, lf_pph[k]) * 0.85f * lf_plev[k];
                    }
                    lf_plp += 0.35f * (pd * 0.011f - lf_plp);
                } else {
                    lf_plp = 0.0f;
                }
                sa = sa > 0.7f ? 0.7f : sa;
                if (fk) {                            /* Level 3 (funk): the clav, the brass and the spacey pad, each its own voice */
                    float x, a;
                    uint32_t k;
                    fk_swv += (eo_fk_sw - fk_swv) * 0.00005f;
                    if (fk_cseen != eo_fk_cl_trig) {         /* the clav: a narrow pulse, nasal, with a quick wah that closes on each chop */
                        fk_cseen = eo_fk_cl_trig;
                        fk_cenv = eo_fk_cl_vel;
                        for (k = 0; k < 3u; k++)
                            fk_cinc[k] = eo_fk_cl[k] >= 0 ? eo_note_inc(eo_fk_cl[k]) : 0.0f;
                    }
                    if (fk_cenv > 0.0004f) {
                        float w = 0.18f + 0.22f * fk_swv;
                        x = 0.0f;
                        for (k = 0; k < 3u; k++) {
                            if (fk_cinc[k] > 0.0f) {
                                fk_cph[k] += fk_cinc[k];
                                if (fk_cph[k] >= 1.0f)
                                    fk_cph[k] -= 1.0f;
                                x += fk_cph[k] < w ? 1.0f : -1.0f;
                            }
                        }
                        fk_clp += (0.10f + 0.38f * fk_cenv + 0.12f * fk_swv) * (x - fk_clp);
                        fk_chp += 0.05f * (fk_clp - fk_chp);
                        fkm += (fk_clp - fk_chp) * fk_cenv * 0.19f;
                        fk_cenv *= 0.99965f;
                    }
                    if (fk_bseen != eo_fk_br_trig) {         /* the brass: two detuned saws a note, a bright filter that blats open and closes, a scoop up into the note and a fall at the end */
                        fk_bseen = eo_fk_br_trig;
                        fk_bage = 0.0f;
                        fk_bvel = eo_fk_br_vel;
                        fk_blen = eo_fk_br_len;
                        fk_bsc = 1.0f;
                        fk_bfall = 1.0f;
                        fk_brcut = 1.0f;
                        for (k = 0; k < 3u; k++)
                            fk_binc[k] = eo_fk_br[k] >= 0 ? eo_note_inc(eo_fk_br[k]) : 0.0f;
                    }
                    if (fk_bage < fk_blen + 0.14f) {
                        float att = fk_bage < 0.008f ? fk_bage * 125.0f : 1.0f, rl = fk_bage > fk_blen ? 1.0f - (fk_bage - fk_blen) * 7.0f : 1.0f, rt;
                        fk_bsc *= 0.9989f;
                        if (fk_bage > fk_blen && fk_bfall > 0.84f)
                            fk_bfall -= 0.00004f;
                        rt = (1.0f - 0.045f * fk_bsc) * fk_bfall;
                        x = 0.0f;
                        for (k = 0; k < 3u; k++) {
                            if (fk_binc[k] > 0.0f) {
                                fk_bp1[k] += fk_binc[k] * rt;
                                fk_bp2[k] += fk_binc[k] * rt * 1.007f;
                                if (fk_bp1[k] >= 1.0f)
                                    fk_bp1[k] -= 1.0f;
                                if (fk_bp2[k] >= 1.0f)
                                    fk_bp2[k] -= 1.0f;
                                x += eo_lookup(eo_wt_saw, fk_bp1[k]) + eo_lookup(eo_wt_saw, fk_bp2[k]);
                            }
                        }
                        fk_brcut *= 0.9996f;
                        a = 0.07f + 0.34f * fk_brcut + 0.06f * fk_swv;
                        fk_brl1 += a * (x - fk_brl1);
                        fk_brl2 += a * (fk_brl1 - fk_brl2);
                        fkm += fk_brl2 * att * (rl < 0.0f ? 0.0f : rl) * fk_bvel * 0.045f;
                        fk_bage += 1.0f / 44100.0f;
                    }
                    if (mg_seen != eo_mg_trig) {         /* the sustained line: a note that scoops up into place, then a deep vibrato that grows in (a Minimoog lead, a la Bernie Worrell) */
                        mg_seen = eo_mg_trig;
                        mg_age = 0.0f;
                        mg_len = (float)eo_mg_ms * 0.001f;
                        mg_tinc = eo_note_inc(eo_mg_note);
                        mg_inc = eo_note_inc(eo_mg_note - 4);
                        mg_l = mg_b = 0.0f;
                        mg_depth = eo_mg_depth;
                    }
                    if (mg_age < mg_len + 0.3f) {
                        float att = mg_age < 0.02f ? mg_age * 50.0f : 1.0f, rl = mg_age > mg_len ? 1.0f - (mg_age - mg_len) * 3.3f : 1.0f, vg = mg_age * 1.7f, fcm, hi, vib;
                        vg = vg > 1.0f ? 1.0f : vg;
                        mg_inc += (mg_tinc - mg_inc) * 0.00022f;
                        mg_vph += 5.7f / 44100.0f;
                        if (mg_vph >= 1.0f)
                            mg_vph -= 1.0f;
                        vib = 1.0f + (0.004f + 0.011f * vg) * mg_depth * fm_sinf(6.2831853f * mg_vph);
                        mg_ph += mg_inc * vib;
                        mg_ph2 += mg_inc * vib * 1.007f;
                        mg_ph3 += mg_inc * vib * 0.5f;
                        mg_ph -= (float)(int32_t)mg_ph;
                        mg_ph2 -= (float)(int32_t)mg_ph2;
                        mg_ph3 -= (float)(int32_t)mg_ph3;
                        x = eo_lookup(eo_wt_saw, mg_ph) + eo_lookup(eo_wt_saw, mg_ph2) + 0.7f * eo_lookup(eo_wt_sq, mg_ph3);
                        fcm = (1000.0f + 1700.0f * (mg_age > 0.5f ? 1.0f : mg_age * 2.0f)) * 1.4247e-4f;
                        mg_l += fcm * mg_b;
                        hi = x - mg_l - 0.28f * mg_b;
                        mg_b += fcm * hi;
                        fkm += mg_l * att * (rl < 0.0f ? 0.0f : rl) * 0.045f;
                        mg_age += 1.0f / 44100.0f;
                    }
                    if (vc_seen != eo_vc_trig) {         /* the vocoder chant: a robot voice, a buzzy saw on one low note shaped by a vowel, short and gated: "funk, funk" */
                        vc_seen = eo_vc_trig;
                        vc_age = 0.0f;
                        vc_inc = eo_note_inc(eo_vc_note);
                    }
                    if (vc_age < 0.12f) {
                        uint32_t vi = eo_vc_vow & 3u;
                        float en = (vc_age < 0.004f ? vc_age * 250.0f : 1.0f) * (1.0f - vc_age * (1.0f / 0.12f)), h1, h2, src;
                        vc_f1 += (PP_VW[vi][0] * 1.4247e-4f - vc_f1) * 0.004f;
                        vc_f2 += (PP_VW[vi][1] * 1.4247e-4f - vc_f2) * 0.004f;
                        vc_ph += vc_inc;
                        vc_ph -= (float)(int32_t)vc_ph;
                        src = eo_lookup(eo_wt_saw, vc_ph) + 0.5f * eo_lookup(eo_wt_sq, vc_ph);
                        h1 = src - vc_l1 - 0.2f * vc_b1;
                        vc_b1 += vc_f1 * h1;
                        vc_l1 += vc_f1 * vc_b1;
                        h2 = src - vc_l2 - 0.2f * vc_b2;
                        vc_b2 += vc_f2 * h2;
                        vc_l2 += vc_f2 * vc_b2;
                        fkm += (vc_b1 + 0.8f * vc_b2) * en * 0.09f;
                        vc_age += 1.0f / 44100.0f;
                    }
                    if (cp_seen != eo_clap_trig) {       /* the handclap: doubled and a little loose, a hair behind the snare */
                        cp_seen = eo_clap_trig;
                        cp_age = -0.010f;
                        cp_vel = eo_clap_vel;
                    }
                    if (cp_age < 0.17f) {
                        float en = pp_clap_env(cp_age) + 0.6f * pp_clap_env(cp_age - 0.017f), nzc;
                        snr_s ^= snr_s << 13;
                        snr_s ^= snr_s >> 17;
                        snr_s ^= snr_s << 5;
                        nzc = (float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f;
                        cp_lp += 0.30f * (nzc - cp_lp);
                        cp_lp2 += 0.09f * (cp_lp - cp_lp2);
                        fkm += (cp_lp - cp_lp2) * en * cp_vel * 0.16f;
                        cp_age += 1.0f / 44100.0f;
                    }
                    if (dv_seen != eo_dv_trig) {
                        dv_seen = eo_dv_trig;
                        dv_age = 0.0f;
                    }
                    if (dv_age < 0.55f) {                /* a dive-bomb: a high note that falls the whole way down, in the break before the ensemble hits */
                        float t = 1.0f - dv_age * (1.0f / 0.55f), fr = 110.0f + 2300.0f * t * t * t, ph;
                        dv_ph += fr / 44100.0f * (1.0f + 0.012f * fm_sinf(6.2831853f * 7.0f * dv_age));
                        dv_ph -= (float)(int32_t)dv_ph;
                        ph = dv_ph;
                        fkm += (eo_lookup(eo_wt_tri, ph) + 0.5f * eo_lookup(eo_wt_sq, ph)) * (dv_age < 0.01f ? dv_age * 100.0f : 1.0f) * t * 0.035f;
                        dv_age += 1.0f / 44100.0f;
                    }
                    fk_pvol += (eo_fk_pd_vol - fk_pvol) * 0.00008f;
                    if (fk_pvol > 0.0005f) {                 /* the pad: slow glides between the chords, through a resonant filter that wanders (the sweep) */
                        float hi;
                        x = 0.0f;
                        for (k = 0; k < 3u; k++) {
                            float tg = eo_fk_pd[k] >= 0 ? eo_note_inc(eo_fk_pd[k]) : fk_pinc[k];
                            fk_pinc[k] += (tg - fk_pinc[k]) * 0.00008f;
                            fk_pph[k] += fk_pinc[k];
                            fk_pph2[k] += fk_pinc[k] * 1.006f;
                            if (fk_pph[k] >= 1.0f)
                                fk_pph[k] -= 1.0f;
                            if (fk_pph2[k] >= 1.0f)
                                fk_pph2[k] -= 1.0f;
                            x += eo_lookup(eo_wt_saw, fk_pph[k]) + eo_lookup(eo_wt_saw, fk_pph2[k]);
                        }
                        if ((fk_pcnt++ & 15u) == 0u) {
                            fk_lfo += 16.0f * 0.23f / 44100.0f;
                            if (fk_lfo >= 1.0f)
                                fk_lfo -= 1.0f;
                            fk_pf = (380.0f + 1500.0f * (0.5f + 0.5f * fm_sinf(6.2831853f * fk_lfo)) + 1300.0f * fk_swv) * 1.4247e-4f * (1.0f - 0.55f * fk_soup);
                        }
                        fk_pl += fk_pf * fk_pb;
                        hi = x - fk_pl - 0.30f * fk_pb;
                        fk_pb += fk_pf * hi;
                        fkm += fk_pl * fk_pvol * 0.035f;
                        {                            /* the group "ooh": the pad's chord through two vowel filters that drift between oo and ah */
                            float vm = 0.5f + 0.5f * fm_sinf(6.2831853f * fk_lfo), g1 = (300.0f + 430.0f * vm) * 1.4247e-4f, g2 = (870.0f + 220.0f * vm) * 1.4247e-4f, h1, h2;
                            h1 = x - oo_l1 - 0.22f * oo_b1;
                            oo_b1 += g1 * h1;
                            oo_l1 += g1 * oo_b1;
                            h2 = x - oo_l2 - 0.22f * oo_b2;
                            oo_b2 += g2 * h2;
                            oo_l2 += g2 * oo_b2;
                            fkm += (oo_b1 + 0.8f * oo_b2) * fk_pvol * 0.02f;
                        }
                    }
                    {                                /* a slow phaser over the clav, the brass, the line and the pad: four all-pass stages that sweep (half dry, half through) */
                        float lf, a2, y = fkm;
                        uint32_t q;
                        fk_phl += 0.27f / 44100.0f;
                        if (fk_phl >= 1.0f)
                            fk_phl -= 1.0f;
                        lf = 0.5f + 0.5f * fm_sinf(6.2831853f * fk_phl);
                        a2 = 0.12f + 0.68f * lf * lf;
                        for (q = 0; q < 4u; q++) {
                            float o = a2 * y + fk_phx[q] - a2 * fk_phy[q];
                            fk_phx[q] = y;
                            fk_phy[q] = o;
                            y = o;
                        }
                        fkm = 0.62f * fkm + 0.38f * y;
                    }
                }
                if (chk)                             /* the sound check's organ pad */
                    pp_voice_check(&fkm, bend);
                if (rk) {                            /* rock: the rhythm guitar (three plucked strings), the tapping, the crash, all through a guitar cabinet */
                    uint32_t k;
                    float gs = 0.0f, g;
                    if (ks_seen != eo_rk_gt_trig) {       /* a pluck: each string's line is filled with a burst of noise (the pick), brighter when it is struck open */
                        ks_seen = eo_rk_gt_trig;
                        ks_damp = eo_rk_mute ? 0.93f : 0.9985f;
                        for (k = 0; k < 3u; k++) {
                            uint32_t q;
                            float lp = 0.0f, f;
                            if (eo_rk_gt[k] < 0) {
                                ks_lev[k] = 0.0f;
                                continue;
                            }
                            f = 440.0f * fm_powf(2.0f, ((float)eo_rk_gt[k] - 69.0f) / 12.0f) * eo_keymul;   /* (in the song's key) */
                            ks_fr[k] = 44100.0f / f - 0.5f;
                            ks_len[k] = (uint32_t)ks_fr[k];
                            if (ks_len[k] >= KS_N - 2u)
                                ks_len[k] = KS_N - 2u;
                            ks_fr[k] -= (float)(uint32_t)ks_fr[k];
                            for (q = 0; q < ks_len[k] + 1u; q++) {
                                rk_s ^= rk_s << 13;
                                rk_s ^= rk_s >> 17;
                                rk_s ^= rk_s << 5;
                                lp += (eo_rk_mute ? 0.35f : 0.7f) * (((float)(int32_t)(rk_s >> 8) / 8388608.0f - 1.0f) - lp);
                                eo_ks[k][q] = lp * eo_rk_gvel;
                            }
                            ks_i[k] = 0;
                            ks_prev[k] = 0.0f;
                            ks_lev[k] = 1.0f;
                        }
                    }
                    for (k = 0; k < 3u; k++) {
                        uint32_t n2, i2;
                        float y, a2;
                        if (ks_lev[k] <= 0.0f)
                            continue;
                        n2 = ks_len[k] + 1u;
                        i2 = ks_i[k] + 1u >= n2 ? 0u : ks_i[k] + 1u;
                        y = eo_ks[k][ks_i[k]];
                        a2 = y + (eo_ks[k][i2] - y) * ks_fr[k];
                        eo_ks[k][ks_i[k]] = 0.5f * (a2 + ks_prev[k]) * ks_damp;   /* (the loop's filter: each trip round the string a little duller and quieter) */
                        ks_prev[k] = a2;
                        ks_i[k] = i2;
                        gs += a2;
                    }
                    if (eo_rk_mute) {                     /* palm-muted: the chug is darker */
                        ks_mlp += 0.25f * (gs - ks_mlp);
                        gs = ks_mlp * 1.4f;
                    }
                    if (tp_seen != eo_rk_tap_trig) {      /* tapping: twelve quick notes over the chord, three a beat-sixth (tap high, pull off, pull off), climbing */
                        tp_seen = eo_rk_tap_trig;
                        tp_k = 0;
                        tp_cnt = 0;
                    }
                    if (tp_k == 12u && tp_cnt == 0u && tp_env > 0.0f) {   /* the run's last note rings into the downbeat, then lets go */
                        so_on = 0;
                        tp_env = 0.0f;
                    } else if (tp_k == 12u && tp_cnt) {
                        tp_cnt--;
                    }
                    if (tp_k < 12u) {
                        if (tp_cnt == 0u) {
                            static const int8_t TP[12] = {12, 7, 4, 12, 7, 4, 16, 12, 7, 19, 16, 12};
                            int32_t base = eo_rk_tap[0] + 12;
                            tp_inc = eo_note_inc(base + TP[tp_k] - 12 + (TP[tp_k] == 4 || TP[tp_k] == 16 ? (eo_rk_tap[1] - eo_rk_tap[0] - 4) : 0));
                            so_tinc = so_inc = tp_inc;       /* (played on the solo guitar: the same amp and tone, hammered and pulled off) */
                            so_on = 1;
                            so_fl = 0;
                            so_pick = 0.5f;
                            so_age = 0.0f;
                            tp_env = 1.0f;
                            tp_k++;
                            tp_cnt = tp_k == 12u ? eo_rk_tap_gap * 2u : eo_rk_tap_gap;
                        } else {
                            tp_cnt--;
                        }
                    }
                    if (0) {
                        tp_ph += tp_inc;
                        tp_ph2 += tp_inc * 1.004f;
                        tp_ph -= (float)(int32_t)tp_ph;
                        tp_ph2 -= (float)(int32_t)tp_ph2;
                        tw += (eo_lookup(eo_wt_saw, tp_ph) + 0.5f * eo_lookup(eo_wt_saw, tp_ph2)) * tp_env * 0.35f;
                        tp_env *= 0.99985f;
                    }
                    rk_pre += 0.06f * (gs - rk_pre);     /* (the amp's input: the low end tamed before the drive, so the distortion bites and does not flub) */
                    g = (gs - 0.6f * rk_pre) * 9.0f;
                    g = g / (1.0f + (g < 0.0f ? -g : g));
                    g *= 3.0f;                           /* (a second stage: more sustain, more grind) */
                    /* the amp: driven into a soft clip, then the cabinet (low end cut below about 90 Hz, a presence bump, everything over about 3 kHz rolled off: crunch, not fizz) */
                    g = g / (1.0f + (g < 0.0f ? -g : g));
                    rk_hp += 0.013f * (g - rk_hp);
                    g -= rk_hp;
                    rk_cab1 += 0.33f * (g - rk_cab1);
                    rk_cab2 += 0.33f * (rk_cab1 - rk_cab2);
                    rk_pres += 0.08f * (rk_cab2 - rk_pres);
                    fkm += (rk_cab2 + 0.6f * (rk_cab2 - rk_pres)) * 0.075f;
                    if (so_seen != eo_rk_so_trig) {       /* the solo: a new picked note (or a bend up into it, or a dive-bomb down from it) */
                        so_seen = eo_rk_so_trig;
                        so_tinc = eo_rk_so_note >= 0 ? eo_note_inc(eo_rk_so_note) : so_tinc;
                        so_fl = eo_rk_so_fl;
                        if (eo_rk_so_note < 0) {
                            so_on = 0;
                        } else {
                            if (!so_on || so_inc <= 0.0f)
                                so_inc = so_tinc;
                            if (so_fl == 1u)
                                so_inc = so_tinc * 0.8909f;     /* a bend: from a tone under, pushed up */
                            so_on = 1;
                            so_pick = 1.0f;
                            so_age = 0.0f;
                        }
                    }
                    so_lev += ((so_on ? 1.0f : 0.0f) - so_lev) * (so_on ? 0.02f : 0.002f);
                    if (so_lev > 0.0005f) {
                        float x2, vb, y2;
                        if (so_fl == 2u)
                            so_tinc *= 0.99996f;                /* the dive: the whammy bar pushed all the way down */
                        so_inc += (so_tinc - so_inc) * (so_fl == 1u ? 0.0006f : 0.05f);
                        so_vph += 6.2f / 44100.0f;
                        if (so_vph >= 1.0f)
                            so_vph -= 1.0f;
                        vb = so_age > 0.25f ? 1.0f + 0.010f * fm_sinf(6.2831853f * so_vph) : 1.0f;
                        so_ph += so_inc * vb;
                        so_ph2 += so_inc * vb * 1.005f;
                        so_ph3 += so_inc * vb * 0.5f;
                        so_ph -= (float)(int32_t)so_ph;
                        so_ph2 -= (float)(int32_t)so_ph2;
                        so_ph3 -= (float)(int32_t)so_ph3;
                        x2 = eo_lookup(eo_wt_saw, so_ph) + 0.7f * eo_lookup(eo_wt_saw, so_ph2) + 0.4f * eo_lookup(eo_wt_sq, so_ph3);
                        so_pick *= 0.995f;
                        y2 = x2 * (1.0f - 0.35f * so_pick) * 4.0f;
                        y2 = y2 / (1.0f + (y2 < 0.0f ? -y2 : y2));
                        so_c1 += 0.30f * (y2 - so_c1);
                        so_c2 += 0.30f * (so_c1 - so_c2);
                        fkm += so_c2 * so_lev * 0.11f;
                        so_age += 1.0f / 44100.0f;
                    }
                    if (sy_seen != eo_rk_sy_trig) {       /* the synth riff: a hard-sync lead (a saw reset by a lower one, its tone swept by an envelope), short and bright */
                        sy_seen = eo_rk_sy_trig;
                        sy_inc = eo_note_inc(eo_rk_sy_note);
                        sy_age = 0.0f;
                    }
                    if (sy_age < 0.14f) {
                        float env = (sy_age < 0.003f ? sy_age * 333.0f : 1.0f) * (sy_age > 0.09f ? (0.14f - sy_age) * 20.0f : 1.0f), rat = 1.6f + 2.2f * (1.0f - sy_age * 7.0f > 0.0f ? 1.0f - sy_age * 7.0f : 0.0f), o;
                        sy_m += sy_inc;
                        sy_sl += sy_inc * rat;
                        if (sy_m >= 1.0f) {
                            sy_m -= 1.0f;
                            sy_sl = sy_m * rat;              /* (the sync: the bright saw starts again with the low one) */
                        }
                        sy_sl -= (float)(int32_t)sy_sl;
                        o = eo_lookup(eo_wt_saw, sy_sl) + 0.5f * eo_lookup(eo_wt_sq, sy_m);
                        sy_lp += 0.45f * (o - sy_lp);
                        fkm += sy_lp * env * 0.07f;
                        sy_age += 1.0f / 44100.0f;
                    }
                    if (cr_seen2 != eo_rk_cr_trig) {      /* the crash: bright noise that washes out over about a second and a half */
                        cr_seen2 = eo_rk_cr_trig;
                        cr_age2 = 0.0f;
                        cr_v = eo_rk_crv;
                    }
                    if (cr_age2 < 1.6f) {
                        float nzc, u = 1.0f - cr_age2 * (1.0f / 1.6f);
                        rk_s ^= rk_s << 13;
                        rk_s ^= rk_s >> 17;
                        rk_s ^= rk_s << 5;
                        nzc = (float)(int32_t)(rk_s >> 8) / 8388608.0f - 1.0f;
                        cr_hp += 0.5f * (nzc - cr_hp);
                        fkm += (nzc - cr_hp) * u * u * (cr_age2 < 0.002f ? cr_age2 * 500.0f : 1.0f) * cr_v * 0.05f;
                        cr_age2 += 1.0f / 44100.0f;
                    }
                }
                if (rg) {                            /* reggae: its own voices (the skank, the organ, the horns, the tape echo, the spring) */
                    pp_voice_reggae(&fkm, pp_lp_b, bend);
                } else {
                    rg_ds = rg_rs = rg_thr = 0.0f;
                }
                if (eo_pplvl == 5u && !ad)       /* (dreamy: the last strike of each fill rings out in the reverb) */
                {                                /* (softened: only its lower, rounder part goes in) */
                    static PLAT_POOL float dr_sl;
                    dr_sl += 0.25f * (dr_brs_out * 1.75f - dr_sl);   /* (halfway between the bright first try and the darker second) */
                    rg_rs += dr_sl;
                }
                if (bn)
                    pp_voice_bossa(&fkm, &rg_rs, &rg_ds);
                if (bq)
                    pp_voice_baroque(&fkm, &rg_rs);
                if (gs)
                    pp_voice_gospel(&fkm, &rg_rs);
                if (vg)
                    pp_voice_vang(&fkm, &rg_rs);
                if (mb)
                    pp_voice_box(&fkm, &rg_rs);
                if (sw)
                    pp_voice_wave(&fkm, &rg_rs);
                if (thm)
                    pp_voice_theme(&th_st, &fkm, &rg_rs);
                if (ds)
                    pp_voice_disco(&fkm, &rg_rs, &rg_ds);
                if (st)
                    pp_voice_storm(&fkm, &rg_rs, &rg_ds);
                if (eo_pplvl == 5u && !ad)         /* dreamy's bridge: the Solina */
                    pp_voice_solina(&fkm, bend);
                if (pop) {                           /* the piano: the chord struck on each eighth (a hammer, a bright start that mellows as it rings), three notes of sines and their octave and twelfth */
                    uint8_t on = ctgt[0] > 0.01f;
                    uint32_t k;
                    if (on && !pn_was) {
                        pn_e = 1.0f;
                        pn_a = 0.0f;
                        for (k = 0; k < 3u; k++)
                            pn_inc[k] = cinc[k];
                    }
                    pn_was = on;
                    sa = 0.6f;
                    if (pn_e > 0.002f) {
                        float x = 0.0f, e2 = pn_e * pn_e;
                        pn_a += (1.0f - pn_a) * 0.03f;
                        pn_e *= 0.99992f;
                        for (k = 0; k < 3u; k++) {
                            float p = pn_ph[k] + pn_inc[k] * bend, q2, q3;
                            p -= (float)(int32_t)p;
                            pn_ph[k] = p;
                            q2 = p * 2.0f;
                            q2 -= (float)(int32_t)q2;
                            q3 = p * 3.0f;
                            q3 -= (float)(int32_t)q3;
                            x += eo_lookup(eo_wt_sn, p) + 0.6f * e2 * eo_lookup(eo_wt_sn, q2) + 0.35f * e2 * e2 * eo_lookup(eo_wt_sn, q3);
                        }
                        tb += x * pn_e * pn_a * 0.17f;
                    }
                    if (hp_seen != eo_harp_trig) {       /* a harp glissando: notes up the scale, one every few ms, the last one just before the downbeat */
                        hp_seen = eo_harp_trig;
                        hp_left = eo_harp_n;
                        hp_note = eo_harp_start;
                        hp_cnt = 0;
                    }
                    if (hp_left) {
                        if (hp_cnt == 0u) {
                            uint32_t h = hp_rr++ % 6u;
                            hp_inc[h] = eo_note_inc(hp_note);
                            hp_ph[h] = 0.0f;
                            hp_e[h] = eo_harp_vel;
                            hp_note = pp_scale_step(hp_note, 1);
                            hp_left--;
                            hp_cnt = eo_harp_gap;
                        } else {
                            hp_cnt--;
                        }
                    }
                    {
                        uint32_t h;
                        float hx = 0.0f;
                        for (h = 0; h < 6u; h++) {
                            if (hp_e[h] > 0.002f) {
                                float p = hp_ph[h] + hp_inc[h], q2;
                                p -= (float)(int32_t)p;
                                hp_ph[h] = p;
                                q2 = p * 2.0f;
                                q2 -= (float)(int32_t)q2;
                                hx += (eo_lookup(eo_wt_sn, p) + 0.35f * hp_e[h] * eo_lookup(eo_wt_sn, q2)) * hp_e[h];
                                hp_e[h] *= 0.99988f;
                            }
                        }
                        tb += hx * 0.11f;
                    }
                    if (ch_seen != eo_chant_trig) {      /* the chant: "take-a-chance, take-a-chance": two sixteenths and an eighth, twice, all on one note, like a crowd of backing voices */
                        ch_seen = eo_chant_trig;
                        ch_t = 0;
                        ch_i = 0;
                        ch_inc = eo_note_inc(eo_chant_note);
                        ch_inc2 = eo_note_inc(eo_chant_note2);
                        ch_inc3 = eo_chant_note3 >= 0 ? eo_note_inc(eo_chant_note3) : 0.0f;
                        ch_gate = 0;
                    }
                    if (ch_i < 3u * eo_chant_reps) {
                        static const uint8_t on3[3] = {0, 1, 2}, ln3[3] = {1, 1, 2};
                        if (ch_t == (4u * (ch_i / 3u) + on3[ch_i % 3u]) * eo_chant_s16) {
                            ch_gate = ln3[ch_i % 3u] * eo_chant_s16 * 38u / 100u;     /* (staccato: a quick clipped syllable, then silence) */
                            ch_env = 0.0f;
                            ch_nz = 1.0f;
                            ch_i++;
                        }
                        ch_t++;
                    } else if (ch_t) {
                        ch_t = 0;
                    }
                    if (ch_gate || ch_env > 0.002f) {
                        float cv;
                        ch_env += ((ch_gate ? 1.0f : 0.0f) - ch_env) * (ch_gate ? 0.06f : 0.035f);
                        if (ch_gate)
                            ch_gate--;
                        ch_ph += ch_inc;
                        ch_ph2 += ch_inc * 1.0045f;
                        ch_ph3 += ch_inc2;
                        ch_ph4 += ch_inc2 * 1.0045f;
                        ch_ph3 -= (float)(int32_t)ch_ph3;
                        ch_ph5 += ch_inc3;
                        ch_ph5 -= (float)(int32_t)ch_ph5;
                        ch_ph4 -= (float)(int32_t)ch_ph4;
                        ch_ph -= (float)(int32_t)ch_ph;
                        ch_ph2 -= (float)(int32_t)ch_ph2;
                        ch_nz *= 0.996f;
                        snr_s ^= snr_s << 13;
                        snr_s ^= snr_s >> 17;
                        snr_s ^= snr_s << 5;
                        ch_nlp += 0.5f * (((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f) - ch_nlp);
                        cv = 0.62f * (0.55f * eo_lookup(eo_wt_tri, ch_ph) + 0.45f * eo_lookup(eo_wt_tri, ch_ph2) + 0.25f * eo_lookup(eo_wt_sn, ch_ph) + 0.55f * eo_lookup(eo_wt_tri, ch_ph3) + 0.45f * eo_lookup(eo_wt_tri, ch_ph4) + 0.25f * eo_lookup(eo_wt_sn, ch_ph3) + (ch_inc3 > 0.0f ? 0.8f * eo_lookup(eo_wt_tri, ch_ph5) + 0.3f * eo_lookup(eo_wt_sn, ch_ph5) : 0.0f));
                        fkm += (cv * ch_env + 0.10f * ch_nz * (((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f) - ch_nlp)) * 0.08f * eo_chant_vol;   /* (dry: no reverb to blur the rhythm; low, a pulse in the background) */
                    }
                    fk_pvol += (eo_fk_pd_vol - fk_pvol) * 0.0002f;   /* the strings: detuned saws, a soft swell in, a glide between chords, and a vibrato of the filter */
                    if (fk_pvol > 0.0005f) {
                        float xs = 0.0f;
                        uint32_t k;
                        for (k = 0; k < 3u; k++) {
                            float tg = eo_fk_pd[k] >= 0 ? eo_note_inc(eo_fk_pd[k]) : fk_pinc[k];
                            fk_pinc[k] += (tg - fk_pinc[k]) * 0.0006f;
                            fk_pph[k] += fk_pinc[k];
                            fk_pph2[k] += fk_pinc[k] * 1.0065f;
                            if (fk_pph[k] >= 1.0f)
                                fk_pph[k] -= 1.0f;
                            if (fk_pph2[k] >= 1.0f)
                                fk_pph2[k] -= 1.0f;
                            xs += eo_lookup(eo_wt_saw, fk_pph[k]) + eo_lookup(eo_wt_saw, fk_pph2[k]);
                        }
                        pop_pl += 0.20f * (xs - pop_pl);
                        pop_ppl += 0.30f * (pop_pl - pop_ppl);
                        fkm += pop_ppl * fk_pvol * 0.012f;
                    }
                }
                pp_duck = step_age < 0.09f ? 1.0f - 0.28f * (1.0f - step_age * (1.0f / 0.09f)) : 1.0f;   /* the chords and the tune breathe out of the kick's way (a little pump) */
                if (eo_pplvl == 5u && !ad) {         /* Level 6 (dreamy): each chord swells in over about a second, and its low end is cut (below about 250 Hz) to leave room for your bass */
                    static PLAT_POOL float dr_sw, dr_hp;
                    if (pp_stenv > 0.999f)
                        dr_sw = 0.15f;
                    dr_sw += (1.0f - dr_sw) * 0.00005f;
                    dr_hp += 0.035f * (tb - dr_hp);
                    tb = (tb - dr_hp) * dr_sw * 1.5f;
                }
                pp_lp_a += sa * (tb - pp_lp_a);       /* each level filters its stabs and its melody its own way */
                pp_lp_b += pg->mel_lp * (tw - pp_lp_b);
                {                                    /* the medley's low-pass (open everywhere else) */
                    static float md_k = 1.0f;
                    static PLAT_POOL float md_lp;
                    md_k += (eo_md_k - md_k) * 0.0005f;
                    if (md_k < 0.995f) {
                        md_lp += md_k * (fkm - md_lp);
                        fkm = md_lp;
                    } else {
                        md_lp = fkm;
                    }
                }
                cs += (pp_clip(pp_lp_a, pg->st_drv ? 3.0f : 0.0f) * pg->st_g + pp_clip(pp_lp_b, pg->mel_drv ? 3.0f : 0.0f) * pg->mel_g + fkm) * pp_duck + lf_plp;
            } else if (!eo_ppmode) {
                pp_lp_a = pp_lp_b = 0.0f;
                lf_plp = 0.0f;
            }
            if ((part & 1u) && beep_age < 0.10f) {
                beep_ph += 1000.0f / 44100.0f;
                if (beep_ph >= 1.0f)
                    beep_ph -= 1.0f;
                bv = fm_sinf(6.2831853f * beep_ph) * (1.0f - beep_age * 10.0f) * BEEP_GAIN;
                beep_age += 1.0f / 44100.0f;
            }
            {   /* the voice (the ostinato's send only) through the reverb, then the chord and the beep, dry */
                if (part == 2u) {
                } else if (pg->lofi && eo_ppmode) {          /* Level 1: your held note breathes under the kick (a gentle sidechain: it dips about 22% and comes back over about 180 ms, never a pump) */
                    float la = part == 1u ? ms_age : step_age, tg = la < 0.1f ? 0.78f + 0.22f * la * 10.0f : 1.0f;
                    lf_scd += (tg - lf_scd) * (tg < lf_scd ? 0.01f : 0.000126f);
                    if (part == 1u && ms_age < 0.09f)
                        ms_age += 1.0f / 44100.0f;
                } else {
                    lf_scd = 1.0f;
                }
                float wn_o = 0.0f, wn_s = 0.0f;
                if ((part & 1u) && wns_on)       /* Wrong Note: the office beat and the melody */
                    wn_o = wns_next(&wn_s);
                float vo = v * voice_level * lf_scd * (eo_ppmode ? eo_ppbvol : 1.0f), rin = (eo_soft_env ? vo : 0.0f) + ((eo_jam_fx && vc == V_EPIANO) ? vo * 0.4f : 0.0f) + fb_prev * eo_fb_send + wn_s * (VOICE_GAIN * 2.0f) * eo_voice_trim + (smp_run ? th_send : 0.0f) + rd_prev * eo_radio_wash * 4.0f + rd_mel * rd_lev * 0.073f * 1.2f + (eo_ppmode && part == 3u ? pp_lp_b * pg->mel_snd + pp_lp_a * pg->st_snd + lf_plp * 0.6f + rg_rs : 0.0f), wet = 0.0f;   /* (the waltz's top line is sent into the reverb too) */
                for (j = 0; (part & 1u) && j < 3u; j++) {
                    float y = eo_rv[j][eo_rv_i[j]];
                    eo_rv_lp[j] += 0.45f * (y - eo_rv_lp[j]);        /* each pass is a little darker */
                    eo_rv[j][eo_rv_i[j]] = rin + eo_rv_lp[j] * (eo_jam_fx ? 0.86f : 0.83f + 0.08f * fk_soup);
                    if (++eo_rv_i[j] >= eo_rv_len[j])
                        eo_rv_i[j] = 0;
                    wet += y;
                }
                float wb = 0.0f;
                if (part == 2u) {                /* the band's reverb send, through its own combs */
                    float rb2 = pp_lp_b * pg->mel_snd + pp_lp_a * pg->st_snd + lf_plp * 0.6f + rg_rs;
                    for (j = 0; j < 3u; j++) {
                        float y = eo_rv2[j][eo_rv2_i[j]];
                        eo_rv2_lp[j] += 0.45f * (y - eo_rv2_lp[j]);
                        eo_rv2[j][eo_rv2_i[j]] = rb2 + eo_rv2_lp[j] * (0.83f + 0.08f * fk_soup);
                        if (++eo_rv2_i[j] >= eo_rv_len[j])
                            eo_rv2_i[j] = 0;
                        wb += y;
                    }
                }
                float ey = 0.0f;
                if (part & 2u) {
                uint8_t dlw = (uint8_t)(eo_jam_fx || (eo_ppmode && (pg->mel_dly > 0.0f || rg)));
                if (dlw != dl_on) {        /* the echo line starts empty */
                    uint32_t q;
                    dl_on = dlw;
                    for (q = 0; q < 3859u; q++)
                        dl_buf[q] = 0.0f;
                    dl_acc = 0.0f;
                    dl_ph = 0;
                }
                if (dl_on) {                     /* the echo on your notes: an eighth at the bed's tempo, a little (the way it fades is darker each time round) */
                    uint32_t nx = dl_wp + 1u >= 3859u ? 0u : dl_wp + 1u;
                    ey = dl_buf[dl_wp] + (dl_buf[nx] - dl_buf[dl_wp]) * ((float)dl_ph * 0.25f);
                    dl_acc += (eo_jam_fx && vc == V_WARM ? vo : 0.0f) + (eo_ppmode ? pp_lp_b * pg->mel_dly + rg_ds : 0.0f);
                    if (++dl_ph >= 4u) {
                        dl_buf[dl_wp] = dl_acc * 0.25f + dl_buf[dl_wp] * (0.35f + 0.22f * fk_soup + 0.33f * rg_thr);
                        dl_acc = 0.0f;
                        dl_ph = 0;
                        dl_wp = nx;
                    }
                }
                }
                float bl = 0.0f, bs = 0.0f, nz = 0.0f, rd = 0.0f, cr = 0.0f, dr = 0.0f, sv = 0.0f;
                if ((part & 2u) && bass_age < bass_len) {      /* a plucked bass: a saw whose brightness closes as it decays, over a sub sine; 4 ms in, then a fall (Pitch Please: each level's own) */
                    float fr = 1.0f - bass_age / bass_len;
                    float env = (bass_age < 0.004f ? bass_age * 250.0f : 1.0f) * fr * fr;
                    if (fk) {                        /* Level 3: the P-Funk bass: a saw over a square an octave down through a resonant filter that snaps shut on every note (the squelch), a sweep from the song, and a slide into the note */
                        float fc, f, hi, sw;
                        env = (bass_age < 0.003f ? bass_age * 333.0f : 1.0f) * (fr < 0.0f ? 0.0f : fr);
                        bass_inc += (bass_tinc - bass_inc) * 0.0006f;
                        bass_ph += bass_inc;
                        if (bass_ph >= 1.0f)
                            bass_ph -= 1.0f;
                        fk_bph2 += bass_inc * 0.5f;
                        if (fk_bph2 >= 1.0f)
                            fk_bph2 -= 1.0f;
                        sw = eo_lookup(eo_wt_saw, bass_ph) * 0.7f + eo_lookup(eo_wt_sq, fk_bph2) * 0.5f;
                        fk_benv *= 0.99975f;
                        fc = 100.0f + (1500.0f * (0.5f + 0.5f * bass_v)) * fk_benv + 1100.0f * fk_swv;
                        f = fc * 1.4247e-4f;
                        fk_bl += f * fk_bb;
                        hi = sw - fk_bl - 0.20f * fk_bb;
                        fk_bb += f * hi;
                        bs = pp_clip((fk_bl * 0.9f + eo_lookup(eo_wt_sn, bass_ph) * 0.4f), 1.6f) * env * bass_v * BASS_GAIN * 1.2f;
                        bass_age += 1.0f / 44100.0f;
                    } else {
                    float sw = eo_lookup(eo_wt_saw, bass_ph) * pg->b_saw + (pg->b_sq > 0.0f ? eo_lookup(eo_wt_sq, bass_ph) * pg->b_sq : 0.0f);
                    bass_ph += bass_inc;
                    if (bass_ph >= 1.0f)
                        bass_ph -= 1.0f;
                    {
                        float k = pg->b_k0 - pg->b_ks * bass_age;                  /* the filter closes as the note decays */
                        bass_lp += (k < 0.03f ? 0.03f : k) * (sw - bass_lp);
                    }
                    bs = pp_clip(bass_lp * pg->b_mg + fm_sinf(6.2831853f * bass_ph) * pg->b_sin, pg->b_drv) * env * bass_v * BASS_GAIN;
                    bass_age += 1.0f / 44100.0f;
                    }
                }
                if ((part & 2u) && step_age < (pg->lofi ? 0.09f : fk ? 0.28f : ds ? 0.32f : st ? 0.18f : 0.16f)) {          /* a footstep's midrange layer: a dull thump, like the low one an octave and more up (a kick falling from 170 to 85 Hz), with its 2nd and 3rd harmonics, no noise and nothing bright */
                    float u = step_age * (pg->lofi ? 1.0f / 0.09f : fk ? 1.0f / 0.28f : ds ? 1.0f / 0.32f : st ? 1.0f / 0.18f : 1.0f / 0.16f), e = (1.0f - u) * (1.0f - u);
                    step_ph += (pg->lofi ? (108.0f - 50.0f * (u > 0.3f ? 1.0f : u * 3.333f)) / 44100.0f : (170.0f - 85.0f * (u > 0.5f ? 1.0f : u * 2.0f)) / 44100.0f) * eo_keymul;   /* (in the song's key: a kick is tuned to it) */   /* (Level 1's kick: a pillow in the drum, 108 down to 58 Hz) */
                    if (step_ph >= 1.0f)
                        step_ph -= 1.0f;
                    {
                        float kb = (fm_sinf(6.2831853f * step_ph) + (pg->lofi ? 0.34f : 0.55f) * fm_sinf(6.2831853f * (step_ph * 2.0f - (step_ph >= 0.5f ? 1.0f : 0.0f))) + (pg->lofi ? 0.06f : 0.22f) * fm_sinf(6.2831853f * (step_ph * 3.0f - (step_ph >= 0.6667f ? 2.0f : step_ph >= 0.3333f ? 1.0f : 0.0f)))) * e * (step_age < 0.004f ? step_age * 250.0f : 1.0f);
                        if (eo_ppmode) {         /* Pitch Please's kick: the same thump pushed into a soft clip (more weight a small speaker can hear, the harmonics carry the low end) and a beater click on the front (3 ms of bright noise) */
                            snr_s ^= snr_s << 13;
                            snr_s ^= snr_s >> 17;
                            snr_s ^= snr_s << 5;
                            kck_lp += 0.5f * ((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f - kck_lp);
                            kb = pg->lofi ? pp_clip(kb * 1.3f, 0.7f) * 0.85f + (step_age < 0.002f ? ((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f - kck_lp) * 0.10f : 0.0f) : pp_clip(kb * 1.6f, 1.2f) * 0.8f + (step_age < 0.003f ? ((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f - kck_lp) * 0.55f * (1.0f - step_age * 333.0f) : 0.0f);
                        }
                        if (ds) {                /* Level 8's kick: a 909-style dance kick: a hard click and a tick of noise, a sine that drops from about 230 Hz into a booming 48 Hz and holds, pushed hard */
                            float ae, cl;
                            fk_kf *= 0.9962f;
                            fk_kph += (48.0f + 185.0f * fk_kf * fk_kf) * eo_keymul / 44100.0f;
                            fk_kph -= (float)(int32_t)fk_kph;
                            fk_kae *= 0.99990f;
                            ae = step_age < 0.0005f ? step_age * 2000.0f : 1.0f;
                            cl = step_age < 0.0035f ? (1.0f - step_age * 285.0f) * (fm_sinf(6.2831853f * step_age * 3500.0f) * 0.8f + ((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f) * 0.5f) : 0.0f;
                            kb = pp_clip(fm_sinf(6.2831853f * fk_kph) * fk_kae * ae * 2.6f + cl, 1.8f) * (step_age > 0.28f ? (0.32f - step_age) * 25.0f : 1.0f) * 1.15f;
                        } else if (st) {          /* Level 7's kick: a drum machine's, tight and punchy: a sine that snaps from about 190 Hz to 52 Hz in a few ms, a short sharp click, a little drive */
                            float ae, cl;
                            fk_kf *= 0.9930f;         /* (even punchier: it starts higher and snaps down faster, a harder click with a tick of noise, shorter, pushed harder) */
                            fk_kph += (56.0f + 200.0f * fk_kf * fk_kf) * eo_keymul / 44100.0f;
                            fk_kph -= (float)(int32_t)fk_kph;
                            fk_kae *= 0.99965f;
                            ae = step_age < 0.0008f ? step_age * 1250.0f : 1.0f;
                            cl = step_age < 0.003f ? (1.0f - step_age * 333.0f) * (fm_sinf(6.2831853f * step_age * 3200.0f) * 0.7f + ((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f) * 0.35f) : 0.0f;
                            kb = pp_clip(fm_sinf(6.2831853f * fk_kph) * fk_kae * ae * 2.2f + cl, 1.3f) * (step_age > 0.15f ? (0.18f - step_age) * 33.0f : 1.0f);
                        } else if (fk) {                /* Level 3's kick: an 808, a sine that drops from a punch to a deep sub and rings, a snap of click on the front, pushed into a soft clip */
                            float ae, sn;
                            fk_kf *= 0.9984f;
                            fk_kph += (46.0f + 150.0f * fk_kf * fk_kf) * eo_keymul / 44100.0f;
                            fk_kph -= (float)(int32_t)fk_kph;
                            fk_kae *= 0.99986f;
                            ae = step_age < 0.002f ? step_age * 500.0f : 1.0f;
                            sn = step_age < 0.006f ? (1.0f - step_age * 166.0f) * ((float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f) * 0.45f + fm_sinf(6.2831853f * step_age * 1100.0f) * (1.0f - step_age * 166.0f) * 0.5f : 0.0f;
                            kb = pp_clip(fm_sinf(6.2831853f * fk_kph) * fk_kae * ae * 1.5f + sn, 0.9f) * (step_age > 0.24f ? (0.28f - step_age) * 25.0f : 1.0f);
                        }
                        if (pg->lofi) {          /* Level 1's kick: dampened and thuddy, a short round sine with almost no overtone, a soft start, a quick death (no ring), and a dull puff of low noise for the body a small speaker can hear */
                            float th = (1.0f - u) * (1.0f - u) * (1.0f - u), nk = (float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f;
                            lf_kn += 0.10f * (nk - lf_kn);
                            kb = (fm_sinf(6.2831853f * step_ph) + 0.22f * fm_sinf(12.5663706f * step_ph)) * th * (step_age < 0.004f ? step_age * 250.0f : 1.0f) * 0.9f + (step_age < 0.03f ? lf_kn * 2.2f * (1.0f - step_age * 33.3f) * (step_age < 0.002f ? step_age * 500.0f : 1.0f) : 0.0f);
                        }
                        bl += kb * BLUB_GAIN * 1.1f;
                    }
                    step_age += 1.0f / 44100.0f;
                }
                if ((part & 2u) && brs_age < brs_len) {     /* the jam's brush: noise through a band of about 2 to 6 kHz, a soft swish that dies away fast (Pitch Please: a tight hat or an open one) */
                    float u = brs_age / brs_len, e = (1.0f - u) * (1.0f - u) * (1.0f - u), nz2;
                    brs_s ^= brs_s << 13;
                    brs_s ^= brs_s >> 17;
                    brs_s ^= brs_s << 5;
                    nz2 = (float)(int32_t)(brs_s >> 8) / 8388608.0f - 1.0f;
                    brs_lp += (pg->lofi ? 0.20f : eo_pplvl == 5u && eo_ppmode ? 0.16f : 0.55f) * (nz2 - brs_lp);   /* (dreamy's swish is darker too: its highs shaved) */
                    brs_lp2 += (pg->lofi ? 0.06f : 0.12f) * (brs_lp - brs_lp2);
                    bl += (brs_lp - brs_lp2) * e * (brs_age < (pg->lofi ? 0.010f : 0.004f) ? brs_age * (pg->lofi ? 100.0f : 250.0f) : 1.0f) * BLUB_GAIN * 1.6f * brs_v * pg->brs_g * (pg->lofi ? 0.62f : 1.0f);   /* (Level 1's hat: darker and dustier, a softer start) */
                    brs_age += 1.0f / 44100.0f;
                    dr_brs_out = brs_v > 0.95f ? (brs_lp - brs_lp2) * e * BLUB_GAIN * brs_v : 0.0f;   /* (only the last, loudest strike of a fill is sent: see dreamy) */
                } else if (part & 2u) {
                    dr_brs_out = 0.0f;
                }
                if (part & 2u)
                    rg_rim = 0.0f;
                if ((part & 2u) && st && snr_age < 0.32f) {   /* Level 7's snare: a brush, a soft swish of mid-range noise that rises in a few ms and breathes out */
                    float t = snr_age, e = t < 0.008f ? t * 125.0f : (1.0f - (t - 0.008f) * (1.0f / 0.312f)), nzb;
                    snr_s ^= snr_s << 13;
                    snr_s ^= snr_s >> 17;
                    snr_s ^= snr_s << 5;
                    nzb = (float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f;
                    snr_lp += 0.30f * (nzb - snr_lp);
                    snr_lp2 += 0.05f * (snr_lp - snr_lp2);
                    bl += (snr_lp - snr_lp2) * e * e * BLUB_GAIN * 2.8f * snr_v;
                    snr_age += 1.0f / 44100.0f;
                } else if ((part & 2u) && rk && snr_age < 0.30f) {   /* rock's snare: a big crack, then a gated reverb (a wash of noise that holds and is cut off at 280 ms) */
                    float t = snr_age, eb = t < 0.12f ? (1.0f - t * 8.3f) : 0.0f, gt = t < 0.27f ? 0.55f - 0.6f * t : (0.30f - t) * 12.0f, nz4;
                    snr_s ^= snr_s << 13;
                    snr_s ^= snr_s >> 17;
                    snr_s ^= snr_s << 5;
                    nz4 = (float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f;
                    snr_lp += 0.35f * (nz4 - snr_lp);
                    snr_lp2 += 0.05f * (snr_lp - snr_lp2);
                    snr_ph += (190.0f - 30.0f * (t > 0.03f ? 1.0f : t * 33.0f)) / 44100.0f;
                    snr_ph -= (float)(int32_t)snr_ph;
                    bl += (((snr_lp - snr_lp2) * 1.4f + (nz4 - snr_lp) * 0.4f) * (eb * eb * eb + (gt > 0.0f ? gt : 0.0f) * 0.45f) + fm_sinf(6.2831853f * snr_ph) * eb * eb * 1.0f) * BLUB_GAIN * 1.35f * snr_v * (t < 0.002f ? t * 500.0f : 1.0f);
                    snr_age += 1.0f / 44100.0f;
                } else if ((part & 2u) && rg && snr_age < 0.06f) {   /* reggae's cross-stick: a woody click, the stick laid across the rim (two quick tones and a hair of noise) */
                    float t = snr_age, e = (1.0f - t * (1.0f / 0.06f)), nzr;
                    e = e * e * e;
                    snr_s ^= snr_s << 13;
                    snr_s ^= snr_s >> 17;
                    snr_s ^= snr_s << 5;
                    nzr = (float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f;
                    snr_ph += 520.0f / 44100.0f;
                    rm_ph2 += 1650.0f / 44100.0f;
                    snr_ph -= (float)(int32_t)snr_ph;
                    rm_ph2 -= (float)(int32_t)rm_ph2;
                    rg_rim = ((fm_sinf(6.2831853f * snr_ph) * 0.8f + fm_sinf(6.2831853f * rm_ph2) * 0.5f * e) * e + (t < 0.0015f ? nzr * 0.8f : 0.0f)) * BLUB_GAIN * 1.2f * snr_v;
                    bl += rg_rim;
                    snr_age += 1.0f / 44100.0f;
                } else if ((part & 2u) && eo_ppmode && !rg && !rk && !st && snr_age < (fk ? 0.10f : 0.14f)) {  /* Pitch Please's snare: a noise burst (mid band with some air on top) over a short tone that falls from 200 to 160 Hz, so the backbeat has a body and not only a hiss */
                    float u = snr_age * (fk ? 1.0f / 0.10f : 1.0f / 0.14f), en = (1.0f - u) * (1.0f - u) * (1.0f - u), eb = (1.0f - u) * (1.0f - u) * (1.0f - u) * (1.0f - u), nz3;
                    snr_s ^= snr_s << 13;
                    snr_s ^= snr_s >> 17;
                    snr_s ^= snr_s << 5;
                    nz3 = (float)(int32_t)(snr_s >> 8) / 8388608.0f - 1.0f;
                    snr_lp += (pg->lofi ? 0.18f : 0.35f) * (nz3 - snr_lp);
                    snr_lp2 += (pg->lofi ? 0.04f : 0.07f) * (snr_lp - snr_lp2);
                    snr_ph += (200.0f - 40.0f * (u > 0.25f ? 1.0f : u * 4.0f)) / 44100.0f;
                    if (snr_ph >= 1.0f)
                        snr_ph -= 1.0f;
                    bl += (((snr_lp - snr_lp2) * 1.3f + (nz3 - snr_lp) * (pg->lofi ? 0.12f : 0.5f)) * en + fm_sinf(6.2831853f * snr_ph) * eb * 0.9f) * BLUB_GAIN * 1.3f * snr_v * (pg->lofi ? 0.68f : 1.0f) * (snr_age < (pg->lofi ? 0.008f : 0.002f) ? snr_age * (pg->lofi ? 125.0f : 500.0f) : 1.0f);   /* (Level 1's snare: duller and dustier, a softer crack) */
                    snr_age += 1.0f / 44100.0f;
                }
                if (part & 2u) {                 /* the floor above: each step rings three soft low tones (a floor's body, 80 to 200 Hz) that fade over about a third of a second. The envelope only ever glides (a new step lifts its target, nothing is cut), so there are no clicks */
                    rv_env += (rv_tgt - rv_env) * 0.0012f;
                    rv_tgt *= 0.999925f;
                    if (rv_env > 0.0004f) {
                        uint32_t q;
                        float fs = 0.0f;
                        for (q = 0; q < 3u; q++) {
                            rv_p[q] += RV_F[q] * (rv_par ? 1.07f : 1.0f) / 44100.0f;
                            if (rv_p[q] >= 1.0f)
                                rv_p[q] -= 1.0f;
                            fs += RV_A[q] * fm_sinf(6.2831853f * rv_p[q]);
                        }
                        bl += fs * rv_env * BLUB_GAIN * 0.8f;
                    }
                }
                if (part & 1u) {
                if (eo_pad_vol > 0.0005f || pad_lev > 0.0005f) {   /* the select's pad: a string-machine pad, pulse waves with slowly moving width, two detuned per note, a major triad that glides to the next chord; its level arcs up and down */
                    uint32_t q;
                    float pv = 0.0f;
                    pad_lev += (eo_pad_vol - pad_lev) * 0.0004f;
                    if ((pad_cnt++ & 15u) == 0u) {         /* the pulse widths drift (a slow, different LFO for each note), every 16 samples */
                        pad_lfo += 16.0f * 0.35f / 44100.0f;
                        if (pad_lfo >= 1.0f)
                            pad_lfo -= 1.0f;
                        for (q = 0; q < 3u; q++)
                            pad_w[q] = 0.5f + 0.32f * fm_sinf(6.2831853f * (pad_lfo + 0.33f * (float)q));
                    }
                    for (q = 0; q < 3u; q++) {
                        int32_t pn = eo_pad_n[q];
                        float a, b2;
                        if (pn >= 0)
                            pad_inc[q] = eo_note_inc(pn);               /* the chord steps (no slide: a slide is out of tune against the bass), the phase carries on */
                        pad_ph[q] += pad_inc[q] * 0.9992f;           /* two oscillators a cent or two apart: the ensemble, with no wide beating */
                        pad_ph2[q] += pad_inc[q] * 1.0008f;
                        if (pad_ph[q] >= 1.0f)
                            pad_ph[q] -= 1.0f;
                        if (pad_ph2[q] >= 1.0f)
                            pad_ph2[q] -= 1.0f;
                        a = pad_ph[q] < pad_w[q] ? 1.0f : -1.0f;
                        b2 = pad_ph2[q] < 1.0f - pad_w[q] ? 1.0f : -1.0f;
                        pv += a + b2;
                    }
                    pad_lp += 0.11f * (pv - pad_lp);                 /* the filter takes the buzz off */
                    pad_lp2 += 0.11f * (pad_lp - pad_lp2);
                    bs += pad_lp2 * pad_lev * PAD_GAIN;
                }
                if (gong_age < 2.6f) {           /* a low gong: inharmonic partials, each dying at its own rate (the high ones first), a soft strike */
                    /* harmonic, so it sounds pleasant: a C major chord struck softly, low C with its G, the octave, the E above it, and a bright C on top that fades first */
                    static const float ratio[5] = {1.0f, 1.5f, 2.0f, 2.5f, 4.0f}, dec[5] = {0.999975f, 0.999965f, 0.999950f, 0.999930f, 0.999850f}, amp[5] = {1.0f, 0.5f, 0.55f, 0.3f, 0.22f};   /* (decay per sample: about 0.9, 0.65, 0.45, 0.32 and 0.15 s) */
                    float g = 0.0f, up = gong_age < 0.02f ? gong_age * 50.0f : 1.0f;     /* (a soft 20 ms swell in, not a hard strike) */
                    uint32_t q;
                    for (q = 0; q < 5u; q++) {
                        gong_ph[q] += gong_inc * ratio[q];
                        if (gong_ph[q] >= 1.0f)
                            gong_ph[q] -= 1.0f;
                        gong_e[q] *= dec[q];
                        g += amp[q] * fm_sinf(6.2831853f * gong_ph[q]) * gong_e[q];
                    }
                    bs += g * up * GONG_GAIN * 0.8f;
                    gong_age += 1.0f / 44100.0f;
                }
                if (blub_age < blub_dur) {       /* a bubble: a quick sine chirping up */
                    float u = blub_age * (1.0f / blub_dur), e = fm_sinf(3.1415927f * u);
                    blub_ph += blub_inc * (1.0f + blub_up * u);
                    if (blub_ph >= 1.0f)
                        blub_ph -= 1.0f;
                    if (blub_mode == 1.0f) {     /* Van's alien chirp: two-operator FM with a wobble, a Hann envelope (no corner, no click) */
                        float wob = fm_sinf(6.2831853f * 21.0f * blub_age);
                        blub_pm += blub_inc * (1.0f + blub_up * u) * 2.41f * (1.0f + 0.04f * wob);
                        if (blub_pm >= 1.0f)
                            blub_pm -= 1.0f;
                        e *= e;
                        bl += fm_sinf(6.2831853f * blub_ph + (1.3f + 1.2f * u) * fm_sinf(6.2831853f * blub_pm)) * e * BLUB_GAIN * 1.25f;
                    } else {
                        bl += fm_sinf(6.2831853f * blub_ph) * e * BLUB_GAIN;
                    }
                    blub_age += 1.0f / 44100.0f;
                }
                if (wsh_age < 1.7f) {            /* the opening's whoosh as we lean into the screen: white noise through a resonant band filter that sweeps from 250 Hz up to about 3 kHz over 1.7 s, swelling and fading (a soft rush, not a hiss) */
                    float u = wsh_age * (1.0f / 1.7f), fc = 250.0f + 2750.0f * u * u, f = 6.2831853f * fc / 44100.0f, nzw, hi, env;
                    wsh_s ^= wsh_s << 13;
                    wsh_s ^= wsh_s >> 17;
                    wsh_s ^= wsh_s << 5;
                    nzw = (float)(int32_t)(wsh_s >> 8) / 8388608.0f - 1.0f;
                    wsh_lo += f * wsh_bd;
                    hi = nzw - wsh_lo - 0.25f * wsh_bd;     /* (a damping of 0.25: a peak you can hear moving) */
                    wsh_bd += f * hi;
                    env = u < 0.7f ? (u / 0.7f) * (u / 0.7f) : (1.0f - u) * (1.0f / 0.3f);
                    bl += wsh_bd * env * BLUB_GAIN * 1.8f;
                    wsh_age += 1.0f / 44100.0f;
                }
                if (clk_age < 0.06f) {           /* the wall clock's tick: a hair of high-passed noise for the click, and a short woody tone on top (a little higher on the tick than on the tock), all between 800 Hz and 5 kHz, where a small speaker can play */
                    float u = clk_age * (1.0f / 0.06f), e = (1.0f - u) * (1.0f - u) * (1.0f - u) * (1.0f - u), nz, hp;
                    clk_s ^= clk_s << 13;
                    clk_s ^= clk_s >> 17;
                    clk_s ^= clk_s << 5;
                    nz = (float)(int32_t)(clk_s >> 8) / 8388608.0f - 1.0f;
                    clk_lp += 0.45f * (nz - clk_lp);
                    hp = nz - clk_lp;
                    clk_ph += ((eo_clock_trig & 1u) ? 1250.0f : 940.0f) / 44100.0f;
                    if (clk_ph >= 1.0f)
                        clk_ph -= 1.0f;
                    bl += (1.5f * hp * (clk_age < 0.005f ? 1.0f : 0.0f) + fm_sinf(6.2831853f * clk_ph) * e) * BLUB_GAIN * 2.5f * (clk_age < 0.0006f ? clk_age * 1666.0f : 1.0f);
                    clk_age += 1.0f / 44100.0f;
                }
                if (knock_age < 0.11f) {         /* a knock's midrange layer: a dry wooden rap, a hollow tone that drops from 420 to 260 Hz with a 2nd and 3rd harmonic, and a tiny click of band-limited noise right at the start. It is all between 250 Hz and 2 kHz, where a small speaker can play. */
                    float u = knock_age * (1.0f / 0.11f), e = (1.0f - u) * (1.0f - u) * (1.0f - u), nz, fr;
                    knock_s ^= knock_s << 13;
                    knock_s ^= knock_s >> 17;
                    knock_s ^= knock_s << 5;
                    nz = (float)(int32_t)(knock_s >> 8) / 8388608.0f - 1.0f;
                    knock_lp += 0.30f * (nz - knock_lp);
                    fr = 260.0f + 160.0f * (1.0f - (u > 0.3f ? 1.0f : u * 3.3333f));
                    knock_ph += fr / 44100.0f;
                    if (knock_ph >= 1.0f)
                        knock_ph -= 1.0f;
                    bl += (fm_sinf(6.2831853f * knock_ph) + 0.6f * fm_sinf(6.2831853f * (knock_ph * 2.0f - (knock_ph >= 0.5f ? 1.0f : 0.0f))) + 0.3f * fm_sinf(6.2831853f * (knock_ph * 3.0f - (knock_ph >= 0.6667f ? 2.0f : knock_ph >= 0.3333f ? 1.0f : 0.0f))) + 1.2f * knock_lp * (knock_age < 0.012f ? 1.0f : 0.0f)) * e * BLUB_GAIN * 1.0f * (knock_age < 0.002f ? knock_age * 500.0f : 1.0f);
                    knock_age += 1.0f / 44100.0f;
                }
                if (sg_age < sg_dur) {          /* the singing voice: a kazoo-ish reed (a square, a sine and its octave) with a small vibrato; the long last note wobbles like a bad singer */
                    float u = sg_age / sg_dur, env = sg_age < 0.01f ? sg_age * 100.0f : 1.0f, rel = (sg_dur - sg_age) * 16.0f, x, ratio, vib, ph;
                    if (rel < 1.0f)
                        env *= rel;
                    if (sg_long) {               /* a bad singer, not a synth: a modest, slightly uneven wobble and a little sag */
                        vib = (0.16f + 0.18f * u) * fm_sinf(6.2831853f * (4.6f + 0.4f * fm_sinf(6.2831853f * 0.5f * sg_age)) * sg_age + 0.5f * fm_sinf(6.2831853f * 0.9f * sg_age));
                        x = vib - 0.35f * u;
                    } else {
                        x = 0.2f * fm_sinf(6.2831853f * 5.0f * sg_age) + sg_det * 0.35f;
                    }
                    ratio = 1.0f + 0.057762f * x + 0.001668f * x * x;
                    sg_ph += eo_note_inc((int32_t)sg_note) * ratio;
                    if (sg_ph >= 1.0f)
                        sg_ph -= 1.0f;
                    ph = 6.2831853f * sg_ph;
                    sv += (0.3f * (fm_sinf(ph) > 0.0f ? 1.0f : -1.0f) + 0.5f * fm_sinf(ph) + 0.25f * fm_sinf(2.0f * ph)) * env * BLUB_GAIN * 1.7f;
                    sg_age += 1.0f / 44100.0f;
                }
                if (sb_age < 0.3f) {            /* the oompah bass under the song: a plucked low note */
                    float e2 = 1.0f - sb_age * 3.3333f;
                    sb_ph += sb_inc;
                    if (sb_ph >= 1.0f)
                        sb_ph -= 1.0f;
                    sb_lp += ((fm_sinf(6.2831853f * sb_ph) + 0.5f * fm_sinf(12.566371f * sb_ph) + 0.2f * fm_sinf(18.849556f * sb_ph)) - sb_lp) * 0.14f;   /* a soft pluck: a little second and third harmonic so a small speaker still carries it, then a low-pass to keep it round, not buzzy */
                    sv += sb_lp * e2 * e2 * (sb_age < 0.005f ? sb_age * 200.0f : 1.0f) * BLUB_GAIN * 1.7f;
                    sb_age += 1.0f / 44100.0f;
                }
                {                                  /* the song, dry; or, in Meow's cutaway, heard from across the room: dulled, quieter, with a short echo tail */
                    float wet, tgt = eo_sing_muffle ? 1.0f : 0.0f, e1, e2;
                    mf_lev += (tgt - mf_lev) * 0.0004f;
                    mf_lp += (sv - mf_lp) * 0.1f;
                    e1 = (float)mf_buf[(mf_i - 1499u) & 2047u] * (1.0f / 16384.0f);
                    e2 = (float)mf_buf[(mf_i - 947u) & 2047u] * (1.0f / 16384.0f);
                    wet = mf_lp * 0.7f + 0.5f * e1 + 0.35f * e2;
                    {
                        float w = mf_lp + 0.5f * e1;
                        w = w > 1.9f ? 1.9f : w < -1.9f ? -1.9f : w;
                        mf_buf[mf_i & 2047u] = (int16_t)(w * 16384.0f);
                    }
                    mf_i++;
                    bl += sv * (1.0f - mf_lev) + wet * mf_lev;
                }
                if (fb_age < fb_dur) {            /* a fish bubble: a quick sine chirping up, on its own voice */
                    float u = fb_age * (1.0f / fb_dur), e = fm_sinf(3.1415927f * u);
                    fb_ph += fb_inc * (1.0f + fb_up * u);
                    if (fb_ph >= 1.0f)
                        fb_ph -= 1.0f;
                    fb_prev = fm_sinf(6.2831853f * fb_ph) * e * BLUB_GAIN * fb_gain;
                    bl += fb_prev;
                    fb_age += 1.0f / 44100.0f;
                } else {
                    fb_prev = 0.0f;
                }
                if (eo_noise_on || nz_lev > 0.0001f) {   /* the TV: noise, a little pinked, ramped so it never clicks */
                    float w;
                    nz_s ^= nz_s << 13;
                    nz_s ^= nz_s >> 17;
                    nz_s ^= nz_s << 5;
                    w = (float)(nz_s >> 8) * (1.0f / 8388608.0f) - 1.0f;
                    nz_lp += 0.3f * (w - nz_lp);
                    nz_lev += ((eo_noise_on ? eo_noise_vol : 0.0f) - nz_lev) * 0.0004f;
                    nz_lp2 += 0.03f * (nz_lp - nz_lp2);
                    nz_lp3 += 0.03f * (nz_lp2 - nz_lp3);
                    nz = eo_noise_dark == 2 ? (1.1f * nz_lp + 2.2f * nz_lp2) * nz_lev : eo_noise_dark ? (16.0f * nz_lp3 + 0.18f * (0.8f * w + 0.6f * nz_lp)) * nz_lev : (0.8f * w + 0.6f * nz_lp) * nz_lev;
                }
                if (eo_tv_hum || hm_lev > 0.0001f) {   /* a tube TV: mains hum and its second harmonic, and the thin line whine, faded so nothing clicks */
                    hm_lev += ((eo_tv_hum ? 1.0f : 0.0f) - hm_lev) * 0.0003f;
                    hm_p1 += 60.0f / 44100.0f;
                    hm_p2 += 120.0f / 44100.0f;
                    hm_p3 += 15734.0f / 44100.0f;
                    if (hm_p1 >= 1.0f) hm_p1 -= 1.0f;
                    if (hm_p2 >= 1.0f) hm_p2 -= 1.0f;
                    if (hm_p3 >= 1.0f) hm_p3 -= 1.0f;
                    nz += hm_lev * (0.030f * fm_sinf(6.2831853f * hm_p1) + 0.022f * fm_sinf(6.2831853f * hm_p2) + 0.004f * fm_sinf(6.2831853f * hm_p3));
                }
                if (eo_tin_vol > 0.0f || tn_lev > 0.0001f) {   /* tinnitus: two near pitches that beat slowly, high and thin, riding the level it is given */
                    tn_lev += (eo_tin_vol - tn_lev) * 0.0006f;
                    tn_p1 += 5900.0f / 44100.0f;
                    tn_p2 += 6020.0f / 44100.0f;
                    if (tn_p1 >= 1.0f) tn_p1 -= 1.0f;
                    if (tn_p2 >= 1.0f) tn_p2 -= 1.0f;
                    nz += tn_lev * 0.30f * (fm_sinf(6.2831853f * tn_p1) + 0.7f * fm_sinf(6.2831853f * tn_p2));
                }
                if (eo_fridge_hum || fr_lev > 0.0001f) {   /* the fridge: a real mains hum, 60 Hz and its harmonics, faded in and out so nothing clicks */
                    /* 60 Hz and its low harmonics (the hum, for headphones), and up to the 16th (960 Hz): the compressor's buzz, which a small speaker can play */
                    static const float FA[16] = {1.0f, 0.35f, 0.18f, 0.12f, 0.07f, 0.10f, 0.14f, 0.14f, 0.12f, 0.10f, 0.08f, 0.07f, 0.06f, 0.05f, 0.04f, 0.03f};
                    uint32_t q;
                    float fs = 0.0f;
                    fr_lev += ((eo_fridge_hum ? 1.0f : 0.0f) - fr_lev) * 0.0003f;
                    for (q = 0; q < 16u; q++) {
                        fr_p[q] += 60.0f * (float)(q + 1u) / 44100.0f;
                        if (fr_p[q] >= 1.0f)
                            fr_p[q] -= 1.0f;
                        fs += FA[q] * fm_sinf(6.2831853f * fr_p[q]);
                    }
                    nz += fr_lev * 0.05f * eo_fridge_vol * fs;
                }
                if (eo_radio_on || rd_lev > 0.0001f) {   /* the radio: Dm7, G7, Cmaj7, A7, on a bossa pattern; plucks, softened, like a wall is in the way */
                    /* four stock jazz turnarounds (in C), and now and then it moves on: another progression, and another key, the way a standard would */
                    static const uint8_t CH[4][4][4] = {
                        {{50, 53, 57, 60}, {55, 59, 62, 65}, {52, 55, 59, 64}, {49, 52, 55, 57}},   /* ii V I VI7: Dm7 G7 Cmaj7 A7 */
                        {{52, 55, 59, 62}, {49, 52, 55, 59}, {50, 53, 57, 60}, {55, 59, 62, 65}},   /* iii VI ii V: Em7 A7 Dm7 G7 */
                        {{52, 55, 59, 64}, {49, 52, 55, 59}, {50, 53, 57, 60}, {55, 59, 62, 65}},   /* I VI ii V: Cmaj7 A7 Dm7 G7 */
                        {{50, 53, 56, 60}, {55, 59, 62, 65}, {48, 51, 55, 58}, {53, 56, 60, 63}}};  /* minor ii V i iv: Dm7b5 G7 Cm7 Fm7 */
                    static const uint8_t BS[4][4][2] = {
                        {{38, 45}, {43, 50}, {36, 43}, {33, 40}}, {{40, 47}, {33, 40}, {38, 45}, {43, 50}},
                        {{36, 43}, {33, 40}, {38, 45}, {43, 50}}, {{38, 45}, {43, 50}, {36, 43}, {41, 48}}};
                    uint32_t k;
                    float sum = 0.0f;
                    {   /* it dips in about half a second but comes back slowly (a couple of seconds), so the return is never felt as a jump */
                        float tl = eo_radio_on ? eo_radio_vol : 0.0f;
                        rd_lev += (tl - rd_lev) * (tl > rd_lev ? 0.000012f : 0.00004f);
                        rd_duck += (eo_radio_duck - rd_duck) * (eo_radio_duck > rd_duck ? 0.00004f : 0.000012f);
                    }
                    if (rd_cur != eo_radio_st) {         /* a new station: the old notes stop, and the new one starts on its first step */
                        rd_cur = eo_radio_st;
                        rd_step = 0;
                        for (k = 0; k < 9u; k++) {
                            rd_e[k] = 0.0f;
                            rd_g[k] = 1.0f;
                            rd_ac[k] = 1.0f;
                            rd_dc[k] = 0.99991f;
                            rd_w[k] = 0;
                        }
                        rd_len = rd_cur == 1u ? 22050u : rd_cur == 2u ? 12348u : rd_cur == 3u ? 15876u : 10176u;   /* the step: bossa 130 bpm eighths, drift half a second, waltz 107 bpm eighths, groove 83 bpm eighths */
                        rd_t = rd_len;
                    }
                    if ((rd_cur == 0u || rd_cur == 2u) && ++rd_t >= rd_len) {   /* (the three sketch stations keep their own time, in eo_sketch) */
                        uint32_t stt = rd_step++, st = stt & 31u, bar = (st >> 3) & 3u;
                        rd_t = 0;
                        if (rd_cur == 2u) {              /* music-box waltz, cozy: C Am F G C Am Dm G, one bar of 3/4 (six eighths) each; a low note, then two high plucks, each a little different, a lazy swing, and a soft pad breathing under the bar */
                            static const uint8_t TRI[5][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}, {50, 53, 57}};
                            static const uint8_t SEQ[8] = {0, 1, 2, 3, 0, 1, 4, 3};
                            uint32_t wb = (stt / 6u) & 7u, ws = stt % 6u, rr;
                            const uint8_t *tr = TRI[SEQ[wb]];
                            uint32_t fill = (wb == 7u && ((stt / 48u * 5u + 2u) % 7u) < 3u);   /* now and then the last bar of the round is a fill: a run up the chord */
                            rd_s ^= rd_s << 13;
                            rd_s ^= rd_s >> 17;
                            rd_s ^= rd_s << 5;
                            rr = rd_s >> 8;
                            rd_len = (ws & 1u) ? 11000u : 13696u;   /* the off eighths arrive a little late (the two together stay 24696 samples) */
                            if (ws == 0u) {
                                rd_inc[8] = eo_note_inc((int32_t)tr[0] - 12);
                                rd_e[8] = 0.8f + 0.2f * (float)(rr & 15u) / 15.0f;
                                rd_w[8] = 0;
                                rd_dc[8] = 0.99990f;
                                for (k = 0; k < 3u; k++) {   /* the pad: the bar's three notes in the middle, an octave above the bass and an octave below the plucks, with a quicker attack (about 25 ms) and letting go */
                                    rd_inc[4u + k] = eo_note_inc((int32_t)tr[k]);
                                    rd_e[4u + k] = 1.0f;
                                    rd_g[4u + k] = 0.0f;
                                    rd_ac[4u + k] = 0.0009f;
                                    rd_dc[4u + k] = 0.99997f;
                                    rd_w[4u + k] = 2;
                                }
                            }
                            if (fill && ws >= 2u) {
                                uint32_t v = rd_rr++ & 3u;
                                rd_inc[v] = eo_note_inc((int32_t)(ws == 2u ? tr[1] + 12u : ws == 3u ? tr[2] + 12u : ws == 4u ? tr[0] + 24u : tr[1] + 24u));
                                rd_e[v] = 0.65f + 0.1f * (float)(ws - 2u);   /* getting louder as it climbs */
                                rd_g[v] = 1.0f;
                                rd_ac[v] = 1.0f;
                                rd_w[v] = 1;
                                rd_dc[v] = 0.99996f;
                            } else if (ws == 2u || (ws == 4u && (rr & 7u) != 0u) || (ws == 5u && (wb & 1u) && (rr & 3u) != 0u)) {   /* now and then a pluck is left out */
                                uint32_t v = rd_rr++ & 3u;
                                rd_inc[v] = eo_note_inc((int32_t)tr[ws == 2u ? 1u : ws == 4u ? 2u : 0u] + 12);
                                rd_e[v] = 0.7f + 0.3f * (float)((rr >> 4) & 15u) / 15.0f;
                                rd_g[v] = 1.0f;
                                rd_ac[v] = 1.0f;
                                rd_w[v] = 1;
                                rd_dc[v] = 0.99996f;
                            }
                            {   /* a top line that comes and goes: a form 6 eight-bar rounds (80 s) long, then again with its two phrases swapped:
                                 * rest, enters on the last four bars, the first phrase, the answering phrase, leaves after four bars, rest */
                                static const uint8_t ML[2][8][2][2] = {   /* phrase, bar, note, {step, note} (255: none): a long note or two, fitted to the chord of the bar */
                                    {{{0, 76}, {255, 0}}, {{0, 81}, {255, 0}}, {{255, 0}, {255, 0}}, {{0, 79}, {255, 0}}, {{0, 76}, {255, 0}}, {{3, 84}, {255, 0}}, {{255, 0}, {255, 0}}, {{0, 74}, {255, 0}}},
                                    {{{0, 79}, {255, 0}}, {{255, 0}, {255, 0}}, {{0, 77}, {255, 0}}, {{0, 74}, {255, 0}}, {{3, 76}, {255, 0}}, {{0, 81}, {255, 0}}, {{255, 0}, {255, 0}}, {{0, 71}, {255, 0}}}};
                                uint32_t cy = stt / 48u, ph6 = cy % 6u, on, pr, j;
                                on = ph6 == 1u ? (wb >= 4u) : ph6 == 2u || ph6 == 3u ? 1u : ph6 == 4u ? (wb < 4u) : 0u;
                                pr = ((ph6 == 3u || ph6 == 4u) ? 1u : 0u) ^ ((cy / 6u) & 1u);
                                if (on)
                                    for (j = 0; j < 2u; j++)
                                        if (ML[pr][wb][j][0] == ws) {
                                            rd_inc[7] = eo_note_inc((int32_t)ML[pr][wb][j][1]);
                                            rd_e[7] = ph6 == 1u || ph6 == 4u ? 0.7f : 1.0f;   /* softer coming in and going out */
                                            rd_g[7] = 0.0f;
                                            rd_ac[7] = 0.004f;
                                            rd_w[7] = 0;
                                            rd_dc[7] = 0.99996f;
                                        }
                            }
                        } else {
                        if (st == 0u && stt) {           /* a whole 4-bar chorus has gone round: after two or three, a change */
                            rd_loops++;
                            if (rd_loops >= rd_hold) {
                                uint32_t r;
                                rd_s ^= rd_s << 13;
                                rd_s ^= rd_s >> 17;
                                rd_s ^= rd_s << 5;
                                r = (rd_s >> 8) % 10u;
                                rd_loops = 0;
                                rd_hold = 2u + ((rd_s >> 4) & 1u);
                                rd_prog = (rd_prog + 1u + ((rd_s >> 12) % 3u)) & 3u;   /* never the same twice running */
                                rd_tr += r < 7u ? 5 : r < 9u ? 1 : -2;                   /* up a fourth (the cycle), or a half step up, or a whole step down */
                                while (rd_tr > 9)
                                    rd_tr -= 12;
                                while (rd_tr < -2)
                                    rd_tr += 12;
                                eo_rd_tr = rd_tr;
                                eo_rd_changes++;
                            }
                        }
                        st &= 7u;
                        if (st == 0u || st == 3u || st == 6u)
                            for (k = 0; k < 4u; k++) {
                                rd_inc[k] = eo_note_inc((int32_t)CH[rd_prog][bar][k] + rd_tr);
                                rd_e[k] = 1.0f;
                                rd_dc[k] = 0.99991f;
                            }
                        if (st == 0u || st == 4u) {
                            rd_inc[8] = eo_note_inc((int32_t)BS[rd_prog][bar][st == 4u ? 1u : 0u] + rd_tr);
                            rd_e[8] = 1.0f;
                            rd_dc[8] = 0.99985f;
                        }
                        }
                    }
                    if (rd_cur == 1u || rd_cur == 3u)
                        sum = eo_sketch(rd_cur, eo_rd_bend);
                    rd_mel = 0.0f;
                    if (rd_cur == 2u) {                  /* a little tape wobble */
                        rd_wob += 0.5f / 44100.0f;
                        if (rd_wob >= 1.0f)
                            rd_wob -= 1.0f;
                    }
                    for (k = 0; k < 9u; k++) {
                        float ph, o;
                        if (rd_e[k] < 0.0003f)
                            continue;
                        rd_ph[k] += rd_inc[k] * eo_rd_bend * (rd_cur == 2u ? 1.0f + 0.004f * fm_sinf(6.2831853f * rd_wob) : 1.0f);
                        if (rd_ph[k] >= 1.0f)
                            rd_ph[k] -= 1.0f;
                        ph = 6.2831853f * rd_ph[k];
                        if (rd_w[k] == 1u)               /* a music box: a bright tine, then its overtone dying faster */
                            o = fm_sinf(ph) + 0.35f * fm_sinf(3.0f * ph) * rd_e[k];
                        else if (rd_w[k] == 2u)          /* a pad: plain and soft */
                            o = fm_sinf(ph) + 0.12f * fm_sinf(2.0f * ph);
                        else
                            o = fm_sinf(ph) + 0.3f * fm_sinf(2.0f * ph);
                        rd_g[k] += (1.0f - rd_g[k]) * rd_ac[k];
                        if (k == 7u && rd_cur == 2u)
                            rd_mel = o * rd_e[k] * rd_g[k] * 0.30f;
                        sum += o * rd_e[k] * rd_g[k] * (k == 8u ? (rd_cur == 2u ? 0.7f : 0.9f) : rd_cur == 2u ? (k == 7u ? 0.30f : k >= 4u ? 0.09f : 0.5f) : 0.3f);
                        rd_e[k] *= rd_dc[k];
                    }
                    if (rd_br > 0.001f) {                /* the brushes: a soft hiss that dies away fast */
                        rd_s ^= rd_s << 13;
                        rd_s ^= rd_s >> 17;
                        rd_s ^= rd_s << 5;
                        sum += ((float)(int32_t)(rd_s >> 8) / 8388608.0f - 1.0f) * rd_br * 0.22f;
                        rd_br *= 0.9993f;
                    }
                    if (rd_cur == 0u || rd_cur == 2u) {
                        rd_lp += (0.16f - 0.11f * rd_duck) * (1.0f - 0.8f * eo_radio_wash) * (sum - rd_lp);   /* turned down: a darker low-pass as well as softer */
                        rd = rd_lp * rd_lev * 0.073f;   /* 2 dB louder than before (0.058) */
                    } else {   /* the sketches had a 2nd-order low-pass (2300 Hz, the waltz 3200): two one-pole stages, turned down the same way */
                        float lk = (rd_cur == 2u ? 0.48f : 0.36f) * (1.0f - 0.69f * rd_duck) * (1.0f - 0.8f * eo_radio_wash);
                        rd_lp += lk * (sum - rd_lp);
                        rd_lp2 += lk * (rd_lp - rd_lp2);
                        rd = rd_lp2 * rd_lev * (rd_cur == 1u ? SK_G1 : rd_cur == 2u ? SK_G2 : SK_G3);
                    }
                }
                if (eo_scan_mode || sc_lev > 0.0005f) {   /* the dial: a model of an AM radio being tuned. What you hear is not the carrier itself but what a receiver makes of it:
                    * a tuning whistle (the station's carrier beating against the receiver's own oscillator, so it falls through zero as you reach the station),
                    * the speech or music in a narrow band (about 300 Hz to 3 kHz), and static: hiss and crackle that is loudest between stations. */
                    uint32_t md = eo_scan_mode;
                    float nz2, hiss, sg = 0.0f, tgt = md ? eo_scan_vol : 0.0f, ph2;
                    sc_lev += (tgt - sc_lev) * 0.003f;
                    sc_s ^= sc_s << 13;
                    sc_s ^= sc_s >> 17;
                    sc_s ^= sc_s << 5;
                    nz2 = (float)(int32_t)(sc_s >> 8) / 8388608.0f - 1.0f;
                    hiss = nz2 - sc_n1;                      /* white noise, high-passed: a hiss */
                    sc_n1 += 0.5f * (nz2 - sc_n1);
                    if (((sc_s >> 3) & 0x7FFu) == 0u)
                        sc_crk = ((sc_s >> 20) & 1u) ? 1.0f : -1.0f;      /* now and then a crackle */
                    sc_crk *= 0.93f;
                    if (md == 1u) {
                        sc_ph += eo_scan_f / 44100.0f;
                        if (sc_ph >= 1.0f)
                            sc_ph -= 1.0f;
                        sg = 0.45f * fm_sinf(6.2831853f * sc_ph);
                    } else if (md == 2u) {                   /* a talk show: a voice by rule: a buzzing larynx through two formants (the vowel's resonances), syllable by syllable, with words and breaths between */
                        static const uint16_t FV[6][2] = {{700, 1220}, {530, 1840}, {270, 2290}, {570, 840}, {300, 870}, {660, 1720}};
                        float ex, y0;
                        uint32_t q;
                        if (sc_t >= sc_syl) {                // a new syllable
                            uint32_t vw = (sc_s >> 9) % 6u, rest = (sc_nsyl >= 2u + ((sc_s >> 14) & 3u));
                            for (q = 0; q < 2u; q++) {
                                float th = 6.2831853f * (float)FV[vw][q] / 44100.0f, rr = q ? 0.965f : 0.975f;
                                sc_a1[q] = 2.0f * rr * fm_sinf(th + 1.5707963f);
                                sc_a2[q] = -rr * rr;
                            }
                            sc_f0 = 98.0f + (float)((sc_s >> 13) % 40u) - 2.0f * (float)sc_nsyl;   /* the pitch wanders, and sinks along a phrase */
                            sc_syl = sc_t + 7500u + ((sc_s >> 5) % 7500u);         /* 170 to 340 ms: a slow talker */
                            sc_env = rest ? 0.0f : 1.0f;
                            if (rest) {
                                sc_nsyl = 0;
                                sc_syl += 14000u + ((sc_s >> 8) % 10000u);         /* a pause between sentences */
                            } else
                                sc_nsyl++;
                            sc_g = 0.9f;                          /* a consonant: a puff of noise at the start */
                        }
                        {
                            float a = (float)(sc_syl - sc_t);
                            ex = a > 5000.0f ? 1.0f : a / 5000.0f;       /* each syllable swells and dies away */
                            ex *= sc_env;
                        }
                        sc_vp += sc_f0 / 44100.0f;
                        if (sc_vp >= 1.0f)
                            sc_vp -= 1.0f;
                        y0 = (1.0f - sc_vp) * (1.0f - sc_vp) * 2.0f - 0.66f;        /* a glottal pulse */
                        sg = 0.0f;
                        for (q = 0; q < 2u; q++) {
                            float y = 0.0035f * y0 + sc_a1[q] * sc_y1[q] + sc_a2[q] * sc_y2[q];
                            sc_y2[q] = sc_y1[q];
                            sc_y1[q] = y;
                            sg += y * (q ? 0.8f : 1.0f);
                        }
                        sg = sg * ex + sc_g * hiss * 0.25f * ex;
                        sc_g *= 0.9992f;
                        sc_t++;
                    } else if (md == 3u) {                    // a polka: an accordion, oom-pah in 2/4 at 120 bpm: a bass note, a chord, over a little tune
                        static const uint8_t PB[4] = {48, 41, 43, 48}, PC[4][3] = {{60, 64, 67}, {60, 65, 69}, {62, 65, 71}, {60, 64, 67}}, PM[8] = {64, 67, 69, 65, 71, 67, 72, 67};
                        float o;
                        uint32_t q;
                        if (++sc_ptick >= 11025u) {
                            uint32_t e = sc_pst++, pb = (e >> 2) & 3u;
                            sc_ptick = 0;
                            if ((e & 1u) == 0u) {
                                sc_pp[0] = 0.0f;
                                sc_pe[0] = 1.0f;
                                sc_pc = (float)eo_note_inc((int32_t)PB[pb]);
                            } else {
                                for (q = 0; q < 3u; q++) {
                                    sc_pe[1u + q] = 1.0f;
                                    sc_ci[q] = (float)eo_note_inc((int32_t)PC[pb][q]);
                                }
                            }
                            if ((e & 1u) == 0u) {
                                sc_pe[4] = 1.0f;
                                sc_pe[5] = (float)eo_note_inc((int32_t)PM[(e >> 1) & 7u]);
                            }
                        }
                        o = 0.0f;
                        sc_pp[0] += sc_pc;
                        if (sc_pp[0] >= 1.0f)
                            sc_pp[0] -= 1.0f;
                        o += (sc_pp[0] * 2.0f - 1.0f) * sc_pe[0] * 0.7f;
                        sc_pe[0] *= 0.99985f;
                        for (q = 0; q < 3u; q++) {                // the chord: three saws, a short stab
                            static PLAT_POOL float cp[3];
                            cp[q] += sc_ci[q];
                            if (cp[q] >= 1.0f)
                                cp[q] -= 1.0f;
                            o += (cp[q] * 2.0f - 1.0f) * sc_pe[1u + q] * 0.22f;
                            sc_pe[1u + q] *= 0.99975f;
                        }
                        {                                         // the tune: two reeds a hair apart (a musette)
                            static PLAT_POOL float mp1, mp2;
                            mp1 += sc_pe[5];
                            mp2 += sc_pe[5] * 1.006f;
                            if (mp1 >= 1.0f)
                                mp1 -= 1.0f;
                            if (mp2 >= 1.0f)
                                mp2 -= 1.0f;
                            o += ((mp1 + mp2) - 1.0f) * sc_pe[4] * 0.3f;
                            sc_pe[4] *= 0.99992f;
                        }
                        sg = o * 0.6f;
                    }
                    ph2 = (md == 2u ? 1.0f : md == 3u ? 1.0f : 0.8f);
                    sg = sg * ph2 + (0.55f * hiss + 0.9f * sc_crk) * eo_scan_static;
                    if (md == 1u) {                          // the whistle's highs shaved a little, so it is not so sharp
                        sc_wl += 0.22f * (sg - sc_wl);
                        sg = sc_wl;
                    }
                    sc_lp += 0.34f * (sg - sc_lp);           // a narrow band, like an AM speaker: about 300 Hz to 3 kHz
                    sc_hp += 0.04f * (sc_lp - sc_hp);
                    rd += (sc_lp - sc_hp) * sc_lev * 0.25f;
                }
                if (sc_cseen != eo_scan_click) {         /* a click: the dial's detent, a short tick and a low knock */
                    sc_cseen = eo_scan_click;
                    sc_cenv = 1.0f;
                    sc_cph = 0.0f;
                }
                if (sc_cenv > 0.001f) {
                    float cn;
                    sc_s ^= sc_s << 13;
                    sc_s ^= sc_s >> 17;
                    sc_s ^= sc_s << 5;
                    cn = (float)(int32_t)(sc_s >> 8) / 8388608.0f - 1.0f;
                    sc_cph += 420.0f / 44100.0f;
                    if (sc_cph >= 1.0f)
                        sc_cph -= 1.0f;
                    rd += (0.55f * cn * sc_cenv * sc_cenv + 0.9f * fm_sinf(6.2831853f * sc_cph) * sc_cenv) * 0.16f;
                    sc_cenv *= 0.9988f;
                }
                rd_prev = rd;
                if (cr_seen != eo_cricket_trig) {   /* a cricket: a high trill, three or four little pulses, ducking in and out */
                    cr_seen = eo_cricket_trig;
                    cr_age = 0.0f;
                }
                if (cr_age < 0.42f) {
                    float ph = cr_age * 11.0f, fr = ph - (float)(int32_t)ph, win = cr_age < 0.04f ? cr_age * 25.0f : cr_age > 0.36f ? (0.42f - cr_age) * 16.0f : 1.0f;
                    cr_age += 1.0f / 44100.0f;
                    cr_ph += 4300.0f / 44100.0f;
                    if (cr_ph >= 1.0f)
                        cr_ph -= 1.0f;
                    cr = fr < 0.55f ? fm_sinf(6.2831853f * cr_ph) * fm_sinf(3.14159265f * fr / 0.55f) * win * eo_cricket_vol : 0.0f;
                }
                if (dp_seen != eo_drop_trig) {           /* a raindrop: a very short, bright tick with a tiny ring, on the next of four voices */
                    uint32_t dk = dp_next++ & 3u;
                    dp_seen = eo_drop_trig;
                    dp_amp[dk] = eo_drop_amp;
                    dp_inc[dk] = eo_drop_freq / 44100.0f;
                    dp_ph[dk] = 0.0f;
                    dp_nz[dk] = 1.0f;
                }
                {
                    uint32_t dk;
                    for (dk = 0; dk < 4u; dk++) {
                        if (dp_amp[dk] > 0.0005f) {
                            float dn;
                            sc_s ^= sc_s << 13;
                            sc_s ^= sc_s >> 17;
                            sc_s ^= sc_s << 5;
                            dn = (float)(int32_t)(sc_s >> 8) / 8388608.0f - 1.0f;
                            dp_ph[dk] += dp_inc[dk];
                            if (dp_ph[dk] >= 1.0f)
                                dp_ph[dk] -= 1.0f;
                            dr += (0.7f * fm_sinf(6.2831853f * dp_ph[dk]) + 0.5f * dn * dp_nz[dk]) * dp_amp[dk];
                            dp_amp[dk] *= 0.9962f;                 /* about 6 ms to fade: a tick, not a note */
                            dp_nz[dk] *= 0.93f;                    /* the noise part is only the first millisecond or so */
                        }
                    }
                }
                }
                if (fk) {                        /* the whole funk band sits 3 dB down, so the lead (turned up) leads */
                    cs *= 0.72f;
                    bl *= 0.72f;
                    bs *= 0.72f;
                    ey *= 0.72f;
                    wb *= 0.72f;
                }
                if (part == 2u) {
                    rn_bc[i] = cs;
                    rn_br[i] = bl + bs + wb * 0.45f + ey * 0.2f;
                } else {
                    v = vo * bend + wn_o * VOICE_GAIN * eo_voice_trim + cs * bend + bv + bl + bs + nz + rd + cr + dr + wet * 0.45f + ey * 0.2f;
                }
            }
        }
        if (part == 2u)
            continue;
        if (smp_run) {                   /* the intro music, played from notes at the engine's own rate (app/eo_theme.h) */
            float ts;
            v += eo_theme_next(&th_st, &ts) * SMP_GAIN * smp_g;
            th_send = ts * SMP_GAIN * smp_g;   /* (into the reverb on the next sample: the same small reverb as the ostinato's) */
            if (!th_st.run)
                smp_run = 0;
            if (smp_stop) {
                smp_g -= 0.002f;
                if (smp_g <= 0.0f)
                    smp_run = 0;
            }
        }
        s = (v + eo_lookup(eo_wt_soft, eo_drone_phase) * eo_drone_level * bend + eo_tt_next()) * gain_now * (eo_ppmode ? 1.5f * eo_ad_gain : 1.0f);   /* Pitch Please's music peaked near -19 dBFS in the simulator (the other games peak near -3): +3.5 dB, still far from clipping */
        rn_pre[i] = s;
        rn_gfs[i] = gain_now * (eo_ppmode ? 1.5f * eo_ad_gain : 1.0f);
    }
    if (part == 1u && (!job_ok || plat_cpu2_wait() != 0))
        rend_part(0, n, master_q12, 2u);     /* it didn't take the job, or dropped it: the band is done here */
    if (part != 2u) {
        for (i = 0; i < n; i++) {
            float s = rn_pre[i];
            if (part == 1u)
                s += (rn_bc[i] * rn_bnd[i] + rn_br[i]) * rn_gfs[i];
            s = eo_underwater(s);
            lr[2 * i] = (int32_t)s;
            lr[2 * i + 1] = (int32_t)s;
        }
        eo_smp_run = smp_run;
        eo_bend_v = bend_s;
    }
}

static void rend_job(uint32_t arg)       /* the second core: the band of the block the first core is rendering */
{
    (void)arg;
    rend_part(0, rn_n, rn_q12, 2u);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t part = (eo_ppmode && !eo_jam_fx && plat_cpu2_on()) ? 1u : 3u;
    if (part == 1u)
        rn_split++;
    while (n) {
        uint32_t c = n > APP_BLOCK ? APP_BLOCK : n;
        rend_part(lr, c, master_q12, part);
        lr += 2u * c;
        n -= c;
    }
}

/* ------------------------------------------------------------ the sequencer --- */
/* a timeline of notes on the 1 kHz clock: the main loop fills it (while seq_on is 0) and starts it; app_tick plays it
 * and says when it is done. A stimulus, a chime and the answer all go through it. For Copycat's introduction the tick
 * also sets the drone's level: loud while the root is alone (the first seq_root_ms), softer under the melody. */
#define SEQ_MAX 24u                      /* what the games may count on (Copycat and Simone decide by it) */
#define SEQ_CAP 84u                      /* the arrays: Wrong Note's two plays of 8 bars, a root and a thud */
static uint16_t seq_at[SEQ_CAP], seq_len[SEQ_CAP];    /* each note: when it starts and how long it sounds, ms */
static uint8_t seq_key[SEQ_CAP];                      /* and its key */
static uint8_t seq_vo[SEQ_CAP], seq_vo_stage[SEQ_CAP];   /* each note's own voice (0xFF: the chosen one); the stage is filled first */
static uint8_t seq_mute[SEQ_CAP];                     /* and whether it is silent (Simone: only when sim_mute is on) */
static uint8_t sim_mute;                              /* 1: this round every note is silent; 2: one of them is (use your eyes) */
static uint8_t seq_hl[SEQ_CAP];                       /* and whether it lights, when only some notes do */
static PLAT_POOL int16_t seq_c0[SEQ_CAP], seq_c1[SEQ_CAP];   /* and its detune in cents, at its start and its end (a glide between), read only when seq_fine */
static volatile uint8_t seq_fine, seq_fine_stage;     /* 1: this sequence's notes have detunes; the stage is set first (eo_seq_start takes it, once) */
static volatile int32_t seq_cents_now;                /* the detune sounding now, in cents (the tests) */
static volatile uint8_t seq_vol, seq_vol_stage;       /* this sequence's loudness in percent (0: the usual 90); the stage is set first (eo_seq_start takes it, once). Transpose Echo's mountain echoes quieter */
static uint32_t seq_n, seq_end;
static volatile uint32_t seq_pos;        /* ms since the start */
static volatile uint32_t seq_lit;        /* the key sounding now, as a bit (0 when this sequence is not shown) */
static volatile uint32_t seq_root_ms;    /* 0, or: the drone is loud for this long, then soft */
static volatile uint8_t seq_on, seq_done, seq_show;

static volatile uint8_t pp_rew;                      /* 1: the beat starts again from the first beat of the bar it is in (the pause is over); the bar is not counted again */
static volatile uint8_t pp_beat_on;                  /* Pitch Please's backing beat: on, the length of an eighth in ms, and a count that restarts the bar */
static volatile uint16_t pp_beat_per = 333u;
static volatile uint32_t pp_beat_sig;
static volatile uint8_t pp_pro_on, pp_pro_done, pp_pro_step;   /* the sound check that opens Pitch Please: she counts in and plays with you, no hearing first */
static volatile uint32_t pp_pro_sig, pp_pro_beat;
static volatile int32_t pp_pro_deg = -1;              /* the note she is playing now (0 = C, 2 = D), -1 = none */
static void pp_beat_tick(void);                      /* below, with the chord tables */
static void wn_beat_tick(void);                      /* Wrong Note's office beat, and its melody's notes (eo_wn_game.h) */
static void wn_mel_tick(int32_t i);
static int32_t wn_mel_i = -1;                        /* the melody note it last started */
static volatile uint8_t pp_ch_now, pp_ch_next;
static uint32_t pp_mg_n;                     /* Level 3: the sustained synth lines so far */
static uint32_t pp_chant_n;                  /* Level 2: the chants so far */
static uint32_t pp_dr_sol_n;                 /* Level 6: the Solina's chords so far */
static uint32_t pp_harp_n;                   /* Level 2: the harp glissandos so far */
static uint32_t pp_pop_str_n;                /* Level 2: the string chords laid down so far (the host tests count them) */
static volatile uint8_t pp_build;            /* Level 2: 1 the first bar of the build into the repeat, 2 the second (it escalates), 0 otherwise */
static volatile uint8_t pp_band, pp_btbar;   /* the band that plays and the bar it thinks it is in: the level and pp_tbar, except in the medley (Level 17), where each song plays a stretch of itself */
static volatile uint32_t pp_key_n;            /* key changes so far (the tests count them) */
static volatile uint8_t pp_mhold;            /* the medley: 0 a song plays; 1 a join (a held V7 of the next key, slowing); 2 the last chord */
static volatile uint8_t pp_sec, pp_emb, pp_final, pp_held, pp_phr, pp_tbar, pp_fill;   /* pp_tbar: the bar the beat is in: the beat counts the bars, so the chord and the downbeat can never disagree */   /* section 0 A, 1 A', 2 B, 3 A''; how much is added on top; the last bar; the root is being held */       /* the chord of this bar and the next (0xFF = none): the riff plays the one and leads to the other */

void app_tick(void)
{
    uint32_t i, p;
    int32_t act = -1;
    pp_beat_tick();
    wn_beat_tick();
    if (!seq_on) {
        wns_gate = 0;
        return;
    }
    p = seq_pos++;
    if (seq_root_ms)
        eo_drone_vol = p < seq_root_ms ? 1.0f : 0.5f;
    if (p >= seq_end) {
        voice_note = -1;
        voice_fx = 0xFFu;
        seq_lit = 0;
        seq_on = 0;
        seq_done = 1;
        eo_fine = 1.0f;
        seq_cents_now = 0;
        return;
    }
    for (i = 0; i < seq_n; i++)
        if (p >= seq_at[i] && p < (uint32_t)seq_at[i] + seq_len[i])
            act = (int32_t)i;
    wn_mel_tick(act);
    if (act >= 0) {
        voice_vel = seq_vol ? (float)seq_vol / 100.0f : 0.9f;
        voice_fx = seq_vo[act];
        voice_note = (set.game == GAME_SIMON && sim_mute && seq_mute[act]) ? -1 : KEY_NOTE0 + seq_key[act] + (set.game == GAME_SIMON && seq_key[act] <= 26u ? 12 : 0);   /* her bell sounds an octave up: easier to hear; a silent note only lights */
        seq_lit = (seq_key[act] <= 26u && seq_vo[act] == 0xFFu && (seq_show == 1u || (seq_show == 2u && seq_hl[act]))) ? 1u << seq_key[act] : 0u;
        if (seq_fine && (seq_c0[act] | seq_c1[act])) {   /* a detuned note, or a glide: straight from its start detune to its end one */
            float c = (float)seq_c0[act] + (float)(seq_c1[act] - seq_c0[act]) * (float)(p - seq_at[act]) / (float)(seq_len[act] ? seq_len[act] : 1u);
            seq_cents_now = (int32_t)c;
            eo_fine = fm_exp2f(c / 1200.0f);
        } else {
            seq_cents_now = 0;
            eo_fine = 1.0f;
        }
    } else {
        voice_note = -1;
        seq_lit = 0;
    }
}

static void eo_seq_start(uint32_t root_ms, uint32_t show)  /* last, after the arrays are filled */
{
    uint32_t i;
    for (i = 0; i < SEQ_CAP; i++) {      /* the notes' own voices, once; the next sequence starts from the chosen one */
        seq_vo[i] = seq_vo_stage[i];
        seq_vo_stage[i] = 0xFFu;
    }
    voice_fx = 0xFFu;
    voice_note = -1;
    wn_mel_i = -1;
    seq_fine = seq_fine_stage;           /* (only the sequence it was staged for) */
    seq_fine_stage = 0;
    seq_vol = seq_vol_stage;
    seq_vol_stage = 0;
    eo_fine = 1.0f;
    seq_root_ms = root_ms;
    seq_show = (uint8_t)show;
    seq_pos = 0;
    seq_done = 0;
    seq_on = 1;
}

static void eo_drone_set(int32_t note, float vol)    /* note -1: off */
{
    eo_drone_vol = vol;
    eo_drone_note = note;
}

void app_panic(void)                     /* silence now: a sequence stopped, both voices released */
{
    seq_on = 0;
    seq_lit = 0;
    wnb_on = 0;
    voice_fx = 0xFFu;
    voice_note = -1;
    eo_drone_note = -1;
    eo_water = 0;
    eo_smp_kill = 1;                     /* silence the intro music at once (it no longer reads the resource region, but a panic is quiet) */
    voice_level = 0.0f;
    eo_drone_level = 0.0f;
    { uint32_t j; for (j = 0; j < CHORD_VOICES; j++) { eo_chord_note[j] = -1; eo_clev[j] = 0.0f; } }
}

/* ----------------------------------------------------------------- the game --- */
enum { ST_READY, ST_LISTEN, ST_TURN, ST_WIN, ST_MISS, ST_GAP, ST_LEVELUP, ST_INTRO, ST_CONTROLS, ST_MOVIE, ST_SELECT, ST_SIMONE, ST_WISH, ST_VAN, ST_LOOK, ST_WN, ST_CD, ST_TT, ST_BS, ST_TS, ST_TE };
#define MV_PRES_MS 1700u                 /* the movie: ASilagy presents (up 0.5 s, still 0.9 s, a block dissolve 0.3 s) */
#define MV_MUSIC_MS 1800u                /* then a beat of black, and the music starts: the montage */
#define MV_ROSTER 5600u                  /* (in the music) the montage ends and the whole cast builds up, one by one */
#define MV_FINALE 7750u                  /* (in the music) the last chord stab: the title lands */
static uint32_t mv_t0, mv_m0;            /* the movie's start, and the music's */
static uint8_t mv_stage, eo_cat_seen, eo_sim_seen, sel_cur;   /* its sound cues done; the cat has introduced itself; the select's cursor */
static void mv_end(void);                /* the power-on movie and the game select (below the screen code) */
static void sel_move(int32_t d);
static void sel_blip(uint32_t key, uint8_t vo);
static void sim_end(void);
static void sim_key(uint32_t now);
static void sim_enter_up(void);
static void van_key(uint32_t new_keys, uint32_t new_btn);
static void van_level_step(int32_t d);
static void van_tenish_turn(int32_t d);
static void van_enter(void);
static void van_tick(uint32_t now);
static void van_vol_nudge(uint32_t now);
static void van_scene(uint32_t now);
static void van_bands(uint32_t now);
static void wn_enter(void);                /* Wrong Note (the hedgehog): eo_wn_game.h */
static void wn_press(uint32_t new_keys, uint32_t new_btn);
static void wn_level_step(int32_t d);
static void wn_tick(uint32_t now);
static void wn_bands(uint32_t now);
static void wn_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim);
static void bs_enter(void);                /* Beep Sweep (the crab): eo_bs_game.h */
static void bs_press(uint32_t new_keys, uint32_t new_btn);
static void bs_level_step(int32_t d);
static void bs_tick(uint32_t now);
static void bs_bands(uint32_t now);
static void bs_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim);
static void te_enter(void);                /* Transpose Echo (the goat): eo_te_game.h */
static void te_press(uint32_t new_keys, uint32_t new_btn);
static void te_level_step(int32_t d);
static void te_tick(uint32_t now);
static void te_bands(uint32_t now);
static void te_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim);
static void ts_enter(void);                /* Tweet Sheet (the birds): eo_ts_game.h */
static void ts_press(uint32_t new_keys, uint32_t new_btn);
static void ts_level_step(int32_t d);
static void ts_tick(uint32_t now);
static void ts_bands(uint32_t now);
static void ts_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim);
static void cd_enter(void);                /* Chord Detective (the raccoon): eo_cd_game.h */
static void cd_press(uint32_t new_keys, uint32_t new_btn);
static void cd_level_step(int32_t d);
static void cd_tick(uint32_t now);
static void cd_bands(uint32_t now);
static void cd_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim);
static void tt_enter(void);                /* Tuna Tuner (the bear): eo_tt_game.h */
static void tt_press(uint32_t new_keys, uint32_t new_btn);
static void tt_knob(uint32_t k, int32_t e);
static void tt_tick(uint32_t now);
static void tt_bands(uint32_t now);
static void tt_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim);
static void sel_go(void);
static void sel_enter(void);
static void look_enter(void);
static uint8_t pp_on;                     /* Pitch Please's gameplay prototype is running (a slot on the select screen) */
static uint32_t pp_lit;                   /* the key you hold lights up while it is the right one (nothing else is lit) */
static void pp_enter(void);
static void pp_frame(uint32_t now, uint32_t new_keys, uint32_t keys, uint32_t new_btn);
static void pp_run(uint32_t real, uint32_t new_keys, uint32_t keys, uint32_t new_btn);
static uint8_t pp_pz;                        /* the pause: 0 playing, 1 paused (BUFFERING), 2 the count-in on the way back */
static uint32_t pp_poff;                     /* the ms the stream has spent paused (so far): its own clock is the real one minus this, and stands still while paused */
static uint32_t pp_ms(void) { return plat_ms() - pp_poff; }
static void pp_exit(void);
static void pp_knob(int32_t e);
static const char *const PP_LVNAME[PP_NLVL] = {"LO-FI", "POP", "FUNK", "REGGAE", "ROCK", "DREAMY", "MOODY JAZZ", "DISCO", "BOSSA", "BAROQUE", "WALTZ", "GOSPEL", "VIVACE", "PRELUDE", "MUSIC BOX", "SYNTHWAVE", "MEDLEY", "ANTHEM"};   /* each level's name (the bar under the chat, the waiting room) */
static void pp_knob_bass(int32_t e);
static void pp_knob_key(int32_t e);
static uint8_t look_face, look_glow, look_cnt;   /* the hidden look test: her expression (0..5), the glow step, her size step */
static void van_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim);
static void van_key_up(uint32_t rel);
enum { TX_READY, TX_ROOT, TX_LISTEN, TX_WATCH, TX_TURN, TX_NICE, TX_MISS, TX_OVER, TX_GOOD };
static const char *const TX[9] = {"READY", "ROOT", "LISTEN", "WATCH", "YOUR TURN", "NICE!", "MISS", "GAME OVER",
                                  "GOOD JOB!"};

#define EO_MAX_LEVELS 34u
typedef char eo_levels_fit[COPYCAT_LEVELS <= EO_MAX_LEVELS && SIMON_LEVELS <= EO_MAX_LEVELS ? 1 : -1];
/* what is different at a level: the three lines of the GOOD JOB card, by game and by the new level (2 and up) */
static const char *const eo_up_text[GAMES][EO_MAX_LEVELS + 1u][3] = {
    {   /* Simon */
        {0, 0, 0},
        {0, 0, 0},
        {"EVERYTHING GOES SLEEPY", "THE SCREEN RIPPLES, THE NOTES DRIFT", "NO HARDER, JUST DREAMIER"},
        {"A CRYSTAL BALL APPEARS", "BLUE SCREEN, THE WORDS ONLY", "SLEEPY MAY RETURN"},
        {"SHE LOSES HER PLACE", "WAIT FOR HER, THEN CARRY ON", "THE BALL AND THE SLEEP STILL COME"},
        {"SOME NOTES GO SILENT", "USE YOUR EYES: READ THE WORDS", "NOTHING ELSE CHANGES"},
        {"SHE SPEAKS IN RIDDLES", "THE RULE SAYS HOW TO PLAY IT BACK", "FIRST RIDDLE: EACH NOTE TWICE"},
        {"THE LIGHTS GO OUT", "THE OLDER NOTES SOUND IN THE DARK", "NEW RIDDLE: THE SECOND NOTE THRICE"},
        {"THE FINALE", "EVERY TRICK, ANY ROUND", "DO TOO WELL AND YOU PLAY BACKWARDS"},
    },
    {   /* Copycat: the new idea, a cat pun, then a word of cheer or a warning */
        {0, 0, 0},
        {0, 0, 0},
        {"THE LIGHTS ARE OFF NOW", "USE YOUR EARS, NOT YOUR EYES", "CATS SEE IN THE DARK. SO CAN YOU"},
        {"TWO NEW NOTES: FA AND SOL", "THE LIGHTS ARE BACK FOR THEM", "ONE NEW NOTE IN EVERY MELODY"},
        {"THE SAME NOTES, NO LIGHTS", "USE YOUR EARS, KITTEN", "FIVE NOTES: DO TO SOL"},
        {"FOUR NOTES IN A MELODY", "ONE MORE TO CATCH. NO FUR-GETTING", "STILL ONLY STEPS"},
        {"THIRDS JOIN THE STEPS", "SKIPPING A NOTE, CAT-WALK STYLE", "FOUR NOTES, STEPS AND THIRDS"},
        {"A NEW NOTE: LA, LIT UP", "THE LIGHTS ARE BACK. PURR-FECT", "LA IS IN EVERY MELODY"},
        {"LA, NOW BY EAR", "LIGHTS OFF. CLAWS OUT!", "SHORT MELODIES AGAIN"},
        {"SIX NOTES, FOUR IN A MELODY", "YOU'RE ON THE PROWL NOW", "STEPS AND THIRDS"},
        {"THE HIGH NOTES: TI AND DO", "LIGHTS ON TO MEET THEM", "A HIGH NOTE IN EVERY MELODY"},
        {"THE WHOLE OCTAVE, BY EAR", "LIGHTS OFF. EARS UP!", "THREE NOTES. NO RUSH"},
        {"FOUR NOTES OF THE OCTAVE", "YOU ARE PURR-FORMING WELL", "LISTEN CLOSELY"},
        {"SEMITONES: C TO G, LIT UP", "HALF STEPS. WATCH THE LIGHT", "SHORT AGAIN: THREE NOTES"},
        {"SEMITONES, NO LIGHTS", "HALF STEPS BY EAR. FELINE FINE?", "LISTEN FOR THE TINY STEPS"},
        {"LEAPS! BIG JUMPS ARE HERE", "MEOW! THIS IS GETTING HARDER", "A STEP FILLS THE GAP AFTER"},
        {"FOUR NOTES WITH A LEAP", "A BIT LONGER. STAY CALM", "CAT-APULT THROUGH IT"},
        {"LEAP TO ANY NOTE, NO SHAPE", "THE CONTOUR IS GONE. NO PEEKING!", "LISTEN FOR THE SHAPE YOURSELF"},
        {"FIVE NOTES, UP TO TWO LEAPS", "HOLD ON TO YOUR WHISKERS", "NINE LIVES, NO RUSH"},
        {"SEMITONES AND A LEAP", "TWO TRICKS IN ONE. YIKES, CAT", "FOUR NOTES ONLY"},
        {"PASSING NOTES, LIT UP", "CHROMATIC NOTES ACROSS THE OCTAVE", "ONE SEMITONE SNEAKS IN"},
        {"CHROMATIC, NO LIGHTS", "SNEAKY NOTES. TRUST YOUR EARS", "CAT BURGLAR MODE: ON"},
        {"NO DRONE. START ON THE ROOT", "NO MORE PURRING UNDER THE TUNE", "THE MELODY BEGINS ON THE ROOT"},
        {"A LONGER MELODY, NO DRONE", "FIVE NOTES. STAY ON THE ROOT", "YOU ARE CLAW-SOME"},
        {"IT NO LONGER STARTS ON THE ROOT", "FIND YOUR OWN WAY HOME", "TRUST YOUR EARS"},
        {"NOTES BELOW THE ROOT, LIT UP", "LOOK DOWN, KITTEN. LIGHTS ON", "A LOW NOTE IN EVERY MELODY"},
        {"BELOW THE ROOT, BY EAR", "LIGHTS OFF. LOOK OUT BELOW!", "FIVE NOTES AGAIN"},
        {"SIX NOTES, WIDE RANGE", "LONG TAILS, LONG MELODIES", "STAY CALM. KEEP LISTENING"},
        {"CHROMATIC LEAPS, LIT UP", "SEMITONE POUNCES!", "UP TO TWO IN A MELODY"},
        {"THE ROOT MOVES: C, G OR D", "A NEW KEY EVERY ROUND. SCAT, CAT!", "THE MELODY STARTS ON THE ROOT"},
        {"FIVE NOTES IN THREE KEYS", "THE ROOT STILL SOUNDS FIRST", "YOU CAN PURR-FORM THIS"},
        {"TWO MORE ROOTS: A AND E", "FIVE KEYS. FELINE FOCUSED", "STILL STARTS ON THE ROOT"},
        {"ALL SEVEN ROOTS: F# AND C#", "NINE LIVES NEEDED", "THE START IS FREE NOW"},
        {"CHROMATIC NOTES IN EVERY KEY", "LEAPS TOO, LIT UP FOR YOU", "PHEW. ALMOST THERE"},
        {"BOSS LEVEL: ANY NOTE, ANY ROOT", "SIX NOTES, UP TO TWO LEAPS", "NO LIGHTS. NO ANCHOR. NO FEAR"},
    },
    {{0, 0, 0}}   /* Chord Dogtor draws its own card */
};

/* the ready screen's level name, and the notes to choose from (Copycat; index 0 is unused) */
static const char *const eo_cc_name[COPYCAT_LEVELS + 1u] = {
    "", "Do re mi, with lights", "Lights off", "Fa and sol arrive", "Same notes, no lights", "Longer tunes",
    "Thirds join in", "La arrives", "La, by ear", "Longer again", "Ti and high do", "The whole octave, by ear",
    "Longer octave tunes", "First semitones", "Semitones, by ear", "Leaps arrive", "Longer leaps", "Leap anywhere",
    "Up to two leaps", "Semitones and a leap", "Passing tones, lit", "Passing tones, by ear", "No drone",
    "No drone, longer", "Start anywhere", "Below the root", "Below, by ear", "Long and low", "Chromatic leaps",
    "The root moves", "Moving, longer", "Two more roots", "All seven roots", "Chromatic in every key",
    "Boss: anything goes"};
static const char *eo_cc_pool(uint32_t n)
{
    switch (n) {
    case 3: return "3 notes: do re mi";
    case 5: return "5 notes: do to sol";
    case 6: return "6 notes: do to la";
    case 8: return "The whole octave (8 notes)";
    case 11: return "11 notes: a fifth below to the octave";
    case 13: return "The chromatic octave (13 notes)";
    default: return "18 notes: low to high, chromatic";
    }
}

static struct {
    char msg[2][24];                     /* a short message over the header */
    uint32_t msg_until;
    uint32_t keys, btn;                  /* held at the last input */
    uint8_t state, text;                 /* the game's state, and the big word on the screen */
    uint8_t redraw;
    uint8_t redraw_cat;                  /* only the cat's picture changed (an animation frame) */
    uint8_t result;                      /* Copycat: 0 none yet, 1 the last round was right, 2 it was a miss */
    uint32_t up_until;                   /* Copycat: the level-up celebration runs until then, before the card */
    uint32_t vol_until;                  /* the volume is shown on the screen until then (after a change) */
    uint8_t ctl_page;                    /* the controls screens: 0 to 2 */
    uint8_t kb_show;                     /* Copycat, lights off: after a miss the keyboard slides in, with the answer lit */
    uint32_t kb_at;                      /* when it started to slide in */
    char say[48];                        /* what the cat says (a line under it), and until when */
    uint32_t say_until;
} ui;
static uint8_t ans[SIMON_MAX_LEN];       /* this round's melody (Copycat) or the sequence so far (Simon), as keys */
static uint32_t ans_len, ans_pos;        /* its length, and how many notes you have played right */
static uint32_t streak;                  /* Copycat: melodies right in a row */
static uint32_t eo_score;                /* Simon: the last game's score */
static uint32_t gap_until;               /* the pause before the next round */
static uint32_t eo_seed;                 /* the melodies' random state (0: not seeded yet) */
static uint8_t save_pending;             /* a new best, to be kept in the next quiet moment */
static uint8_t eo_win_pending;           /* a round is won: its sound waits for you to let go of the last key */
static uint8_t eo_levelup;               /* and this win graduates you: the GOOD JOB card comes after the sound */
static uint32_t eo_win_at, eo_win_due;   /* when it was won; when the sound may start (you let go, plus a beat) */

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static int eo_streq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void eo_say(const char *s, uint32_t ms)   /* the cat says something, for a while (Copycat's round screen) */
{
    uint32_t i;
    for (i = 0; s[i] && i < sizeof ui.say - 1u; i++)
        ui.say[i] = s[i];
    ui.say[i] = 0;
    ui.say_until = plat_ms() + ms;
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {                          /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static int eo_root_phase(void)           /* Copycat is introducing its root: nothing but the root is sounding yet */
{
    return ui.state == ST_LISTEN && seq_on && seq_root_ms && seq_pos < seq_root_ms;
}

static uint32_t eo_text(void)            /* the big word now: ROOT is the first part of Copycat's LISTEN */
{
    return eo_root_phase() ? TX_ROOT : ui.text;
}

static uint8_t dt_key_now;               /* Chord Dogtor: the right answer's key, for the lights */
static void dogtor_win_sound(void);
static uint32_t eo_level(void) { return set.level[set.game]; }
static uint32_t eo_rounds(uint32_t g)    /* melodies (Simon: sequence length) to play right to graduate the level now */
{
    return g == GAME_COPYCAT ? copycat_level(set.level[g])->rounds : g == GAME_DOGTOR ? DOGTOR_ROUNDS : simon_goal(set.level[g]);
}
static uint32_t eo_miss_cost(void)       /* a miss costs a quarter of the way: real progress, but not a reset */
{
    return eo_rounds(GAME_COPYCAT) / 4u;
}

static int32_t eo_step_pos = -1;         /* the melody stepper: the note last heard, -1 before the first */
static uint32_t eo_tries;                /* practice: which try at this melody */
static uint32_t eo_miss_run;             /* misses since the last right melody: past a few, the cat gives advice */
static uint32_t eo_say_ix, eo_tip_ix, eo_miss_ix, eo_nice_ix, eo_word_ix;
#define EO_TIP_AFTER 3u                  /* misses in a row before the cat starts giving advice */
#define EO_ASSIST_AFTER 3u               /* practice: wrong tries at one melody before the cat turns the lights on */
static const char *const eo_miss_word[7] = {"MISS", "UMM...", "WHOOPS.", "HISSS!", "WRONG!", "NYAAAHH!", "INCORRECT"};
static const char *const eo_nice_word[5] = {"NICE!", "WOW!", "SWEET!", "AMAZING!", "YUP."};
static const char *const eo_miss_say_dark[3] = {"It was THESE. Obviously.", "THESE. Not those. Sigh.",
                                                "Not even close. Kidding."};
static const char *const eo_miss_say_lit[3] = {"...really?", "The lights were ON.", "Look at the lights!"};
static const char *const eo_tips[6] = {"Not sure? Press PLAY first, then try.", "Turn SELECT: my song, your pace.",
                                       "Knob 3 slows my song. Easier, right?", "Practice mode is no shame. Knob 4.",
                                       "Be patient. Think before you act!", "Try singing the notes first. Meow."};
static const char *eo_word(uint32_t tx)  /* the big word: a miss and a win each have a few, taken in turn */
{
    if (tx == TX_MISS)
        return eo_miss_word[eo_word_ix % 7u];
    if (tx == TX_NICE)
        return eo_nice_word[eo_word_ix % 5u];
    return TX[tx];
}
static uint8_t eo_cc_root;               /* Copycat: this round's root key (the chosen one, unless the level moves it) */
static uint8_t eo_moves(void)            /* the level moves the root along the cycle of fifths */
{
    return set.game == GAME_COPYCAT && copycat_level(eo_level())->roots > 1u;
}
static uint32_t eo_croot(void)           /* the root now: before a round, on a moving level, there is none */
{
    return eo_moves() ? eo_cc_root : set.root;
}

static uint32_t eo_open(uint32_t g)      /* the highest level you may play: three above the highest completed */
{
    uint32_t m = set.top[g] + EO_UNLOCK;
    if (set.pad & 1u)                    /* debug mode: every level is open */
        return eo_levels[g];
    return m > eo_levels[g] ? eo_levels[g] : m;
}

#define SPEED_MIN 5u                     /* 25% */
#define SPEED_MAX 40u                    /* 200% */
#define SPEED_DEF 20u                    /* 100% */
static uint32_t eo_spd(uint32_t ms)      /* a time in the melody, at the chosen speed */
{
    return ms * 20u / (set.speed < SPEED_MIN || set.speed > SPEED_MAX ? SPEED_DEF : set.speed);   /* speed is percent / 5 */
}

static void eo_complete(uint32_t g)      /* ten rounds right at the current level: it counts as completed */
{
    if (set.mode)                            /* practice counts for nothing */
        return;
    if (set.level[g] > set.top[g]) {
        set.top[g] = set.level[g];
        set_dirty = 1;
    }
}


/* a screen reader that has just started listening (or asks) hears the whole screen */
static void speak(void)
{
    char t[200], n[12];
    if (ann_on() && ann_where() && ui.state == ST_LEVELUP && plat_ms() >= ui.up_until) {     /* the GOOD JOB card, in words */
        const char *const *ln = eo_up_text[set.game][eo_level()];
        uint32_t i;
        t[0] = 0;
        text_cat(t, "GOOD JOB. LEVEL ");
        int_text((int32_t)eo_level(), n);
        text_cat(t, n);
        for (i = 0; i < 3u && ln[i]; i++) {
            text_cat(t, ". ");
            text_cat(t, ln[i]);
        }
        text_cat(t, ". PLAY TO CONTINUE");
        ann_say(t, 0, ANN_NOW);
    } else if (ann_on() && ann_where()) {
        t[0] = 0;
        text_cat(t, eo_game_name[set.game]);
        text_cat(t, ". LEVEL ");
        int_text((int32_t)eo_level(), n);
        text_cat(t, n);
        if (set.game == GAME_COPYCAT) {
            note_name(KEY_NOTE0 + (int32_t)eo_croot(), n);
            text_cat(t, ". ROOT ");
            text_cat(t, n);
        }
        text_cat(t, ". ");
        text_cat(t, TX[eo_text()]);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* the three LED levels, for the keys and for the screen's keyboard alike */
static void key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    uint32_t b = seq_on ? seq_lit : ui.keys;
    if (ui.state == ST_VAN) {
        van_key_levels(bright, mid, dim);
        return;
    }
    if (ui.state == ST_WN) {
        wn_key_levels(bright, mid, dim);
        return;
    }
    if (ui.state == ST_CD) {
        cd_key_levels(bright, mid, dim);
        return;
    }
    if (ui.state == ST_BS) {
        bs_key_levels(bright, mid, dim);
        return;
    }
    if (ui.state == ST_TS) {
        ts_key_levels(bright, mid, dim);
        return;
    }
    if (ui.state == ST_TE) {
        te_key_levels(bright, mid, dim);
        return;
    }
    if (ui.state == ST_TT) {
        tt_key_levels(bright, mid, dim);
        return;
    }
    if (set.game == GAME_DOGTOR) {                  /* the answer keys: dim while you choose; the right one bright after */
        *mid = 0u;
        *dim = ui.state == ST_READY || ui.state == ST_LEVELUP ? 0u : dogtor_key_mask(eo_level());
        if (ui.state == ST_MISS || ui.state == ST_WIN)
            b = 1u << dt_key_now;
        *bright = b;
        return;
    }
    if (set.game == GAME_COPYCAT) {
        const copycat_level_t *lv = copycat_level(eo_level());
        if (eo_moves() && (ui.state == ST_READY || ui.state == ST_LEVELUP)) {
            *mid = 0u;                       /* the root moves: there is none until a round starts */
            *dim = 0u;
        } else {
            *mid = 1u << eo_croot();         /* the root, always, steady... */
            *dim = lv->hint ? copycat_pool_mask(eo_level(), eo_croot()) : 0u;
            if (eo_root_phase())
                b |= *mid;                   /* ...and bright while it is being introduced */
        }
    } else {
        *mid = 0u;                           /* Simon has no root */
        *dim = simon_pool_mask(eo_level(), SIMON_BASE);
    }
    *bright = b;                             /* a bright bit wins over the others */
}

/* the power-on movie's lights: once the music starts, a stadium wave rolls along the keys, left to right and round again,
 * a bright crest with a half-lit swell ahead of it and a dim wake behind */
#define MV_WAVE_AT 5919u                 /* the stadium wave starts on the climb's first note (0.55.271; 5720 before, for the recording) */
#define MV_WAVE_MS 42u                   /* and a key every 42 ms: the crest reaches the top key as the climb ends (7.06 s) */
#define MV_STAB1 7480u                   /* the last two chord stabs, in ms of music */
#define MV_STAB2 7800u
static uint32_t mv_wave_t0;              /* when the music began (0: not yet) */
static void movie_wave(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    uint32_t t, head, k;
    if (!mv_wave_t0 || plat_ms() < mv_wave_t0)
        return;
    t = plat_ms() - mv_wave_t0;
    if (t + MV_WAVE_AT >= MV_STAB1 && t + MV_WAVE_AT < MV_STAB1 + 220u) {      /* the two last chord stabs: every key lights */
        *bright = (1u << NKEYS) - 1u;
        return;
    }
    if (t + MV_WAVE_AT >= MV_STAB2 && t + MV_WAVE_AT < MV_STAB2 + 220u) {
        *bright = (1u << NKEYS) - 1u;
        return;
    }
    if (t + MV_WAVE_AT >= MV_STAB2 + 220u && t + MV_WAVE_AT < MV_STAB2 + 520u) {   /* and the second one rings out, dimmer */
        *mid = (1u << NKEYS) - 1u;
        return;
    }
    head = t / MV_WAVE_MS;                /* the sweep crosses the keys once, with the climb */
    if (head >= NKEYS + 4u)
        return;
    for (k = 0; k < NKEYS; k++) {
        int32_t d = (int32_t)head - (int32_t)k;      /* 0: the crest; positive: behind it */
        if (d == 0)
            *bright |= 1u << k;
        else if (d == 1 || d == -1)
            *mid |= 1u << k;
        else if (d == 2 || d == 3 || d == -2)
            *dim |= 1u << k;
    }
}

static uint32_t sim_in_preroll(void);
static void sim_dazzle_leds(uint32_t *bright, uint32_t *mid, uint32_t *dim);

static void lights(void)
{
    uint32_t bright, mid, dim, btn = ui.btn;
    key_levels(&bright, &mid, &dim);
    if (ui.state == ST_MOVIE || ui.state == ST_SELECT || ui.state == ST_SIMONE || ui.state == ST_LOOK)
        bright = mid = dim = 0u;
    if (ui.state == ST_LOOK && pp_on)
        bright = pp_lit;     /* no game yet: the keys stay dark */
    if (ui.state == ST_MOVIE)
        movie_wave(&bright, &mid, &dim);
    if (set.game == GAME_SIMON && sim_in_preroll())
        sim_dazzle_leds(&bright, &mid, &dim);
    if (set_dirty)
        btn |= 1u << B_SAVE;
    if (ui.state == ST_SELECT || ui.state == ST_SIMONE || ui.state == ST_VAN || ui.state == ST_WN || ui.state == ST_CD || ui.state == ST_TT || ui.state == ST_BS || ui.state == ST_TS || ui.state == ST_TE)
        btn |= 1u << B_PLAY;             /* steady: press it (not following the sequencer's notes) */
    else if (seq_on || (set.game == GAME_SIMON && ui.state == ST_READY))
        btn |= 1u << B_PLAY;             /* (Simone's game over: PLAY glows, she says it too) */
    plat_lights(btn, bright, (1u << NB) - 1u, dim, GLOW);   /* every button glows a little: readable in the dark */
    plat_lights_mid(0, mid);
}

static volatile uint8_t bu_held;         /* a backup is streaming the saved settings out: no save meanwhile (app_backup_hold) */
static int store_now(void)               /* the settings to flash; not while a melody is sounding (a write holds the sound) */
{
    if (bu_held)
        return -1;
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) != 0)
        return -1;
    set_dirty = 0;
    return 0;
}

static void save_button(void)
{
    if (store_now() == 0)
        app_say("SAVED", "");
    else
        app_say("SAVE", "FAILED");
}

static void eo_seed_once(void)
{
    if (!eo_seed)
        eo_seed = (plat_ms() * 2654435761u) | 1u;      /* seeded by when you first press PLAY: different every time */
}

/* the success sound is always the cat: two happy meows, high, above the top key, so they cannot be mistaken for a note of
 * the melody, which you could play. Not lit. (Simon's is one plain blip.) */
static void play_chime(void)
{
    seq_at[0] = 0;
    seq_len[0] = 320;
    seq_key[0] = (uint8_t)(eo_croot() + 19u);
    seq_vo_stage[0] = V_CATFX;
    seq_at[1] = 400;
    seq_len[1] = 520;
    seq_key[1] = (uint8_t)(eo_croot() + 24u);
    seq_vo_stage[1] = V_CATFX;
    seq_n = 2;
    seq_end = 960;
    eo_seq_start(0, 0);
}

static void play_levelup_song(void)      /* the cat's song: happy meows climbing, a long one, then a purr */
{
    static const uint16_t AT[7] = {0, 260, 520, 780, 1150, 1350, 2050};
    static const uint16_t LEN[7] = {220, 220, 220, 300, 150, 620, 1050};
    static const uint8_t UP[6] = {12, 16, 19, 24, 19, 24};
    uint32_t i;
    for (i = 0; i < 7u; i++) {
        seq_at[i] = AT[i];
        seq_len[i] = LEN[i];
        seq_key[i] = i < 6u ? (uint8_t)(eo_croot() + UP[i]) : 0u;
        seq_vo_stage[i] = i < 6u ? V_CATFX : V_PURR;
    }
    seq_n = 7;
    seq_end = 3150;
    eo_drone_set(-1, 0.0f);
    eo_seq_start(0, 0);
}

static void eo_play_blip(void)
{
    seq_at[0] = 0;
    seq_len[0] = 220;
    seq_key[0] = (uint8_t)(SIMON_BASE + 24u);
    seq_n = 1;
    seq_end = 280;
    eo_seq_start(0, 0);
}

static void eo_new_best(uint32_t score)
{
    if (set.mode)
        return;
    if (score > set.best[set.game]) {
        set.best[set.game] = (uint16_t)score;
        set_dirty = 1;
        save_pending = 1;
    }
}

/* ---- Copycat */
static int eo_assist(void)               /* practice, many wrong tries at no-lights level: the cat lights the keys */
{
    return set.mode && eo_tries > EO_ASSIST_AFTER && copycat_level(eo_level())->lit != LIT_ALL;
}

static void copycat_play(uint32_t reps)  /* the root alone, then the melody over it, `reps` times (PLAY replays it once) */
{
    const copycat_level_t *lv = copycat_level(eo_level());
    char n[8];
    uint32_t i;
    uint32_t r, pass = eo_spd(600u) * ans_len + 900u;    /* one hearing, and the pause before the next */
    if (reps < 1u || reps * ans_len > SEQ_MAX)
        reps = 1u;
    for (r = 0; r < reps; r++)
        for (i = 0; i < ans_len; i++) {
            uint32_t k = r * ans_len + i;
            seq_at[k] = (uint16_t)(ROOT_MS + pass * r + eo_spd(600u) * i);
            seq_len[k] = (uint16_t)eo_spd(450u);
            seq_key[k] = ans[i];
            seq_hl[k] = (uint8_t)eo_chromatic((int32_t)ans[i] - (int32_t)eo_croot());
        }
    seq_n = reps * ans_len;
    seq_end = ROOT_MS + pass * (reps - 1u) + eo_spd(600u) * (ans_len - 1u) + eo_spd(450u);
    eo_drone_set(KEY_NOTE0 + (int32_t)eo_croot(), 1.0f);
    eo_seq_start(ROOT_MS, eo_assist() ? LIT_ALL : lv->lit);
    ui.state = ST_LISTEN;
    ui.text = TX_LISTEN;
    ans_pos = 0;
    eo_step_pos = -1;
    note_name(KEY_NOTE0 + (int32_t)eo_croot(), n);
    app_say("ROOT", n);
}

static void copycat_round(void)
{
    int8_t off[COPYCAT_MAX_LEN];
    uint32_t i;
    eo_seed_once();
    ui.result = 0;
    eo_tries = 1;
    ui.kb_show = 0;                      /* the keyboard hides again, and the cat is quiet, as a round starts */
    ui.say[0] = 0;
    eo_cc_root = (uint8_t)copycat_pick_root(eo_level(), set.root, &eo_seed, eo_cc_root);
    ans_len = copycat_generate(eo_level(), eo_croot(), &eo_seed, off);
    for (i = 0; i < ans_len; i++)
        ans[i] = (uint8_t)((int32_t)eo_croot() + off[i]);
    copycat_play(copycat_level(eo_level())->hear);
}

static void eo_win_begin(void)           /* NICE! at once; the success sound once you let go of the last key */
{
    ui.state = ST_WIN;
    ui.text = TX_NICE;
    eo_nice_ix = (eo_nice_ix + 2u) % 5u;
    eo_word_ix = eo_nice_ix;
    eo_win_pending = 1;
    eo_win_at = plat_ms();
    eo_win_due = eo_win_at + 250u;
}

static void eo_play_gong(void)           /* Simone's success: one low gong, left to ring */
{
    seq_at[0] = 0;
    seq_len[0] = 220;                            /* (a silent note: it only keeps the round's timing) */
    seq_key[0] = (uint8_t)(SIMON_BASE - 7u);
    seq_vo_stage[0] = V_GONG;
    seq_n = 1;
    seq_end = 280;
    eo_seq_start(0, 0);
    eo_gong_note = 48;                           /* C3 */
    eo_gong_trig++;
}

static void eo_win_sound(void)
{
    eo_win_pending = 0;
    if (set.game == GAME_DOGTOR) {
        dogtor_win_sound();
    } else if (set.game == GAME_COPYCAT) {
        eo_drone_set(-1, 0.0f);              /* the root stops as the ding comes */
        play_chime();
    } else if (set.game == GAME_SIMON) {
        eo_play_gong();                      /* Simone: a low gong */
    } else {
        eo_play_blip();
    }
}

static void copycat_win(void)
{
    ui.result = 1;
    if (set.mode) {                          /* practice: nothing is counted, and nothing is saved */
        eo_miss_run = 0;
        eo_levelup = 0;
        eo_win_begin();
        return;
    }
    streak++;
    eo_miss_run = 0;
    if (streak % 3u == 0u)               /* the cat comments on a run */
        eo_say(streak % 9u == 0u ? "Are you cheating?" : streak % 6u == 0u ? "Okay. Impressive." : "Purrfect.", 3000u);
    eo_new_best(streak);
    if (set.prog[GAME_COPYCAT] < eo_rounds(GAME_COPYCAT))
        set.prog[GAME_COPYCAT]++;
    if (set.prog[GAME_COPYCAT] >= eo_rounds(GAME_COPYCAT))
        eo_complete(GAME_COPYCAT);
    set_dirty = 1;
    eo_levelup = set.prog[GAME_COPYCAT] >= eo_rounds(GAME_COPYCAT) && set.level[GAME_COPYCAT] < COPYCAT_LEVELS;
    eo_win_begin();
}

static void copycat_miss(void)           /* the right melody, over its root, lit: so you hear what it was */
{
    uint32_t i;
    ui.result = 2;
    eo_miss_run++;
    eo_say_ix++;
    eo_miss_ix = (eo_miss_ix + 3u) % 7u;
    eo_word_ix = eo_miss_ix;
    if (copycat_level(eo_level())->lit != LIT_ALL) {   /* lights off: the keyboard slides in with the answer lit */
        ui.kb_show = 1;
        ui.kb_at = plat_ms();
    }
    if (eo_miss_run >= EO_TIP_AFTER) {   /* again and again: advice, in turn */
        eo_say(eo_tips[eo_tip_ix % 6u], 6000u);
        eo_tip_ix++;
    } else if (copycat_level(eo_level())->lit != LIT_ALL) {
        eo_say(eo_miss_say_dark[eo_say_ix % 3u], 6000u);
    } else {
        eo_say(eo_miss_say_lit[eo_say_ix % 3u], 3000u);
    }
    if (set.mode) {
        eo_tries++;                          /* practice: the same melody again, from scratch */
    } else {
        streak = 0;
        if (set.prog[GAME_COPYCAT]) {        /* a miss costs a quarter of the rounds of progress toward the next level */
            set.prog[GAME_COPYCAT] = set.prog[GAME_COPYCAT] > eo_miss_cost() ? (uint8_t)(set.prog[GAME_COPYCAT] - eo_miss_cost()) : 0u;
            set_dirty = 1;
            save_pending = 1;                /* kept in the quiet, once the cat has finished */
        }
    }
    seq_at[0] = 0;                       /* the fail sound: the cat's sad yowl, high, above the keys */
    seq_len[0] = 850;
    seq_key[0] = (uint8_t)(eo_croot() + 19u);
    seq_vo_stage[0] = V_CATSAD;
    for (i = 0; i < ans_len; i++) {      /* then the right melody, so you hear what it was */
        seq_at[i + 1u] = (uint16_t)(1100u + eo_spd(600u) * i);
        seq_len[i + 1u] = (uint16_t)eo_spd(450u);
        seq_key[i + 1u] = ans[i];
    }
    seq_n = ans_len + 1u;
    seq_end = 1100u + eo_spd(600u) * (ans_len - 1u) + eo_spd(450u);
    eo_drone_set(KEY_NOTE0 + (int32_t)eo_croot(), 0.5f);
    eo_seq_start(0, 1);
    ui.state = ST_MISS;
    ui.text = TX_MISS;
}

/* ---- Simon */
static void simon_play(void);

static void simon_grow(void)             /* one more note, then the whole sequence, lit as it sounds */
{
    uint32_t prev = ans_len ? ans[ans_len - 1u] - SIMON_BASE : 255u;
    eo_seed_once();
    ans[ans_len++] = (uint8_t)(SIMON_BASE + simon_next(eo_level(), &eo_seed, prev));
    simon_play();
}

/* Simone's performance (levels 2 and up, never in practice): before her sequence a PRE-ROLL, in which she swells toward you
 * and the lights dazzle; and sometimes a LAPSE in the middle, in which she stalls, shrinks and either starts over from the top
 * or picks up where she left off. All of it is announced in her voice and none of it changes the answer. */
#define SIM_GAP 3200u                    /* how long a lapse lasts */
#define SIM_STALL 2600u                  /* how much longer she holds a note when she stalls on it */
static uint8_t sim_wishes = 3;           /* the wishes left this game: hear it again, or try the round again after a miss */
static uint8_t sim_good;                 /* rounds won in a row, without a wish or a miss */
static uint8_t sim_angry;                /* the next round is the angry one: played backwards */
static uint8_t sim_back;                 /* this round is to be played backwards (last note first) */
static uint8_t sim_angry_pre;            /* this round's pre-roll is the spirits' anger */
static uint16_t sim_seen;
static uint32_t sim_miss_t0;              /* when the wrong note was played */
static uint8_t sim_cool, sim_pre_first;   /* the tricks shown this game (a bit each); the last round had one; the pre-roll is the first one */
static uint8_t sim_hint;                 /* the next sequence is a wish: everything lit, no tricks */
static uint8_t sim_wish_peek;            /* the wish being granted is a peek in your turn (not a second try) */
static uint32_t sim_turn_t0, sim_wish_t0, sim_wish_until, sim_gap_t0, sim_typed_n;
static uint8_t sim_cameo, sim_cameo_last;   /* this pause has Meow in it; and the last one did */
static uint8_t sim_purr_on;              /* Meow's purr is sounding */
static uint8_t sim_push_snd;             /* the push's hum is on */
static uint32_t sim_pre;                 /* the pre-roll's length in ms (0: none) */
static uint32_t sim_gap_at, sim_gap_len; /* the lapse: when it starts in the sequence's ms, and how long (0: none) */
static uint8_t sim_gap_restart;          /* 1: she starts again from the top, 0: she goes on from where she was */
static uint8_t sim_gap_stall;            /* 1: no gap: she holds one note a long time, thinking */
static const char *sim_full;            /* (declared again where it is used: the whole of the line being typed) */
static uint8_t sim_say_n;                /* counts her rounds: it picks which of her lines she says, so they come round slowly */
static uint8_t sim_dark;                 /* 1: this round the older notes sound in the dark */
static uint8_t sim_distract;             /* the round just played had a trick: she is extra complimentary after it */
static uint8_t sim_twice, sim_rule, sim_rule_seen, sim_exp_n, sim_exp[SEQ_MAX], sim_mute_ix;   /* a riddle round: its rule (1..5), and the keys it takes, in order */                /* 1: this round you play each note twice (the double fortune) */
static uint8_t sim_sleepy;               /* 1: this round is sleepy: gray-blue, rippling, with a long reverb */
static uint8_t sim_crystal;              /* 1: this round is in the crystal ball: a blue screen, bubbles and the words only */
static uint32_t sim_up_t0;               /* when the level-up scene began */
static uint8_t sim_alert;                /* her line right now is one that matters: it gets the big card */
static uint32_t sim_fx_rng = 0x2545F491u;
#define SIM_NOFX 6u
#ifdef PLAT_HOST
static uint8_t sim_fx_force = 0;                    /* the simulator plays like the device: 0 chance and debuts. Tests: 1 crystal ball, 2 goes on, 3 starts over, 4 stalls (every round that can), 5 only the pre-roll, 6 none (the test runners ask for this with EO_SIM_FX=6), 7 none but Meow drops in at every pause */
#define SIM_FORCE sim_fx_force
static uint8_t sim_read_on;                         /* tests: the reading times (the long announcements and pauses) are off, unless a test says read1 */
#define SIM_READ sim_read_on
#else
#define SIM_FORCE 0u
#define SIM_READ 1u
#endif

static uint32_t sim_fx_rand(void)        /* its own little generator, so the sequence itself stays the same */
{
    sim_fx_rng ^= sim_fx_rng << 13;
    sim_fx_rng ^= sim_fx_rng >> 17;
    sim_fx_rng ^= sim_fx_rng << 5;
    return sim_fx_rng;
}

static uint8_t sim_expect(void)          /* the key you should play next: the sequence's next, or its last when it is backwards */
{
    if (sim_twice)
        return sim_exp[ans_pos];
    return sim_back ? ans[ans_len - 1u - ans_pos] : ans[ans_pos];
}

static void sim_build(void)              /* the keys a riddle round takes, from the sequence and the rule */
{
    uint32_t i, n = 0, l = ans_len;
    for (i = 0; i < l; i++) {
        if (sim_rule == 4u && i == 0u)
            continue;
        if (sim_rule == 3u && i != 0u && i != l - 1u)
            continue;
        sim_exp[n++] = ans[i];
        if (sim_rule == 1u || (sim_rule == 5u && i == l - 1u)) {
            sim_exp[n++] = ans[i];
        } else if (sim_rule == 2u && i == 1u) {
            sim_exp[n++] = ans[i];
            sim_exp[n++] = ans[i];
        }
    }
    sim_exp_n = (uint8_t)n;
}

static uint32_t sim_pick_rule(uint32_t lv, uint32_t len)   /* a rule you may meet now: the first you have not yet, else any */
{
    uint32_t r, ok = 0, k, pick = 0;
    for (r = 1; r <= 5u; r++)
        if (simon_rule_ok(r, len, lv) && !((sim_rule_seen >> r) & 1u))
            return r;
    for (r = 1; r <= 5u; r++)
        ok += simon_rule_ok(r, len, lv);
    if (!ok)
        return 0u;
    k = sim_fx_rand() % ok;
    for (r = 1; r <= 5u; r++)
        if (simon_rule_ok(r, len, lv) && k-- == 0u)
            pick = r;
    return pick;
}

static uint32_t sim_need(void)           /* how many keys this round takes: the notes, or double */
{
    return sim_twice ? sim_exp_n : ans_len;
}

static void simon_play(void)             /* the whole sequence, lit as it sounds (also what a practice miss repeats) */
{
    uint32_t i, step, len_ms, base, k = 0, lapse = 0, n = 0, lv = eo_level(), hint = sim_hint, angry = 0, lit;
    sim_hint = 0;
    if (hint) {
        (void)0;                             /* a wish: everything shown, no tricks */
    } else if (sim_angry && !set.mode && !SIM_FORCE) {
        angry = 1;                           /* the spirits are angry: this round is played backwards */
        sim_angry = 0;
        sim_back = 1;
    } else {
        sim_back = 0;
    }
    sim_angry_pre = (uint8_t)angry;
    lit = 255u;
    step = eo_spd(simon_step_ms(ans_len, lv));
    len_ms = eo_spd(simon_note_ms(simon_step_ms(ans_len, lv)));
    sim_pre = 0u;
    sim_gap_len = 0;
    sim_gap_at = 0;
    sim_gap_restart = 0;
    sim_gap_stall = 0;
    sim_crystal = 0;
    sim_sleepy = 0;
    sim_dark = 0;
    sim_mute = 0;
    if (!hint) {
        sim_twice = 0;
        sim_rule = 0;
        sim_say_n++;
    }
    sim_pre_first = 0;
    {   /* her tricks arrive one at a time: each has a debut round (a short one, forced once a game), then it joins the chance pool */
        uint32_t fx = 0, f = SIM_FORCE;
        if (!hint && !angry && !set.mode && f != SIM_NOFX && f != 7u) {
            if (f == 1u) {
                fx = ans_len >= 2u ? SIMON_FX_CRYSTAL : 0u;
            } else if (f >= 2u && f <= 4u) {
                fx = ans_len >= 3u ? SIMON_FX_LAPSE + (f - 2u) : 0u;
            } else if (f == 15u || f == 16u) {
                fx = ans_len >= 2u ? SIMON_FX_EYES : 0u;
            } else if (f >= 11u && f <= 14u) {
                fx = ans_len >= 2u ? SIMON_FX_TWICE : 0u;
            } else if (f == 10u) {
                fx = ans_len >= 2u ? SIMON_FX_DARK : 0u;
            } else if (f == 9u) {
                fx = ans_len >= 2u && ans_len <= 4u ? SIMON_FX_TWICE : 0u;
            } else if (f == 8u) {
                fx = ans_len >= 2u ? SIMON_FX_SLEEP : 0u;
            } else if (f == 5u) {
                fx = SIMON_FX_PRE;
            } else {
                fx = simon_debut(lv, ans_len);
                if (fx && ((sim_seen >> fx) & 1u))
                    fx = 0;
                else if (fx == SIMON_FX_PRE)
                    sim_pre_first = 1;
                if (!fx && !sim_cool) {          /* no trick two rounds running */
                    if (ans_len >= 2u && sim_fx_rand() % 100u < simon_crystal_pct(lv))
                        fx = SIMON_FX_CRYSTAL;
                    else if (ans_len >= 3u && sim_fx_rand() % 100u < simon_lapse_pct(lv))
                        fx = lv >= 8u ? (sim_fx_rand() % 3u == 0u ? SIMON_FX_LAPSE : sim_fx_rand() % 2u ? SIMON_FX_RESTART : SIMON_FX_STALL) : SIMON_FX_LAPSE;   /* (the stall and the restart join in the finale) */
                    else if (ans_len >= 3u && ans_len + 2u >= simon_goal(lv) && sim_fx_rand() % 100u < simon_dark_pct(lv))
                        fx = SIMON_FX_DARK;
                    else if (sim_pick_rule(lv, ans_len) && sim_fx_rand() % 100u < simon_twice_pct(lv))
                        fx = SIMON_FX_TWICE;
                    else if (ans_len >= 2u && sim_fx_rand() % 100u < simon_eyes_pct(lv))
                        fx = SIMON_FX_EYES;
                    else if (ans_len >= 2u && sim_fx_rand() % 100u < simon_sleep_pct(lv))
                        fx = SIMON_FX_SLEEP;
                    else if (sim_fx_rand() % 100u < simon_pre_pct(lv))
                        fx = SIMON_FX_PRE;
                }
                sim_cool = fx ? 1u : 0u;
                if (fx)
                    sim_seen |= (uint16_t)(1u << fx);
            }
        }
        if (fx == SIMON_FX_CRYSTAL) {
            sim_crystal = 1;                 /* the crystal ball: everything slower */
            step = step * 3u / 2u;
            len_ms = len_ms * 3u / 2u;
        } else if (fx == SIMON_FX_DARK) {
            sim_dark = 1;                    /* the lights go out: only the newest notes still light */
            lit = simon_dark_lit(lv);
        } else if (fx == SIMON_FX_EYES) {
            sim_mute = (uint8_t)(f == 16u || (f != 15u && ans_len >= 3u && sim_fx_rand() % 2u) ? 2u : 1u);
            if (ans_len < 3u)
                sim_mute = 1;                /* (one silent note needs a note before and after it) */
            sim_mute_ix = (uint8_t)(sim_mute == 2u ? 1u + sim_fx_rand() % (ans_len - 2u) : 0u);
            step = step * 4u / 3u;           /* a slower pace: a moment to recalibrate */
            len_ms = len_ms * 4u / 3u;
        } else if (fx == SIMON_FX_TWICE) {
            uint32_t rr = f == 9u ? 1u : (f >= 11u && f <= 14u) ? f - 9u : sim_pick_rule(lv, ans_len);   /* a riddle: its rule */
            if (rr) {
                sim_rule = (uint8_t)rr;
                sim_rule_seen |= (uint8_t)(1u << rr);
                sim_twice = 1;
                sim_build();
            }
        } else if (fx == SIMON_FX_SLEEP) {
            sim_sleepy = 1;                  /* sleepy: slower, dreamier */
            step = step * 3u / 2u;
            len_ms = len_ms * 3u / 2u;
        } else if (fx >= SIMON_FX_LAPSE && fx <= SIMON_FX_STALL) {   /* a lapse after note k (0-based), never the first or the last */
            k = 1u + sim_fx_rand() % (ans_len - 2u);
            lapse = 1;
            sim_gap_restart = (uint8_t)(fx == SIMON_FX_RESTART && k + 1u + ans_len <= SEQ_MAX);
            sim_gap_stall = (uint8_t)(fx == SIMON_FX_STALL);
        }
        if (fx == SIMON_FX_PRE || fx == SIMON_FX_CRYSTAL || (f >= 2u && f <= 4u && fx))
            sim_pre = SIM_READ ? simon_pre_ms(lv) : (lv <= 2u ? 1800u : 2400u);      /* (the crystal ball always has it: it is the announcement) */
        if (sim_dark || sim_mute)
            sim_pre = SIM_READ ? 6200u : 4200u;   /* two beats of words: about three seconds each, enough to read */
        if (sim_twice && !hint)
            sim_pre = SIM_READ ? 6200u : 4200u;                 /* two beats of words */
        if (sim_sleepy)
            sim_pre = SIM_READ ? 5400u : 3600u;   /* two beats of words */
        if (sim_pre_first)
            sim_pre = SIM_READ ? 4400u : 3200u;   /* the first time, time to read what it is */
    }
    if (angry) {
        sim_pre = SIM_READ ? 6200u : 4800u;
        step = step * 7u / 5u;               /* backwards is hard: a slower pace, and every key stays lit */
        len_ms = len_ms * 7u / 5u;
        lit = 255u;
    }                     /* the spirits' anger: two beats of words */
    if (!hint)
        sim_distract = (uint8_t)(sim_pre || sim_gap_len || sim_crystal || sim_sleepy || sim_dark || sim_mute || sim_twice || angry);
    base = 400u + sim_pre + (sim_mute ? 700u : 0u);   /* (use your eyes: a beat for her to shrink away before the first word) */
    for (i = 0; i < ans_len; i++) {          /* the notes before the lapse, or all of them when there is none (or a stall) */
        uint32_t at, ln = len_ms;
        if (lapse && !sim_gap_stall && i > k)
            break;
        at = base + step * i + (sim_gap_stall && i > k ? SIM_STALL : 0u);
        if (sim_gap_stall && i == k)
            ln = len_ms + SIM_STALL;         /* the held note */
        seq_at[n] = (uint16_t)at;
        seq_len[n] = (uint16_t)ln;
        seq_key[n] = (hint && sim_back) ? ans[ans_len - 1u - i] : ans[i];   /* a wish in a backwards round plays it in the order you play it */
        seq_hl[n] = (uint8_t)(i + lit >= ans_len);   /* the lights fade as the levels rise */
        seq_mute[n] = (uint8_t)(sim_mute == 1u || (sim_mute == 2u && i == sim_mute_ix));
        seq_end = at + ln;
        n++;
    }
    if (lapse && sim_gap_stall) {
        sim_gap_at = base + step * k;
        sim_gap_len = len_ms + SIM_STALL;
    } else if (lapse) {
        sim_gap_at = base + step * k + len_ms;
        sim_gap_len = SIM_GAP;
        for (i = sim_gap_restart ? 0u : k + 1u; i < ans_len; i++) {     /* then the rest, or the whole thing again */
            uint32_t at = base + step * (k + 1u) + SIM_GAP + step * (sim_gap_restart ? i : i - k - 1u);
            seq_at[n] = (uint16_t)at;
            seq_len[n] = (uint16_t)len_ms;
            seq_key[n] = ans[i];
            seq_hl[n] = (uint8_t)(i + lit >= ans_len);
            seq_mute[n] = 0;
            seq_end = at + len_ms;
            n++;
        }
    }
    seq_n = n;
    eo_drone_set(-1, 0.0f);
    eo_seq_start(0, 2);
    ui.state = ST_LISTEN;
    ui.text = TX_WATCH;
    ans_pos = 0;
    eo_step_pos = -1;
}

static uint32_t sim_in_preroll(void)     /* her pre-roll is on: the swell and the dazzle, before the sequence */
{
    return ui.state == ST_LISTEN && seq_on && sim_pre && seq_pos < sim_pre && !sim_sleepy && !sim_twice && !sim_dark && !sim_mute;
}

static void sim_dazzle_leds(uint32_t *bright, uint32_t *mid, uint32_t *dim)   /* two crests run along the keys, past each other */
{
    uint32_t t = seq_pos, span = NKEYS + 6u, a = (t / 40u) % span, b = span - 1u - a, k;
    *bright = *mid = *dim = 0u;
    for (k = 0; k < NKEYS; k++) {
        int32_t da = (int32_t)a - 3 - (int32_t)k, db = (int32_t)b - 3 - (int32_t)k;
        if (da == 0 || db == 0)
            *bright |= 1u << k;
        else if (da == 1 || da == -1 || db == 1 || db == -1)
            *mid |= 1u << k;
        else if (da == 2 || db == 2 || da == -2 || db == -2)
            *dim |= 1u << k;
    }
}

static int32_t sim_env(uint32_t t, uint32_t from, uint32_t to)   /* 0..8: eased in over 300 ms, held, eased out over the last 300 */
{
    uint32_t a, b;
    if (t < from || t >= to)
        return 0;
    a = t - from;
    b = to - t;
    return (int32_t)((a < b ? a : b) >= 300u ? 8u : (a < b ? a : b) * 8u / 300u);
}

static void simon_over(void)             /* the game ends: a new best is kept now, in the quiet */
{
    eo_new_best(eo_score);
    if (save_pending) {
        save_pending = 0;
        store_now();
    }
    ui.msg_until = 0;
    ui.state = ST_READY;
    ui.text = TX_OVER;
    sim_wish_t0 = plat_ms();
    ui.redraw = 1;
}

static void simon_win(void)
{
    if (ans_len >= SIMON_MAX_LEN) {          /* the longest sequence: the game is won */
        eo_score = ans_len;
        simon_over();
        return;
    }
    if (!set.mode && eo_level() >= SIMON_LEVELS && ++sim_good >= 2u && ans_len <= 2u) {   /* only while sequences are short: backwards is hard */
        sim_good = 0;                        /* too good: you have angered the spirits (the next round is played backwards) */
        sim_angry = 1;
    }
    if (ans_len >= simon_goal(eo_level()))
        eo_complete(GAME_SIMON);
    eo_levelup = ans_len >= simon_goal(eo_level()) && set.level[GAME_SIMON] < SIMON_LEVELS;
    if (eo_levelup) {                        /* the level's goal length graduates you: that is this game's score */
        eo_score = ans_len;
        eo_new_best(eo_score);
    }
    eo_win_begin();
}

static void simon_miss(void)             /* the key you should have played sounds and lights, then the game ends */
{
    if (set.mode) {                          /* practice: the sequence again, and try once more */
        app_say("AGAIN", "");
        simon_play();
        return;
    }
    eo_score = ans_len - 1u;
    sim_good = 0;
    sim_angry = 0;
    sim_miss_t0 = plat_ms();                 /* a falling "wah wah wah" first (the bass), then the key you should have played */
    seq_at[0] = 650;
    seq_len[0] = 700;
    seq_key[0] = sim_expect();
    seq_n = 1;
    seq_end = 1450;
    eo_drone_set(-1, 0.0f);
    eo_seq_start(0, 1);
    ui.state = ST_MISS;
    ui.text = TX_MISS;
}

static void sim_wish(void)               /* SELECT: a wish. In your turn: hear it again. After a miss: try the round again. */
{
    if (set.mode || (ui.state != ST_WISH && ui.state != ST_TURN))
        return;
    if (!sim_wishes) {
        if (ui.state == ST_TURN)
            app_say("NO WISHES", "LEFT");
        return;
    }
    sim_wishes--;
    sim_wish_peek = ui.state == ST_TURN;
    sim_good = 0;
    sim_hint = 1;                            /* the sequence again, everything lit, nothing odd */
    simon_play();
    sim_wish_until = plat_ms() + 2600u;
    ui.redraw = 1;
}

/* ---- Chord Dogtor */
static uint8_t dt_q_now;                 /* this round's chord quality */
static uint8_t dt_choice_now;            /* ... and which choice (A..D) is right */
static uint8_t dt_root_now;              /* ... and its root key */
static uint32_t dt_chord_until, dt_chord_at;   /* the chord sounds from dt_chord_at to dt_chord_until (ms); 0 = no chord scheduled */
static uint32_t dt_beep_next, dt_line_ix, dt_idle_at, dt_pressed_ix, dt_card_until;   /* a title card fills the screen until then */
static uint8_t dt_line_set, dt_line_n;   /* which dialogue (set 0..) and which line of it is on screen */
static const char *const dt_say[6][4][2] = {
    {   /* ready */
        {"Hello, I'm Dr. Diggie,", "your Chord Dogtor."}, {"Scrubbing in. Nurse,", "the chart, please."},
        {"Ignore the cat in room 2.", "He copies everything."}, {"Chart. Vitals. Scalpel.", "In that order."}},
    {   /* listening */
        {"Quiet in the O.R.", "I need to hear this."}, {"Something's off. I can", "feel it in my paws."},
        {"It's not lupus.", "It's never lupus."}, {"Run the tones. Stat.", ""}},
    {   /* your turn */
        {"What's your diagnosis,", "doctor?"}, {"Don't look at Copycat's", "chart. He copies."},
        {"Take your time.", "The patient can wait."}, {"I don't need a second", "opinion. Yours will do."}},
    {   /* right */
        {"Good catch, doctor.", "Textbook diagnosis."}, {"The patient is feeling", "much better. In tune."},
        {"Page the board:", "we have a prodigy."}, {"Note for the board: I got", "it first. Copycat meowed."}},
    {   /* wrong */
        {"Hmm. That's not what", "the chart says."}, {"A second opinion", "is needed."},
        {"Back to the lab.", "Something's a half-step off."}, {"Not quite, doctor.", "Recheck the vitals."}},
    {   /* level up, and bored */
        {"The chief wants to see you.", "Bring your stethoscope."}, {"Promoted to Attending.", "Pager's on the counter."},
        {"Doctor, we don't have", "time for rounds."}, {"Copycat is napping on", "the patient's chart."}}};
enum { DS_READY, DS_LISTEN, DS_TURN, DS_WIN, DS_MISS, DS_UP };
/* the plot: each level is an episode, a right answer is the next beat, the level-up card is the cliffhanger. A miss does not
 * move the story. (Beat 8 of the last level is the finale; for the others, the cliffhanger stands in for it.) */
static const char *const dt_story[DOGTOR_LEVELS][8][2] = {
    {{"Good catch. The patient", "is stable. For now."}, {"But the chart has a name:", "Dr. Copycat's."},
     {"Correct. Why does he know", "Copycat's cat?"}, {"Good. But the lab results", "came back... wrong."},
     {"A clean diagnosis. And a", "note taped to his coat."}, {"The note says: DON'T", "TRUST THE THIRD."},
     {"Good. But who sent", "the note?"}, {"Correct. The patient", "opens his eyes..."}},
    {{"Right. But the third", "option is no relief."}, {"Good. A shadow crosses", "the O.R. window."},
     {"Correct. The power", "flickers. Hold steady."}, {"Good. But the heart", "monitor just skipped."},
     {"Textbook. Someone moved", "the patient's chart."}, {"Right. And I found", "pawprints. Cat-sized."},
     {"Good. The blood work says", "he's not a patient."}, {"Correct. He's... the", "founder?!"}},
    {{"Good. But now there are", "four suspects."}, {"Right. The augmented one", "never resolves. Suspicious."},
     {"Correct. He was in the", "records room all night."}, {"Good. But the records", "are written in Braille."},
     {"Right. The founder had", "a twin. Named Fermata."}, {"Correct. Fermata holds", "everything. Even grudges."},
     {"Good. And somebody just", "paged me from my phone."}, {"Right. The call is coming", "from inside the clinic."}},
    {{"Good. But every room has", "a different key now."}, {"Right. The hospital is", "modulating. Hold on."},
     {"Correct. The twin left a", "map in the pharmacy."}, {"Good. The map is upside", "down. Like a seventh."},
     {"Right. X marks the spot.", "It's under my desk."}, {"Correct. A trapdoor.", "Nobody told me about it."},
     {"Good. Below: an old", "recording studio."}, {"Right. The tape is", "labelled: DIGGIE, AGE 3."}},
    {{"Good. The tape has seventh", "chords. Warm. Unresolved."}, {"Right. The voice is mine.", "But I was a puppy."},
     {"Correct. The twin took", "the second half."}, {"Good. And Copycat has", "been copying the tape."},
     {"Right. So that's why he", "meows in perfect pitch."}, {"Correct. A betrayal.", "In six-eight time."},
     {"Good. But the real twist", "is behind me."}, {"Right. Turn around.", "Slowly. Dr. Copycat?"}},
    {{"Good. Suspended. Like my", "disbelief."}, {"Right. Copycat says it", "was all a loop."},
     {"Correct. He wasn't the", "villain. He was the echo."}, {"Good. But who wrote the", "note on my coat?"},
     {"Right. It was me. From", "the future. Obviously."}, {"Correct. The founder", "retires. I get the clinic."},
     {"Good. Copycat gets the", "second chair. Meow."}, {"Right. Final diagnosis:", "the patient is just fine."}}};
static const char *const dt_cliff[DOGTOR_LEVELS - 1u][2] = {
    {"He whispers: \"Diggie?\"", "...Who is he?!"}, {"The lights go out.", "A dog barks. Not mine."},
    {"I recognize that bark.", "It's... my own."}, {"The tape says: DIGGIE,", "AGE 3. Play it."},
    {"Dr. Copycat holds the", "other half of the tape."}};
enum { DS_STORY = 6, DS_CLIFF, DS_COFFEE };
#define DT_CUPS_START 3u                 /* coffees per level: each one buys a walk through the chord's notes for this round */
#define DT_CUPS_MAX 5u
static uint8_t dt_vamp_on;               /* the ostinato's note is sounding now */
static uint8_t dt_cups, dt_cups_lv, dt_cup_spent, dt_step_n;   /* coffees left; the level they are for; spent this round; the note last heard */
static uint8_t dt_line_lv;               /* the story's level, for the line on screen */


static void dogtor_say(uint32_t set_ix, uint32_t pick, uint32_t card_ms)   /* his words; as a title card for card_ms */
{
    dt_line_set = (uint8_t)set_ix;
    dt_line_n = (uint8_t)(set_ix >= DS_STORY ? pick : pick % 4u);
    dt_line_lv = (uint8_t)eo_level();
    dt_card_until = card_ms ? plat_ms() + card_ms : 0u;
    ui.redraw = 1;
}

static void dogtor_chord(int on)         /* the chord sounds (or stops); the pedal bass stays */
{
    uint32_t i, n = 0;
    for (i = 0; i < CHORD_VOICES; i++)
        eo_chord_note[i] = -1;
    if (!on)
        return;
    for (i = 0; i < 4u && dt_q_iv[dt_q_now][i] >= 0; i++)
        eo_chord_note[n++] = KEY_NOTE0 + (int32_t)dt_root_now + dt_q_iv[dt_q_now][i];
}

static void dogtor_hear(uint32_t card)   /* the hum, then the chord over it (a title card first, for the first round) */
{
    uint32_t now = plat_ms();
    dogtor_chord(0);
    eo_drone_set(KEY_NOTE0 + (int32_t)ROOT_MIN - 12, 0.28f);   /* the machine hum: one fixed low C, very low (it is not the chord's root: this game is about the chord, not a key) */
    dt_chord_at = now + (card ? 1700u : 900u);
    dt_chord_until = dt_chord_at + 1800u;
    ui.state = ST_LISTEN;
    ui.text = TX_LISTEN;
    ans_pos = 0;
    dt_idle_at = now;
    if (card)
        dogtor_say(DS_LISTEN, dt_line_ix++, 1500u);
}

static void dogtor_round(uint32_t card)
{
    const dogtor_level_t *lv = dogtor_level(eo_level());
    eo_seed_once();
    ui.result = 0;
    eo_tries = 1;
    if (dt_cups_lv != eo_level()) {      /* a new level: a fresh pot */
        dt_cups_lv = (uint8_t)eo_level();
        dt_cups = DT_CUPS_START;
    }
    dt_cup_spent = 0;
    dt_step_n = 0;
    eo_seed = eo_seed * 1664525u + 1013904223u;
    dt_choice_now = (uint8_t)((eo_seed >> 16) % lv->n);
    dt_q_now = lv->q[dt_choice_now];
    dt_key_now = dt_answer_key[dt_choice_now];
    eo_seed = eo_seed * 1664525u + 1013904223u;
    dt_root_now = lv->moves ? (uint8_t)(ROOT_MIN + (eo_seed >> 16) % (ROOT_MAX - ROOT_MIN + 1u)) : set.root;
    ans_len = 1;
    ans[0] = dt_key_now;
    dogtor_hear(card);
}

static void dogtor_stop(void)
{
    uint32_t i;
    for (i = 0; i < CHORD_VOICES; i++)
        eo_chord_note[i] = -1;
    dt_chord_until = 0;
    dt_chord_at = 0;
    eo_drone_set(-1, 0.0f);
}

static void dogtor_step(int32_t d)       /* SELECT while you decide: the chord's notes, one at a time (the first costs a coffee) */
{
    uint32_t n = 0, ix;
    char t[12], b[8];
    int32_t k;
    while (n < 4u && dt_q_iv[dt_q_now][n] >= 0)
        n++;
    if (!dt_cup_spent) {
        if (!dt_cups) {
            app_say("NO COFFEE", "");
            return;
        }
        dt_cups--;                       /* one cup for the whole round */
        dt_cup_spent = 1;
        dt_step_n = d > 0 ? (uint8_t)(n - 1u) : 0u;   /* so the first notch lands on the root, or the top note going down */
        ui.redraw = 1;
    }
    ix = (uint32_t)(((int32_t)dt_step_n + d % (int32_t)n + (int32_t)n) % (int32_t)n);
    dt_step_n = (uint8_t)ix;
    k = (int32_t)dt_root_now + dt_q_iv[dt_q_now][ix];
    seq_on = 0;
    voice_note = -1;
    seq_lit = 0;
    eo_soft_env = 0;                     /* not through the ostinato's reverb and slow fade */
    dt_vamp_on = 0;
    seq_at[0] = 0;
    seq_len[0] = 520;
    seq_key[0] = (uint8_t)k;
    seq_vo_stage[0] = V_WARM;
    seq_n = 1;
    seq_end = 600;
    eo_seq_start(0, 0);
    t[0] = 0;
    int_text((int32_t)ix + 1, b);
    text_cat(t, b);
    text_cat(t, " OF ");
    int_text((int32_t)n, b);
    text_cat(t, b);
    app_say("NOTE", t);
}

static void dogtor_win(void)
{
    ui.result = 1;
    dogtor_chord(0);
    dt_chord_until = 0;
    dt_chord_at = 0;
    if (set.mode) {
        dogtor_say(DS_WIN, dt_line_ix++, 0u);
        eo_miss_run = 0;
        eo_levelup = 0;
        eo_win_begin();
        return;
    }
    streak++;
    eo_miss_run = 0;
    eo_new_best(streak);
    if (set.prog[GAME_DOGTOR] < eo_rounds(GAME_DOGTOR))
        set.prog[GAME_DOGTOR]++;
    dogtor_say(DS_STORY, set.prog[GAME_DOGTOR] ? set.prog[GAME_DOGTOR] - 1u : 0u, 0u);   /* the next beat of the plot */
    if (set.prog[GAME_DOGTOR] >= eo_rounds(GAME_DOGTOR))
        eo_complete(GAME_DOGTOR);
    set_dirty = 1;
    eo_levelup = set.prog[GAME_DOGTOR] >= eo_rounds(GAME_DOGTOR) && set.level[GAME_DOGTOR] < DOGTOR_LEVELS;
    eo_win_begin();
}

static void dogtor_miss(uint32_t pressed)
{
    ui.result = 2;
    dt_pressed_ix = pressed;
    eo_miss_run++;
    dogtor_say(DS_MISS, dt_line_ix++, 0u);
    if (!set.mode && eo_miss_run == 2u && dt_cups < DT_CUPS_MAX) {   /* two misses running: the dog hands you a coffee */
        dt_cups++;
        dogtor_say(DS_COFFEE, 0u, 0u);
    }
    if (set.mode) {                      /* practice: the same chord again, nothing counted */
        eo_tries++;
        dogtor_hear(0u);
        return;
    }
    streak = 0;
    if (set.prog[GAME_DOGTOR]) {
        set.prog[GAME_DOGTOR] = set.prog[GAME_DOGTOR] > eo_rounds(GAME_DOGTOR) / 4u ? (uint8_t)(set.prog[GAME_DOGTOR] - eo_rounds(GAME_DOGTOR) / 4u) : 0u;
        set_dirty = 1;
        save_pending = 1;
    }
    dogtor_chord(1);                     /* the chord again while the right answer is lit: so you hear what it was */
    dt_chord_until = plat_ms() + 1800u;
    dt_chord_at = 0;
    seq_at[0] = 0;                       /* and a whimper: three high, short whines, each sagging, the last one trailing off */
    seq_len[0] = 260;
    seq_key[0] = (uint8_t)(dt_root_now + 19u);
    seq_vo_stage[0] = V_CATSAD;
    seq_at[1] = 330;
    seq_len[1] = 240;
    seq_key[1] = (uint8_t)(dt_root_now + 18u);
    seq_vo_stage[1] = V_CATSAD;
    seq_at[2] = 640;
    seq_len[2] = 600;
    seq_key[2] = (uint8_t)(dt_root_now + 17u);
    seq_vo_stage[2] = V_CATSAD;
    seq_n = 3;
    seq_end = 1300;
    eo_seq_start(0, 0);
    ui.state = ST_MISS;
    ui.text = TX_MISS;
}

static void dogtor_win_sound(void)       /* a soft bell, then a happy howl: ding, awoooo */
{
    seq_at[0] = 0;
    seq_len[0] = 300;
    seq_key[0] = (uint8_t)(dt_root_now + 24u);
    seq_vo_stage[0] = V_PING;
    seq_at[1] = 380;
    seq_len[1] = 1150;
    seq_key[1] = (uint8_t)(dt_root_now + 12u);
    seq_vo_stage[1] = V_HOWL;
    seq_n = 2;
    seq_end = 1600;
    eo_drone_set(KEY_NOTE0 + (int32_t)ROOT_MIN - 12, 0.28f);
    eo_seq_start(0, 0);
}

static uint32_t dt_vamp_t0;
static void dogtor_vamp_tick(uint32_t now)   /* whenever the chord is not sounding: C, G, C, G, plucked, in a loop; fixed, whatever the chord */
{
    static const uint8_t OFS[4] = {0, 7, 12, 7};      /* no third, no seventh: it cannot hint at the chord's quality */
    int want = (ui.state == ST_TURN || ui.state == ST_GAP) && !seq_on && !dt_chord_until && !dt_chord_at;
    uint32_t t = now - dt_vamp_t0, slot = t / 300u;
    if (want && (t % 300u) < 160u) {
        voice_fx = V_TRI;
        voice_vel = 0.2f;
        eo_soft_env = 1;
        voice_note = KEY_NOTE0 + (int32_t)ROOT_MIN + OFS[slot & 3u];
        dt_vamp_on = 1;
    } else if (dt_vamp_on) {             /* between plucks, or when the chord, a sound or the answer takes over */
        dt_vamp_on = 0;
        if (!seq_on)
            voice_note = -1;             /* the pluck keeps its own waveform while it fades: switching voices here made a blip */
    }
    if (!want && !dt_vamp_on) {
        if (seq_on) {
            eo_soft_env = 0;             /* another sound (the bell, the howl, a chord note) is playing: no reverb, quick envelopes */
        } else if (voice_note < 0 && voice_level < 0.0004f) {
            voice_fx = 0xFFu;            /* the fade is over: the chosen voice and the quick envelopes are back */
            eo_soft_env = 0;
        }
    }
    if (!want)
        dt_vamp_t0 = now;                /* each time it comes back, it starts from the root */
}

static void dogtor_tick(uint32_t now)    /* the chord's timing, the heart monitor, the bored dog */
{
    dogtor_vamp_tick(now);
    int on = ui.state == ST_LISTEN || ui.state == ST_TURN || ui.state == ST_WIN || ui.state == ST_MISS || ui.state == ST_GAP;
    if (dt_chord_at && now >= dt_chord_at) {
        dt_chord_at = 0;
        dogtor_chord(1);
    }
    if (dt_chord_until && now >= dt_chord_until) {
        dt_chord_until = 0;
        dogtor_chord(0);
        if (ui.state == ST_LISTEN) {
            ui.state = ST_TURN;
            ui.text = TX_TURN;
            ans_pos = 0;
            dt_idle_at = now;
            app_say("YOUR TURN", "");
        }
    }
    if (on && now >= dt_beep_next) {     /* a steady beep; a little slower after a miss */
        eo_beep_trig++;
        dt_beep_next = now + (eo_miss_run ? 1500u : 1100u);
    }
    if (!on)
        dt_beep_next = now + 400u;
    if (dt_card_until && now >= dt_card_until) {    /* the title card is over */
        dt_card_until = 0;
        ui.redraw = 1;
    }
}

/* ---- both */
static void eo_enter_levelup(void)       /* ten rounds right: the next level, kept now (the sound is over: it is quiet) */
{
    char n[12];
    set.level[set.game]++;
    set.prog[set.game] = 0;
    set_dirty = 1;
    save_pending = 0;
    store_now();
    eo_levelup = 0;
    ans_len = 0;
    ans_pos = 0;
    ui.state = ST_LEVELUP;
    ui.text = TX_GOOD;
    ui.up_until = set.game == GAME_COPYCAT ? plat_ms() + EO_CELEBRATE_MS : 0u;   /* the cat celebrates first */
    sim_up_t0 = plat_ms();
    if (set.game == GAME_COPYCAT)
        play_levelup_song();
    if (set.game == GAME_SIMON && !set.mode && eo_level() >= 2u && eo_level() <= SIMON_LEVELS)
        sim_enter_up();                  /* (her level-up is a little show, like her introduction) */
    int_text((int32_t)eo_level(), n);
    app_say("LEVEL", n);
    if (set.game == GAME_DOGTOR)
        dogtor_say(DS_CLIFF, eo_level() >= 2u ? eo_level() - 2u : 0u, 3200u);   /* the cliffhanger of the episode just won */
}

static void eo_start_game(void)
{
    ans_len = 0;
    streak = 0;
    eo_levelup = 0;
    if (set.game == GAME_SIMON) {
        sim_wishes = 3;
        sim_seen = 0;
        sim_rule_seen = 0;
        sim_cool = 0;
        sim_good = 0;
        sim_angry = 0;
        sim_back = 0;
        simon_grow();
    }
    else if (set.game == GAME_DOGTOR)
        dogtor_round(1u);
    else
        copycat_round();
}

#define SIM_KX 6                         /* the left edge of the first white key */
#define SIM_KP 46                        /* the pitch of the white keys: C D E F G, 44 wide */
#define SIM_NB 18u
static struct { uint32_t t0; int16_t x; uint8_t seed, sz, w; } sim_bub[SIM_NB];   /* the bubbles your notes send up (t0 = 0: free) */
static uint8_t sim_bub_next;
static void sim_bub_spawn(uint32_t key)  /* a note you play: a few bubbles rise from the bottom of the screen, from its key */
{
    uint32_t i, n = sim_crystal ? 6u : 3u, now = plat_ms(), ix = simon_word_ix(key - SIMON_BASE);
    int32_t kx = SIM_KX + (key == 7u ? 0 : key == 9u ? 1 : key == 11u ? 2 : 4) * SIM_KP + 22;
    for (i = 0; i < n; i++) {
        uint32_t r = sim_fx_rand();
        sim_bub[sim_bub_next].t0 = now + i * 90u;
        sim_bub[sim_bub_next].x = (int16_t)(kx - 16 + (int32_t)(r % 33u));
        sim_bub[sim_bub_next].seed = (uint8_t)(r >> 8);
        sim_bub[sim_bub_next].sz = (uint8_t)(5u + ((r >> 16) % 3u) * 3u);
        sim_bub[sim_bub_next].w = (uint8_t)ix;
        sim_bub_next = (uint8_t)((sim_bub_next + 1u) % SIM_NB);
    }
}

static void judge(uint32_t key)          /* a key pressed in YOUR TURN */
{
    if (set.game == GAME_SIMON)
        sim_bub_spawn(key);
    ui.msg_until = 0;                        /* the header's YOUR TURN is over: the screen says what happened */
    if (set.game == GAME_DOGTOR) {           /* only the answer keys count; any other key is just a key */
        uint32_t i;
        for (i = 0; i < dogtor_level(eo_level())->n; i++)
            if (key == dt_answer_key[i])
                break;
        if (i >= dogtor_level(eo_level())->n)
            return;
        if (key == ans[0])
            dogtor_win();
        else
            dogtor_miss(i);
        ui.redraw = 1;
        return;
    }
    if (key != (set.game == GAME_SIMON ? sim_expect() : ans[ans_pos])) {
        if (set.game == GAME_SIMON)
            simon_miss();
        else
            copycat_miss();
        ui.redraw = 1;
        return;
    }
    ans_pos++;
    ui.redraw = 1;
    if (ans_pos >= (set.game == GAME_SIMON ? sim_need() : ans_len)) {
        if (set.game == GAME_SIMON)
            simon_win();
        else
            copycat_win();
    }
}

static void stop_game(void)              /* HOME: stops, and keeps your progress */
{
    uint32_t was = ui.state;
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    eo_drone_set(-1, 0.0f);
    dogtor_stop();
    dogtor_say(DS_READY, 0, set.game == GAME_DOGTOR ? 2200u : 0u);
    eo_win_pending = 0;
    eo_levelup = 0;
    streak = 0;
    ans_len = 0;
    ui.result = 0;
    ui.kb_show = 0;
    ui.say[0] = 0;
    ui.state = ST_READY;
    ui.text = TX_READY;
    ui.redraw = 1;
    if (was != ST_READY && set_dirty)
        store_now();
}

static void root_step(int32_t d)
{
    int32_t r = clamp((int32_t)set.root + d, (int32_t)ROOT_MIN, (int32_t)ROOT_MAX);
    char n[8];
    if (r == (int32_t)set.root)
        return;
    set.root = (uint8_t)r;
    set_dirty = 1;
    note_name(KEY_NOTE0 + r, n);
    app_say("ROOT", n);
}

static void level_step(int32_t d)
{
    int32_t l = clamp((int32_t)eo_level() + d, 1, (int32_t)eo_levels[set.game]);
    char n[12], m[24];
    if (l > (int32_t)eo_open(set.game)) {    /* locked: say what unlocks it, and stay at the highest open level */
        m[0] = 0;
        text_cat(m, "FINISH LEVEL ");
        int_text(l - (int32_t)EO_UNLOCK, n);
        text_cat(m, n);
        app_say("LOCKED", m);
        l = (int32_t)eo_open(set.game);
    }
    if (l == (int32_t)eo_level())
        return;
    set.level[set.game] = (uint8_t)l;
    set.prog[set.game] = 0;
    eo_miss_run = 0;
    set_dirty = 1;
    ans_len = 0;
    ui.text = TX_READY;
    int_text(l, n);
    app_say("LEVEL", n);
}

static void eo_voice_sync(void);
static void voice_step(int32_t d)        /* K2: the melody voice, with a short note to hear it */
{
    int32_t v = clamp((int32_t)set.voice + d, 0, (int32_t)VOICES - 1);
    if (v == (int32_t)set.voice)
        return;
    set.voice = (uint8_t)v;
    eo_voice_sync();
    set_dirty = 1;
    if (ui.state == ST_READY) {              /* a short note to hear it (not in the middle of a round) */
        seq_at[0] = 0;
        seq_len[0] = 450;
        seq_key[0] = (uint8_t)SIMON_BASE;
        seq_n = 1;
        seq_end = 550;
        eo_seq_start(0, 0);
    }
    app_say("VOICE", eo_voice_name[v]);
}

static void speed_step(int32_t d)        /* K3: how fast the melody plays back */
{
    int32_t v = clamp((int32_t)set.speed + d, (int32_t)SPEED_MIN, (int32_t)SPEED_MAX);
    char n[12];
    if (v == (int32_t)set.speed)
        return;
    set.speed = (uint8_t)v;
    set_dirty = 1;
    int_text(v * 5, n);
    text_cat(n, "%");
    app_say("SPEED", n);
}

static void mode_step(int32_t d)         /* K4: challenge, or practice (try the same melody until it is right) */
{
    uint8_t m = d > 0 ? 1u : 0u;
    if (m == set.mode)
        return;
    set.mode = m;
    set_dirty = 1;
    app_say(m ? "PRACTICE" : "CHALLENGE", "");
}

static void melody_step(int32_t d)       /* SELECT during your turn: hear the melody one note per notch, and wrap around */
{
    int32_t n = (int32_t)ans_len, p = eo_step_pos;
    char t[16], b[8];
    if (n < 1)
        return;
    p = p < 0 ? (d > 0 ? 0 : n - 1) : (p + d % n + n) % n;
    eo_step_pos = p;
    {
        uint32_t gap = (seq_on || voice_note >= 0) ? 60u : 0u;   /* a note still sounding is cut off first: no overlap */
        seq_on = 0;                      /* stop the old note before the arrays change under it */
        voice_note = -1;
        seq_lit = 0;
        seq_at[0] = (uint16_t)gap;
        seq_len[0] = (uint16_t)eo_spd(900u);
        seq_key[0] = ans[p];
        seq_hl[0] = 0;
        seq_n = 1;
        seq_end = gap + eo_spd(900u) + 40u;
    }
    eo_seq_start(0, set.game == GAME_SIMON || copycat_level(eo_level())->lit == LIT_ALL ? 1u : 0u);
    t[0] = 0;
    int_text(p + 1, b);
    text_cat(t, b);
    text_cat(t, " OF ");
    int_text(n, b);
    text_cat(t, b);
    app_say("NOTE", t);
}

static void eo_voice_sync(void)          /* the cat meows; Simone is a goldfish, so she gets a bell of her own */
{
    eo_voice = set.game == GAME_SIMON ? (uint8_t)V_BELL : set.voice;
}

static void eo_game_step(int32_t d)
{
    int32_t g = clamp((int32_t)set.game + d, 0, (int32_t)GAMES - 1);
    if (g == (int32_t)set.game)
        return;
    set.game = (uint8_t)g;
    eo_voice_sync();
    set_dirty = 1;
    ans_len = 0;
    ui.text = TX_READY;
    app_say(eo_game_name[g], "");
    if (g == GAME_DOGTOR)
        dogtor_say(DS_READY, 0, 2200u);
}

static void settings_load(void)          /* the saved settings, or the defaults when there are none or they are wrong */
{
    uint32_t g, ok;
    int32_t n;
    for (g = 0; g < sizeof set; g++)
        ((uint8_t *)&set)[g] = 0;
    n = plat_store_load(OBJ_SETTINGS, &set, sizeof set);   /* (the record from before Van is shorter: its Van fields stay zero) */
    ok = (n == (int)sizeof set || n == (int)SET_V7_SIZE || n == (int)SET_V6_SIZE || n == (int)SET_V5_SIZE || n == (int)SET_V4_SIZE || n == (int)SET_V3_SIZE || n == (int)SET_V2_SIZE || n == (int)SET_V1_SIZE || n == (int)SET_OLD_SIZE) && set.magic == SET_MAGIC &&
         set.game < GAMES && set.root >= ROOT_MIN && set.root <= ROOT_MAX;
    for (g = 0; ok && g < GAMES; g++)
        if (set.level[g] < 1u || set.level[g] > eo_levels[g] || set.prog[g] > (g == GAME_COPYCAT ? copycat_level(set.level[g])->rounds : g == GAME_DOGTOR ? DOGTOR_ROUNDS : EO_ROUNDS_UP) || set.top[g] > eo_levels[g] ||
            (set.level[g] > set.top[g] + EO_UNLOCK && !(set.pad & 1u)))
            ok = 0;
    if (set.voice >= VOICES)
        ok = 0;
    if (!ok) {
        set.magic = SET_MAGIC;
        set.game = GAME_COPYCAT;
        set.root = (uint8_t)ROOT_MIN;    /* C4 */
        for (g = 0; g < GAMES; g++) {
            set.level[g] = 1;
            set.prog[g] = 0;
            set.top[g] = 0;
            set.best[g] = 0;
        }
        set.voice = V_MEOW;
        set.speed = SPEED_DEF;
        set.mode = 0;
        set.pad = 0;
    }
    set.van_prog = 0;                    /* the steps toward the next level are not kept: every start begins a level's count again (the level itself is kept) */
    if (set.van_lvl == VAN_LEVELS && !(set.van_win & 1u))   /* a hard-mode level without the win: not a real record */
        set.van_lvl = VAN_FIXED;
    if (set.van_lvl < 1u || set.van_lvl > VAN_LEVELS || set.van_prog > VAN_ROUNDS || set.van_top > VAN_LEVELS) {   /* Van's start, or a bad record */
        set.van_lvl = 1;
        set.van_prog = 0;
        set.van_top = 0;
        set.van_seen &= 7u;
        set.van_joke = 0;
        set.van_named = 0;
        set.van_right = 0;
        set.van_played = 0;
        set.van_t0 = set.van_t1 = 0;
        set.van_hr = set.van_hp = set.van_ht0 = set.van_ht1 = set.van_win = 0;
    }
    if (set.speed < SPEED_MIN || set.speed > SPEED_MAX)
        set.speed = SPEED_DEF;
    if (set.mode > 1u)
        set.mode = 0;
    eo_voice_sync();
}

void app_init(void)                      /* boot: the settings, and a quiet start (the simulator's reboot keeps RAM) */
{
    (void)plat_cpu2_set(1);              /* the second core renders Pitch Please's band; -1 (one core) is fine: the render does it all itself */
    settings_load();
    eo_res_refresh();                    /* the art and music: in the resource region, if this FM-1 holds this build's */
    eo_tones_init();
    {
        uint32_t i;
        for (i = 0; i < SEQ_CAP; i++)
            seq_vo[i] = seq_vo_stage[i] = 0xFFu;
    }
    seq_on = 0;
    seq_lit = 0;
    seq_done = 0;
    voice_note = -1;
    eo_drone_note = -1;
    ui.ctl_page = 0;
    ui.state = ST_MOVIE;                 /* every start: the movie, then the game select (the cat introduces itself when picked) */
    mv_t0 = plat_ms();
    mv_m0 = mv_t0 + MV_MUSIC_MS;
    mv_stage = 0;
    mv_wave_t0 = 0;
    eo_cat_seen = 0;
    eo_sim_seen = 0;
    ui.text = TX_READY;
    ui.kb_show = 0;
    ui.say[0] = 0;
    ui.vol_until = 0;
    ui.keys = 0;
    ui.btn = 0;
    ans_len = 0;
    streak = 0;
    save_pending = 0;
    eo_win_pending = 0;
    eo_levelup = 0;
#ifdef PLAT_HOST
    eo_seed = 0x2545F491u;               /* the simulator's rounds are the same every run: its tests know them */
    {   /* the test runners set EO_SIM_FX=6 (her tricks off, so the recorded scripts stay exact); played by hand, it is the device's game */
        extern char *getenv(const char *);
        const char *e = getenv("EO_SIM_FX");
        sim_fx_force = e ? (uint8_t)atoi(e) : 0u;
    }
#else
    eo_seed = 0;
#endif
    if (!eo_res_ok())                    /* no art or music to show (the resource region is not written): straight to the game select */
        sel_enter();
}

/* backup and restore over USB (fm1.toml backup = true; the base's resource transfer is the restore's): the saved settings, all or
 * nothing. Writing the resource region is refused while this says "playing", and app_panic has stopped the intro music by then */
int app_backup_playing(void)
{
    uint32_t j, chord = 0;
    for (j = 0; j < CHORD_VOICES; j++)
        chord |= eo_chord_note[j] >= 0;
    return seq_on || eo_smp_run || ui.state == ST_MOVIE || voice_note >= 0 || eo_drone_note >= 0 || chord || eo_tt_on;
}
void app_backup_flush(void)              /* stopped: what is not saved yet, saved */
{
    if (set_dirty)
        store_now();
}
void app_backup_hold(int on) { bu_held = (uint8_t)on; }
void app_backup_restored(void)           /* everything from the flash again, as at power-on */
{
    app_init();
}

static void eo_debug_tap(uint32_t new_btn, uint32_t now)   /* GLO three times in a row: debug mode, every level open */
{
    static uint32_t taps, last;
    uint32_t g;
    if (!(new_btn & (1u << B_GLO)))
        return;
    taps = (taps && now - last < 900u) ? taps + 1u : 1u;
    last = now;
    if (taps < 3u)
        return;
    taps = 0;
    set.pad ^= 1u;
    if (!(set.pad & 1u)) {               /* off: back inside the real unlock, so the saved levels stay valid */
        for (g = 0; g < GAMES; g++) {
            uint32_t m = set.top[g] + EO_UNLOCK;
            if (set.level[g] > m) {
                set.level[g] = (uint8_t)m;
                set.prog[g] = 0;
            }
        }
    }
    set_dirty = 1;
    if (ui.state == ST_MOVIE || ui.state == ST_SELECT || ui.state == ST_SIMONE) {
        sel_blip((set.pad & 1u) ? 30u : 6u, V_TRI);
    } else {
        app_say("DEBUG", (set.pad & 1u) ? "ALL LEVELS OPEN" : "OFF");
    }
    ui.redraw = 1;
}

static void input(void)
{
    uint32_t keys = plat_keys() | eo_midi_keys, btn = plat_buttons(), k;
    eo_debug_tap(btn & ~ui.btn, plat_ms());
    if (ui.state == ST_MOVIE || ui.state == ST_SELECT) {   /* the movie: any key skips it; the select: PRESETS move, PLAY starts */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && ui.state == ST_SELECT && (k == EN_PRESET || k == EN_SELECT || k == EN_K1))
                sel_move(e);
        }
        if (ui.state == ST_MOVIE) {
            if (new_keys || new_btn)
                mv_end();
        } else if (new_btn & (1u << B_PLAY)) {
            sel_go();
        } else if (new_btn & (1u << B_FX)) {                 /* the hidden Pitch Live look test */
            look_enter();
        }
        ui.keys = keys;
        ui.btn = btn;
        lights();
        return;
    }
    if (ui.state == ST_LOOK) {               /* the look test: PLAY steps her face, a knob steps the glow, K1 her size, HOME goes back */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        if (pp_on) {                         /* the gameplay prototype: keys play, PLAY goes on, HOME leaves, knob 1 picks a level you have passed (or the next one) */
            for (k = 0; k < NE; k++) {
                int32_t e = plat_enc((int)k);
                if (pp_pz)                   /* (paused: a knob turned now is read and dropped, so it does not come back afterwards) */
                    continue;
                if (e && k == EN_K1)
                    pp_knob(e);
                else if (e && k == EN_K2)
                    pp_knob_bass(e);
                else if (e && k == EN_K3)
                    pp_knob_key(e);
            }
            pp_run(plat_ms(), new_keys, keys, new_btn);
            ui.keys = keys;
            ui.btn = btn;
            lights();
            return;
        }
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e) {
                if (k == EN_K2)
                    look_cnt = (uint8_t)((look_cnt + (e > 0 ? 1u : 4u)) % 5u);
                else
                    look_glow = (uint8_t)((look_glow + (e > 0 ? 1u : 3u)) & 3u);
                ui.redraw = 1;
            }
        }
        if (new_btn & (1u << B_HOME)) {
            sel_enter();
        } else if (new_btn & (1u << B_PLAY)) {
            look_face = (uint8_t)((look_face + 1u) % EO_LOOK_FACE_N);
            ui.redraw = 1;
        } else if (new_keys) {
            look_glow = (uint8_t)((look_glow + 1u) & 3u);
            ui.redraw = 1;
        }
        ui.keys = keys;
        ui.btn = btn;
        lights();
        return;
    }
    if (ui.state == ST_VAN) {                /* Van's hangout: a key goes on or answers; K1 is the level; HOME goes back to the select */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && k == EN_K1)
                van_level_step(e > 0 ? 1 : -1);
            else if (e && k == EN_K4)
                van_tenish_turn(e > 0 ? 1 : -1);
        }
        {
            uint32_t rel = ui.keys & ~keys;
            ui.keys = keys;
            ui.btn = btn;
            van_key_up(rel);
        }
        van_key(new_keys, new_btn);
        lights();
        return;
    }
    if (ui.state == ST_WN) {                 /* Wrong Note: a key answers; K1 is the level on his title; HOME goes back to the select */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && k == EN_K1)
                wn_level_step(e > 0 ? 1 : -1);
        }
        ui.keys = keys;
        ui.btn = btn;
        wn_press(new_keys, new_btn);
        lights();
        return;
    }
    if (ui.state == ST_CD) {                 /* Chord Detective: a card's key pins it; K1 is the level on his title; HOME goes back to the select */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && k == EN_K1)
                cd_level_step(e > 0 ? 1 : -1);
        }
        ui.keys = keys;
        ui.btn = btn;
        cd_press(new_keys, new_btn);
        lights();
        return;
    }
    if (ui.state == ST_TE) {                 /* Transpose Echo: a key spots him; K1 is the level on his title; HOME goes back to the select */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && k == EN_K1)
                te_level_step(e > 0 ? 1 : -1);
        }
        ui.keys = keys;
        ui.btn = btn;
        te_press(new_keys, new_btn);
        lights();
        return;
    }
    if (ui.state == ST_TS) {                 /* Tweet Sheet: a key plays the note you read; K1 is the level on their title; HOME goes back to the select */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && k == EN_K1)
                ts_level_step(e > 0 ? 1 : -1);
        }
        ui.keys = keys;
        ui.btn = btn;
        ts_press(new_keys, new_btn);
        lights();
        return;
    }
    if (ui.state == ST_BS) {                 /* Beep Sweep: any key digs; K1 is the level on his title; HOME goes back to the select */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && k == EN_K1)
                bs_level_step(e > 0 ? 1 : -1);
        }
        ui.keys = keys;
        ui.btn = btn;
        bs_press(new_keys, new_btn);
        lights();
        return;
    }
    if (ui.state == ST_TT) {                 /* Tuna Tuner: K1 to K4 tune his lines (K1 is the level on his title); PLAY locks them in; a key plays it again */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++) {
            int32_t e = plat_enc((int)k);
            if (e && k >= EN_K1 && k <= EN_K4)
                tt_knob(k - EN_K1, e);
        }
        ui.keys = keys;
        ui.btn = btn;
        tt_press(new_keys, new_btn);
        lights();
        return;
    }
    if (ui.state == ST_SIMONE) {             /* Simone's show: a key finishes the line, then goes on; HOME skips it all */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++)
            (void)plat_enc((int)k);
        if (new_btn & (1u << B_HOME))
            sim_end();
        else if (new_keys || new_btn)
            sim_key(plat_ms());
        ui.keys = keys;
        ui.btn = btn;
        lights();
        return;
    }
    if (ui.state == ST_INTRO || ui.state == ST_CONTROLS) {   /* the cat's talk: any key goes on, HOME skips to the game */
        uint32_t new_keys = keys & ~ui.keys, new_btn = btn & ~ui.btn;
        for (k = 0; k < NE; k++)
            (void)plat_enc((int)k);          /* the knobs do nothing yet, and none piles up */
        if (new_btn & (1u << B_HOME)) {
            ui.state = ST_READY;
        } else if (new_keys || new_btn) {
            if (ui.state == ST_INTRO) {
                ui.state = ST_CONTROLS;
                ui.ctl_page = 0;
            } else if (ui.ctl_page < 2u) {
                ui.ctl_page++;               /* the next of the three controls screens */
            } else {
                ui.state = ST_READY;
            }
        }
        if (ui.state == ST_READY)
            ui.text = TX_READY;
        if (new_keys || new_btn)
            ui.redraw = 1;
        ui.keys = keys;
        ui.btn = btn;
        lights();
        return;
    }
    for (k = 0; k < NKEYS; k++) {            /* the keys play, except while a sequence is being heard */
        uint32_t bit = 1u << k;
        int32_t note = KEY_NOTE0 + (int32_t)k;
        if ((keys & bit) && !(ui.keys & bit)) {
            if (!seq_on && set.game != GAME_DOGTOR) {
                voice_fx = 0xFFu;
                voice_vel = 0.8f;
                voice_note = note + (set.game == GAME_SIMON ? 12 : 0);
            }
            if (ui.state == ST_TURN && !seq_on) {
                judge(k);                    /* a miss starts the answer, which takes the voice over */
                if (ui.state != ST_TURN)
                    break;
            }
        } else if (!(keys & bit) && (ui.keys & bit) && !seq_on && voice_note == note + (set.game == GAME_SIMON ? 12 : 0) && set.game != GAME_DOGTOR) {
            voice_note = -1;
        }
    }
    for (k = 0; k < NB; k++) {               /* a button pressed */
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        if (k == B_PLAY) {
            if (ui.state == ST_READY)
                eo_start_game();
            else if (ui.state == ST_WISH)
                simon_over();                /* no wish: the game ends */
            else if (ui.state == ST_TURN && set.game == GAME_COPYCAT) {
                if (eo_assist() && !ui.kb_show) {
                    eo_say("Sssss... let me hit the lights for you.", 6000u);
                    ui.kb_show = 1;
                    ui.kb_at = plat_ms();
                }
                copycat_play(1u);            /* hear it again: you start the melody over */
            }
            else if (ui.state == ST_TURN && set.game == GAME_DOGTOR)
                dogtor_hear(0u);             /* the chord again */
            else if (ui.state == ST_LEVELUP)
                eo_start_game();             /* on from the GOOD JOB card, at the new level */
        } else if (k == B_SEL && ui.state == ST_READY) {
            ui.state = ST_CONTROLS;          /* the controls again, a screen at a time; any key goes on */
            ui.ctl_page = 0;
            ui.redraw = 1;
        } else if (k == B_HOME) {
            if (ui.state == ST_READY)
                sel_enter();             /* HOME from the ready screen: back to the game select */
            else
                stop_game();
        } else if (k == B_SAVE && !seq_on) {
            save_button();
        }
    }
    for (k = 0; k < NE; k++) {               /* every encoder is read, so none piles up */
        int32_t e = plat_enc((int)k);
        if (!e)
            continue;
        if (k == EN_K2)                      /* voice, speed and mode can change in the middle of a round */
            voice_step(e);
        else if (k == EN_K3)
            speed_step(e);
        else if (k == EN_K4)
            mode_step(e);
        else if (k == EN_SELECT && ui.state == ST_TURN && set.game == GAME_DOGTOR)
            dogtor_step(e);
        else if (k == EN_SELECT && set.game == GAME_SIMON && !set.mode && (ui.state == ST_TURN || ui.state == ST_WISH))
            sim_wish();
        else if (k == EN_SELECT && ui.state == ST_TURN)
            melody_step(e);
        else if (ui.state == ST_READY) {
            if (k == EN_PRESET)
                eo_game_step(e);
            else if (k == EN_SELECT && set.game == GAME_COPYCAT && !eo_moves())
                root_step(e);
            else if (k == EN_K1)
                level_step(e);
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1;
    ui.keys = keys;
    ui.btn = btn;
    lights();
}

void app_input_only(void) { input(); }

/* ----------------------------------------------------------------- screen --- */
static void ctext(int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* centred on the screen */
{
    cv_text((240 - text_w(f, s)) / 2, y, f, s, c);
}

static void key_cell(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t k, uint16_t off, uint32_t bright,
                     uint32_t mid, uint32_t dim)
{
    uint32_t bit = 1u << k;
    cv_rect(x, y, w, h, (bright & bit) ? C_HI : (mid & bit) ? C_AMB : (dim & bit) ? C_GRAY : off);
}

/* ------------------------------------------------------------------- the cat --- */
/* an original orange tabby with headphones (eo_cat.h, from tests/gen_cat.py). The head is a bitmap; the face is drawn
 * here so it can change. Poses: IDLE (blinks), DANCE (while the melody plays), SING (while you play), WIN, FAIL, and
 * LEVELUP (the celebration). The cat's picture is 100 x 90 pixels, drawn at three times the bitmap's size. */
#define CAT_X 0
#define CAT_Y 4                          /* in the middle band; the screen's y is 36 more */
#define CAT_W 100
#define CAT_H 90
enum { POSE_IDLE, POSE_DANCE, POSE_SING, POSE_WIN, POSE_FAIL, POSE_LEVELUP, POSE_TALK };
static int32_t cat_sc = 3, cat_mx = 8, cat_my = 12;   /* the cat's size (pixels per bitmap pixel) and the margins round it */

static uint32_t eo_pose(uint32_t now)
{
    switch (ui.state) {
    case ST_INTRO:
    case ST_CONTROLS:
        return POSE_TALK;
    case ST_LEVELUP:
        return now < ui.up_until ? POSE_LEVELUP : POSE_WIN;
    case ST_LISTEN:
        return POSE_DANCE;
    case ST_WIN:
        return POSE_WIN;
    case ST_MISS:
        return POSE_FAIL;
    case ST_GAP:
        return ui.result == 1u ? POSE_WIN : ui.result == 2u ? POSE_FAIL : POSE_IDLE;
    default:                             /* ready, your turn: it sings along with the keys you play */
        return voice_note >= 0 ? POSE_SING : POSE_IDLE;
    }
}

static uint32_t eo_frame(uint32_t now, uint32_t pose)   /* the animation's frame: changes when the picture should */
{
    switch (pose) {
    case POSE_DANCE:
        return now / 220u;
    case POSE_SING:
        return now / 110u;
    case POSE_WIN:
        return now / 130u;
    case POSE_FAIL:
        return now / 260u;
    case POSE_LEVELUP:
        return now / 110u;
    case POSE_TALK:
        return now / 170u;
    default:
        return (now % 3200u) < 160u;     /* a blink now and then */
    }
}

static uint16_t eo_cat_col(char c)
{
    switch (c) {
    case 'k': return EO_RGB(96, 48, 28);
    case 'o': return EO_RGB(246, 152, 56);
    case 'd': return EO_RGB(184, 100, 28);
    case 'c': return EO_RGB(248, 234, 214);
    case 'e': return EO_RGB(240, 176, 160);
    case 'p': return EO_RGB(238, 130, 222);
    case 'q': return EO_RGB(176, 84, 168);
    default: return EO_RGB(120, 60, 70);     /* n: the nose */
    }
}

static void cat_note(int32_t x, int32_t y, uint16_t c)   /* a music note, 10 x 12 pixels */
{
    cv_rect(x + 4, y, 2, 10, c);
    cv_rect(x + 4, y, 6, 2, c);
    cv_rect(x + 8, y + 2, 2, 3, c);
    cv_rect(x, y + 8, 6, 4, c);
}

static void cat_spark(int32_t x, int32_t y, uint16_t c)  /* a little plus, 7 x 7 */
{
    cv_rect(x + 3, y, 1, 7, c);
    cv_rect(x, y + 3, 7, 1, c);
}

static void cat_paint(int32_t ox, int32_t oy, uint32_t pose, uint32_t fr)
{
    static const int8_t SWAY_X[4] = {-3, 0, 3, 0}, SWAY_Y[4] = {0, -3, 0, -3};
    static const int8_t HOP_W[4] = {0, -6, -9, -6}, HOP_L[4] = {0, -9, -12, -9};
    const uint16_t EYE = EO_RGB(60, 30, 16), MOUTH = EO_RGB(60, 24, 24), TONGUE = EO_RGB(230, 90, 110);
    const uint16_t WHITE = EO_RGB(255, 255, 255), GOLD = EO_RGB(255, 210, 60), TEAR = EO_RGB(120, 190, 255);
    int32_t bx = ox + cat_mx, by = oy + cat_my, x, y, k, f4 = (int32_t)(fr & 3u);
#define SCL(v) ((v) * cat_sc / 3)
    int open_mouth = (fr & 1u) != 0u;
    switch (pose) {
    case POSE_DANCE:
        bx += SWAY_X[f4];
        by += SWAY_Y[f4];
        break;
    case POSE_WIN:
        by += HOP_W[f4];
        break;
    case POSE_LEVELUP:
        by += HOP_L[f4];
        break;
    case POSE_FAIL:
        by += 3;
        break;
    default:
        break;
    }
#define FP(lx, ly, lw, lh, col) cv_rect(bx + (lx) * cat_sc, by + (ly) * cat_sc, (lw) * cat_sc, (lh) * cat_sc, (col))
    for (y = 0; y < EO_CAT_H; y++)       /* the head: runs of one colour */
        for (x = 0; x < EO_CAT_W;) {
            char c = EO_CAT[y][x];
            int32_t e = x + 1;
            while (e < EO_CAT_W && EO_CAT[y][e] == c)
                e++;
            if (c != '.')
                FP(x, y, e - x, 1, eo_cat_col(c));
            x = e;
        }
    /* the eyes */
    if (pose == POSE_FAIL) {             /* shut tight, with a tear */
        FP(8, 14, 3, 1, EYE);
        FP(17, 14, 3, 1, EYE);
        FP(9, 15 + (int32_t)(fr & 1u), 1, 2, TEAR);
    } else if (pose == POSE_IDLE || pose == POSE_TALK) {
        if (pose == POSE_IDLE && fr) {   /* a blink */
            FP(9, 14, 2, 1, EYE);
            FP(18, 14, 2, 1, EYE);
        } else {
            FP(9, 13, 2, 3, EYE);
            FP(18, 13, 2, 3, EYE);
            FP(9, 13, 1, 1, WHITE);
            FP(18, 13, 1, 1, WHITE);
        }
    } else {                             /* happy: an arch over each eye */
        FP(8, 15, 1, 1, EYE);
        FP(9, 14, 2, 1, EYE);
        FP(11, 15, 1, 1, EYE);
        FP(17, 15, 1, 1, EYE);
        FP(18, 14, 2, 1, EYE);
        FP(20, 15, 1, 1, EYE);
    }
    if (pose == POSE_LEVELUP) {          /* cool shades for the celebration: black, with the glints */
        const uint16_t SH = EO_RGB(8, 8, 12);
        FP(5, 12, 19, 1, SH);            /* the frame across, and the arms to the headphones */
        FP(6, 13, 7, 3, SH);
        FP(15, 13, 7, 3, SH);
        FP(7, 16, 5, 1, SH);
        FP(16, 16, 5, 1, SH);
        FP(8, 17, 3, 1, SH);
        FP(17, 17, 3, 1, SH);
        FP(13, 13, 2, 1, SH);            /* the bridge */
        FP(7, 13, 1, 1, WHITE);          /* glints, in a checker */
        FP(9, 13, 1, 1, WHITE);
        FP(8, 14, 1, 1, WHITE);
        FP(10, 14, 1, 1, WHITE);
        FP(16, 13, 1, 1, WHITE);
        FP(18, 13, 1, 1, WHITE);
        FP(17, 14, 1, 1, WHITE);
        FP(19, 14, 1, 1, WHITE);
    }
    /* the mouth */
    if (pose == POSE_SING || pose == POSE_LEVELUP || pose == POSE_TALK || (pose == POSE_DANCE && open_mouth)) {
        if (open_mouth || pose == POSE_LEVELUP) {
            FP(12, 19, 4, 3, MOUTH);
            FP(13, 21, 2, 1, TONGUE);
        } else {
            FP(13, 19, 2, 2, MOUTH);
        }
    } else if (pose == POSE_WIN || pose == POSE_DANCE) {
        FP(11, 19, 1, 1, MOUTH);
        FP(12, 20, 1, 1, MOUTH);
        FP(13, 21, 2, 1, MOUTH);
        FP(15, 20, 1, 1, MOUTH);
        FP(16, 19, 1, 1, MOUTH);
    } else if (pose == POSE_FAIL) {
        FP(12, 21, 1, 1, MOUTH);
        FP(13, 20, 2, 1, MOUTH);
        FP(15, 21, 1, 1, MOUTH);
    } else {
        FP(12, 19, 1, 1, MOUTH);
        FP(13, 20, 2, 1, MOUTH);
        FP(15, 19, 1, 1, MOUTH);
    }
#undef FP
    /* the extras: notes float up while it dances or sings; sparkles and confetti for a win */
    if (pose == POSE_DANCE || pose == POSE_SING) {
        cat_note(ox + SCL(0), oy + SCL(36 - 6 * f4), (fr & 1u) ? EO_RGB(238, 130, 222) : EO_RGB(250, 110, 100));
        cat_note(ox + SCL(90), oy + SCL(24 + 6 * ((f4 + 2) & 3)), (fr & 1u) ? EO_RGB(250, 110, 100) : EO_RGB(238, 130, 222));
    } else if (pose == POSE_WIN || pose == POSE_LEVELUP) {
        static const int8_t SP[5][2] = {{2, 14}, {90, 10}, {4, 64}, {88, 60}, {46, 0}};
        for (k = 0; k < (pose == POSE_LEVELUP ? 5 : 4); k++)
            if (((fr + (uint32_t)k) & 1u) == 0u)
                cat_spark(ox + SCL(SP[k][0]), oy + SCL(SP[k][1]), k & 1 ? WHITE : GOLD);
        if (pose == POSE_LEVELUP) {      /* the song: notes flying out of its mouth, up and away */
            cat_note(ox + SCL(20 + 12 * (int32_t)(fr & 3u)), oy + SCL(70 - 14 * (int32_t)(fr & 3u)), EO_RGB(255, 210, 60));
            cat_note(ox + SCL(66 - 10 * (int32_t)(fr & 3u)), oy + SCL(64 - 12 * (int32_t)((fr + 2u) & 3u)), EO_RGB(238, 130, 222));
        }
        if (pose == POSE_LEVELUP)        /* confetti: little squares falling, from a fixed pattern of columns */
            for (k = 0; k < 10; k++) {
                int32_t cx = (k * 37 + 11) % 96, cy = (int32_t)((fr * 9u + (uint32_t)k * 23u) % 86u);
                static const uint16_t CF[4] = {EO_RGB(250, 110, 100), EO_RGB(120, 190, 255), EO_RGB(255, 210, 60),
                                               EO_RGB(238, 130, 222)};
                cv_rect(ox + SCL(cx), oy + SCL(cy), 3, 3, CF[k & 3]);
            }
    } else if (pose == POSE_FAIL) {      /* a little sweat drop that slides down */
        cv_rect(ox + SCL(80), oy + SCL(24 + 6 * (int32_t)(fr & 3u)), 3, 5, TEAR);
    }
}

static int eo_round_screen(void)         /* Copycat's clean round screen: the cat, YOUR TURN and the note dashes */
{
    return set.game == GAME_COPYCAT && (ui.state == ST_LISTEN || ui.state == ST_TURN || ui.state == ST_WIN ||
                                        ui.state == ST_MISS || ui.state == ST_GAP);
}
#define RCAT_X 0                         /* the round screen's cat: centred, big (4 pixels per bitmap pixel) */
#define RCAT_Y 24
#define RCAT_W 240
#define RCAT_H 122

static void draw_cat_only(uint32_t now)  /* one animation frame: only the cat's own picture is redrawn */
{
    uint32_t pose = eo_pose(now);
    if (eo_round_screen()) {
        cat_sc = 4;
        cat_mx = 64;
        cat_my = 12;
        cv_begin(RCAT_W, RCAT_H, C_BLACK);
        cat_paint(0, 0, pose, eo_frame(now, pose));
        cv_blit(RCAT_X, RCAT_Y);
        cat_sc = 3;
        cat_mx = 8;
        return;
    }
    cv_begin(CAT_W, CAT_H, C_BLACK);
    cat_paint(0, 0, pose, eo_frame(now, pose));
    cv_blit(CAT_X, 36 + CAT_Y);
}

static void rtext(int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* centred in the right column */
{
    int32_t x = 104 + (136 - text_w(f, s)) / 2;
    cv_text(x < 104 ? 104 : x, y, f, s, c);
}

/* the contour crutch: how many of the melody's notes have been heard so far this round (in LISTEN), and which one sounds */
static uint32_t eo_heard(int32_t *cur)
{
    uint32_t i, p = seq_pos, h = 0;
    *cur = -1;
    if (ui.state != ST_LISTEN || !ans_len)
        return 0u;
    for (i = 0; i < seq_n && i < SEQ_MAX; i++) {
        if (p >= seq_at[i] && i < ans_len)
            h = i + 1u;
        if (seq_on && p >= seq_at[i] && p < (uint32_t)seq_at[i] + seq_len[i])
            *cur = (int32_t)(i % ans_len);
    }
    return seq_n > ans_len && p >= seq_at[ans_len] ? ans_len : h;   /* the second hearing: all of it is there */
}

/* word-wrapped text in a column; returns the y below the last line */
static uint8_t wrap_dry;                 /* measuring only: wrap_text draws nothing */
static void plain_e(char *d, const char *s)                       /* '~' is e-acute: the font has none, so it is an e with the accent drawn */
{
    uint32_t i;
    for (i = 0; s[i] && i < 63u; i++)
        d[i] = s[i] == '~' ? 'e' : s[i];
    d[i] = 0;
}
static int32_t wrap_text(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, const char *s, uint16_t c, int32_t lh)
{
    while (*s == ' ')
        s++;
    while (*s) {
        char line[64];
        uint32_t len = 0;
        const char *p = s, *end = s;
        for (;;) {                       /* add words while the line still fits */
            const char *e = p;
            char cand[64], pl[64];
            uint32_t m = 0, k;
            while (*e && *e != ' ')
                e++;
            for (k = 0; k < len && m < 62u; k++)
                cand[m++] = line[k];
            if (len && m < 62u)
                cand[m++] = ' ';
            for (; p < e && m < 62u; p++)
                cand[m++] = *p;
            cand[m] = 0;
            plain_e(pl, cand);
            if (len && text_w(f, pl) > w)
                break;                   /* the word goes to the next line */
            for (k = 0; k <= m; k++)
                line[k] = cand[k];
            len = m;
            end = p;
            while (*end == ' ')
                end++;
            p = end;
            if (!*p)
                break;
        }
        if (!wrap_dry) {
            char pl[64], pre[64];
            uint32_t k, j;
            plain_e(pl, line);
            cv_text(x, y, f, pl, c);
            for (k = 0; line[k]; k++)
                if (line[k] == '~') {
                    int32_t ew = text_w(f, "e"), ex, ay = y + (lh > 20 ? 4 : 1);
                    for (j = 0; j < k; j++)
                        pre[j] = pl[j];
                    pre[j] = 0;
                    ex = x + text_w(f, pre) + ew / 2;
                    cv_rect(ex, ay, 2, 1, c);                /* a thin acute: two short strokes */
                    cv_rect(ex - 1, ay + 1, 2, 1, c);
                }
        }
        y += lh;
        s = end;
    }
    return y;
}

/* the first screens, on every start: the cat explains the game. Any key goes on; HOME skips to the game. */
static void intro_paint(int32_t oy, uint32_t now)
{
    int32_t y;
    cat_sc = 3;
    cat_mx = 8;
    cat_my = 12;
    cat_paint(8, 8 + oy, POSE_TALK, eo_frame(now, POSE_TALK));
    cv_text(110, 22 + oy, &FONT_M, "Oh. A human.", C_WHITE);
    y = wrap_text(110, 54 + oy, 126, &FONT_S, "I'm Meow. I have perfect pitch. You... probably don't.", C_AMB, 17);
    y = (y > 112 + oy ? y : 112 + oy) + 6;
    y = wrap_text(10, y, 220, &FONT_S, "I play a tune. You play it back. Simple.", C_WHITE, 17);
    y = wrap_text(10, y + 2, 220, &FONT_S, "Relax. I'll only judge a little.", C_WHITE, 17);
    y = wrap_text(10, y + 6, 220, &FONT_XS, "In a hurry? HOME skips my speech. Rude, but fine.", C_GRAY, 15);
    if ((now / 500u) & 1u)
        cv_text((240 - text_w(&FONT_B, "PRESS ANY KEY")) / 2, 218 + oy, &FONT_B, "PRESS ANY KEY", C_HI);
}

/* the controls, three screens, each with the cat's line and what the controls do, in its voice */
typedef struct { const char *name, *text; } eo_ctl_t;
static const char *const EO_CTL_SAY[3] = {"Pay attention. I'm only saying this once.", "Four knobs. Try to keep up.",
                                          "Almost done. Don't fall asleep."};
static const eo_ctl_t EO_CTL0[] = {
    {"PLAY", "Start the game. Hit it mid-round and I'll sing it again. Sigh."},
    {"SELECT", "Twist the knob to hear my song, one note at a time. Cheating? Nyaah, I won't tell. Before a round starts, it picks my root note. Meow."},
    {"HOME", "Run away. I won't judge. (I will.)"},
};
static const eo_ctl_t EO_CTL1[] = {
    {"KNOB 1", "Pick a level. No skipping, Bub!"},
    {"KNOB 2", "Pick a voice. Meow is best."},
    {"KNOB 3", "How fast I sing. Slow is no shame."},
    {"KNOB 4", "Pick a game mode. Practice: I'll be nice, try again till you get my song right. Challenge: mess up and I remember."},
};
static const eo_ctl_t EO_CTL2[] = {
    {"PRESETS", "Pick a game. Choose wisely. Choose Copycat."},
    {"SAVE", "Remember me. Please."},
    {"VOLUME", "Louder? Quieter? Come on, birdbrain."},
};

/* the items' height at a font (names in a column, texts beside them); draws too unless wrap_dry */
static int32_t controls_items(const eo_ctl_t *it, uint32_t n, int32_t y, const felucca_font_t *f, int32_t lh)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y2;
        if (!wrap_dry) {
            char nm[16];
            uint32_t k = 0;
            const char *p2 = it[i].name;
            while (*p2 && *p2 != '\n' && k < 15u)
                nm[k++] = *p2++;
            nm[k] = 0;
            cv_text(6, y, f, nm, C_AMB);
            if (*p2 == '\n')                 /* a name of two lines: SELECT, then KNOB */
                cv_text(6, y + lh, f, p2 + 1, C_AMB);
        }
        y2 = wrap_text(70, y, 166, f, it[i].text, C_WHITE, lh);
        y = y2 + 7;
    }
    return y;
}

static void controls_paint(int32_t oy, uint32_t now)
{
    const eo_ctl_t *it = ui.ctl_page == 0u ? EO_CTL0 : ui.ctl_page == 1u ? EO_CTL1 : EO_CTL2;
    uint32_t n = ui.ctl_page == 0u ? sizeof EO_CTL0 / sizeof EO_CTL0[0] : ui.ctl_page == 1u ? sizeof EO_CTL1 / sizeof EO_CTL1[0]
                                                                                              : sizeof EO_CTL2 / sizeof EO_CTL2[0];
    const felucca_font_t *f = &FONT_S;
    int32_t lh = 17;
    cat_sc = 2;
    cat_mx = 0;
    cat_my = 0;
    cat_paint(6, 4 + oy, POSE_TALK, eo_frame(now, POSE_TALK));
    cat_sc = 3;
    cat_mx = 8;
    cat_my = 12;
    wrap_text(70, 12 + oy, 166, &FONT_S, EO_CTL_SAY[ui.ctl_page], C_WHITE, 17);
    wrap_dry = 1;                        /* a bigger font if it fits, the smaller if not */
    if (controls_items(it, n, 0, f, lh) > 150) {
        f = &FONT_XS;
        lh = 15;
    }
    wrap_dry = 0;
    controls_items(it, n, 66 + oy, f, lh);
    if ((now / 500u) & 1u)
        cv_text((240 - text_w(&FONT_B, "PRESS ANY KEY")) / 2, 220 + oy, &FONT_B, "PRESS ANY KEY", C_HI);
}

static void draw_narration(uint32_t now)
{
    uint32_t b;
    for (b = 0; b < 2u; b++) {           /* two bands, the whole screen */
        cv_begin(240, 120, C_BLACK);
        if (ui.state == ST_INTRO)
            intro_paint(-120 * (int32_t)b, now);
        else
            controls_paint(-120 * (int32_t)b, now);
        cv_blit(0, 120 * b);
    }
}

/* the ready screen's facts, along the foot: the notes to choose from, the tune, what is new, and what is switched on */
static void cc_facts(void)
{
    char t[64], n[12];
    const copycat_level_t *lv = copycat_level(eo_level());
    t[0] = 0;
    text_cat(t, eo_cc_pool(lv->n));
    cv_text(14, 0, &FONT_XS, t, C_GRAY);
    t[0] = 0;
    text_cat(t, "Tunes are ");
    int_text((int32_t)lv->len, n);
    text_cat(t, n);
    text_cat(t, " notes long");
    cv_text(14, 14, &FONT_XS, t, C_GRAY);
    t[0] = 0;
    if (lv->intro)
        text_cat(t, "A new note in every tune");
    else if (lv->min_leaps)
        text_cat(t, lv->max_leaps > 1u ? "1 to 2 leaps in every tune" : "A leap in every tune");
    if (lv->chroma != CHROMA_NONE) {
        if (t[0])
            text_cat(t, ", ");
        text_cat(t, lv->chroma_max > 1u ? "1 to 2 chromatic notes" : "1 chromatic note");
    }
    if (!t[0])
        text_cat(t, lv->start_root ? "Tunes start on the root" : "Steps and thirds");
    cv_text(14, 28, &FONT_XS, t, C_WHITE);
    t[0] = 0;
    text_cat(t, lv->lit == LIT_ALL ? "Lights on" : lv->lit == LIT_CHROMATIC ? "Chroma lit" : "Lights off");
    text_cat(t, lv->drone ? "  -  Drone on" : "  -  Drone off");
    if (lv->contour)
        text_cat(t, "  -  Shape shown");
    else if (lv->start_root)
        text_cat(t, "  -  Starts on root");
    cv_text(14, 42, &FONT_XS, t, C_DIM);
}

/* Chord Dogtor's screen: the dog at 3x on a clinical teal, his words along the top, the answers along the bottom. Each
 * of the screen's three bands paints the whole dog at its own offset; the canvas clips. */
#define DT_TEAL EO_RGB(70, 110, 120)
#define DT_DARK EO_RGB(14, 28, 34)
#define DT_Y 12
static void vol_overlay(int32_t y, uint32_t now, uint32_t pct);
static void dog_paint(int32_t ox, int32_t oy, uint32_t pose)
{
    int32_t x, y;
    if (!eo_res_ok())                    /* the art is in the resource region: none there, none drawn */
        return;
    const char(*dg)[EO_DOG_W + 1] = EO_DOGP(pose);    /* (unpacked once for the whole picture) */
    for (y = 0; y < EO_DOG_H; y++) {
        if (oy + y * 3 > 150 || oy + y * 3 + 3 < -4)    /* not in this band: skip the row */
            continue;
        for (x = 0; x < EO_DOG_W;) {
            char c = dg[y][x];
            int32_t e = x + 1;
            while (e < EO_DOG_W && dg[y][e] == c)
                e++;
            if (c != '.')
                cv_rect(ox + x * 3, oy + y * 3, (e - x) * 3, 3, eo_dog_col(c));
            x = e;
        }
    }
}

static uint32_t dt_pose(uint32_t now)
{
    if (ui.state == ST_WIN && (eo_win_pending || (seq_on && seq_pos < 380u)))
        return DOG_LISTEN;               /* the bell first: he reacts as the howl starts */
    if (ui.state == ST_LEVELUP || (ui.state == ST_WIN) || (ui.state == ST_GAP && ui.result == 1))
        return DOG_WIN;
    if (ui.state == ST_MISS || (ui.state == ST_GAP && ui.result == 2))
        return eo_miss_run == 1u ? DOG_SHOCK : DOG_WORRY;
    if (ui.state == ST_LISTEN)
        return DOG_LISTEN;
    if (ui.state == ST_TURN)     /* alert while you decide; a long wait: furrowed, then a yawn */
        return now - dt_idle_at > 14000u ? DOG_YAWN : now - dt_idle_at > 8000u ? DOG_THINK : DOG_LISTEN;
    return DOG_IDLE;
}

static void dt_chip(int32_t x, int32_t y, uint32_t i, uint32_t sel, uint32_t ok)
{
    char k[2];
    uint16_t bg = ok ? C_AMB : DT_DARK, fg = ok ? C_BLACK : C_WHITE;
    cv_rect(x, y, 55, 30, ok ? C_AMB : sel ? C_GRAY : C_WHITE);
    cv_rect(x + 1, y + 1, 53, 28, bg);
    k[0] = (char)('A' + i);
    k[1] = 0;
    cv_text(x + 27 - text_w(&FONT_B, k) / 2, y + 1, &FONT_B, k, ok ? C_BLACK : C_AMB);
    cv_text(x + 27 - text_w(&FONT_XS, dt_q_name[dogtor_level(eo_level())->q[i]]) / 2, y + 17, &FONT_XS,
            dt_q_name[dogtor_level(eo_level())->q[i]], fg);
}

static void dt_band(int32_t band_y, uint32_t now, uint32_t pose)   /* the dog, then the words that belong to this band */
{
    int32_t bob = (int32_t)((now / 600u) & 1u) * 3;
    uint32_t i, n = dogtor_level(eo_level())->n;
    char t[40], b[12];
    dog_paint(48, DT_Y + bob - band_y, pose);
    if (band_y == 0) {                       /* the header: whose game this is */
        cv_text(6, 4, &FONT_S, "CHORD DOGTOR", C_WHITE);
        {   /* top right: a coffee cup and how many are left (steam while there are some) */
            char cb[8];
            uint16_t cc = dt_cups ? C_WHITE : C_GRAY;
            cv_rect(188, 8, 11, 10, cc);
            cv_rect(199, 10, 3, 6, cc);
            cv_rect(200, 12, 1, 2, DT_TEAL);
            cv_rect(186, 18, 15, 2, C_GRAY);
            if (dt_cups) {
                int32_t sh = (int32_t)((now / 500u) & 1u);
                cv_rect(191 + sh, 2, 1, 4, C_GRAY);
                cv_rect(195 - sh, 3, 1, 4, C_GRAY);
            }
            cb[0] = 'x';
            int_text((int32_t)dt_cups, cb + 1);
            cv_text(206, 4, &FONT_B, cb, dt_cups ? C_AMB : C_GRAY);
        }
    } else if (band_y == 36) {               /* the margins: the level, and how far to the next */
        t[0] = 0;
        text_cat(t, "LV ");
        int_text((int32_t)eo_level(), b);
        text_cat(t, b);
        cv_text(4, 60, &FONT_B, t, C_WHITE);
        t[0] = 0;
        int_text((int32_t)set.prog[GAME_DOGTOR], b);
        text_cat(t, b);
        text_cat(t, "/");
        int_text((int32_t)DOGTOR_ROUNDS, b);
        text_cat(t, b);
        cv_text(236 - text_w(&FONT_B, t), 60, &FONT_B, t, C_AMB);
        t[0] = 0;
        text_cat(t, "STREAK ");
        int_text((int32_t)streak, b);
        text_cat(t, b);
        cv_text(236 - text_w(&FONT_XS, t), 82, &FONT_XS, t, C_WHITE);
    } else {                                 /* the foot: the answers, or what to press */
        int32_t y0 = 28;
        if (ui.state == ST_READY || ui.state == ST_LEVELUP) {
            cv_rect(4, y0, 232, 30, C_WHITE);
            cv_rect(5, y0 + 1, 230, 28, DT_DARK);
            t[0] = 0;
            text_cat(t, ui.state == ST_LEVELUP ? "NEW LEVEL: " : "LEVEL ");
            int_text((int32_t)eo_level(), b);
            if (ui.state == ST_READY) {
                text_cat(t, b);
                text_cat(t, ": ");
            }
            text_cat(t, dogtor_level(eo_level())->name);
            cv_text(10, y0 + 2, &FONT_S, t, C_AMB);
            cv_text(10, y0 + 16, &FONT_XS, ui.state == ST_LEVELUP ? "PLAY CONTINUE     HOME STOP" : "PLAY START   K1 LEVEL   PRESETS GAME",
                    C_GRAY);
        } else {
            int32_t x0 = (240 - ((int32_t)n * 59 - 4)) / 2;
            for (i = 0; i < n; i++)
                dt_chip(x0 + (int32_t)i * 59, y0, i, (ui.state == ST_MISS || ui.result == 2) && i == dt_pressed_ix,
                        (ui.state == ST_WIN || ui.state == ST_MISS || ui.state == ST_GAP) && i == dt_choice_now);
        }
    }
}

static void dt_card_band(int32_t band_y)   /* a silent film's title card: black, a double frame, his words */
{
    const char *l1, *l2, *tag = "~ DR. DIGGIE ~";
    int32_t y;
    if (dt_line_set == DS_STORY) {
        uint32_t lv = dt_line_lv >= 1u && dt_line_lv <= DOGTOR_LEVELS ? dt_line_lv : 1u;
        l1 = dt_story[lv - 1u][dt_line_n & 7u][0];
        l2 = dt_story[lv - 1u][dt_line_n & 7u][1];
    } else if (dt_line_set == DS_CLIFF) {
        l1 = dt_cliff[dt_line_n % (DOGTOR_LEVELS - 1u)][0];
        l2 = dt_cliff[dt_line_n % (DOGTOR_LEVELS - 1u)][1];
        tag = "TO BE CONTINUED...";
    } else if (dt_line_set == DS_COFFEE) {
        l1 = "Rough shift, doctor.";
        l2 = "Here. Have a coffee.";
        tag = "COFFEE +1";
    } else {
        l1 = dt_say[dt_line_set][dt_line_n][0];
        l2 = dt_say[dt_line_set][dt_line_n][1];
    }
    cv_rect(6, 6 - band_y, 228, 228, C_WHITE);
    cv_rect(8, 8 - band_y, 224, 224, C_BLACK);
    cv_rect(12, 12 - band_y, 216, 216, C_GRAY);
    cv_rect(13, 13 - band_y, 214, 214, C_BLACK);
    y = 78 - band_y;
    cv_text(120 - text_w(&FONT_B, l1) / 2, y, &FONT_B, l1, C_WHITE);
    cv_text(120 - text_w(&FONT_B, l2) / 2, y + 26, &FONT_B, l2, C_WHITE);
    if (tag[0] == '~') {                     /* the plain tag also says how many coffees are left */
        char ct[40], cb[8];
        ct[0] = 0;
        text_cat(ct, tag);
        text_cat(ct, "   COFFEE x");
        int_text((int32_t)dt_cups, cb);
        text_cat(ct, cb);
        cv_text(120 - text_w(&FONT_XS, ct) / 2, 176 - band_y, &FONT_XS, ct, C_AMB);
    } else {
        cv_text(120 - text_w(&FONT_XS, tag) / 2, 176 - band_y, &FONT_XS, tag, C_AMB);
    }
}

static void draw_dogtor(uint32_t now, uint32_t pct)
{
    uint32_t pose = dt_pose(now);
    if (dt_card_until && now < dt_card_until) {
        cv_begin(240, 36, C_BLACK);
        dt_card_band(0);
        cv_blit(0, 0);
        cv_begin(240, 144, C_BLACK);
        dt_card_band(36);
        cv_blit(0, 36);
        cv_begin(240, 60, C_BLACK);
        dt_card_band(180);
        cv_blit(0, 180);
        return;
    }
    cv_begin(240, 36, DT_TEAL);
    dt_band(0, now, pose);
    cv_blit(0, 0);
    cv_begin(240, 144, DT_TEAL);
    dt_band(36, now, pose);
    cv_blit(0, 36);
    cv_begin(240, 60, DT_TEAL);
    dt_band(180, now, pose);
    vol_overlay(2, now, pct);
    cv_blit(0, 180);
}

/* Copycat's middle band: the cat on the left, the words on the right, hints along the bottom */
static void cc_band(uint32_t now)
{
    char t[48], n[12];
    uint32_t i, tx = eo_text(), pose = eo_pose(now);
    const copycat_level_t *lv = copycat_level(eo_level());
    cat_paint(CAT_X, CAT_Y, pose, eo_frame(now, pose));
    if (ui.state == ST_LEVELUP) {
        const char *const *ln = eo_up_text[GAME_COPYCAT][eo_level()];
        t[0] = 0;
        text_cat(t, "LEVEL ");
        int_text((int32_t)eo_level(), n);
        text_cat(t, n);
        if (now < ui.up_until) {         /* the celebration: flashing words, then the card */
            rtext(10, &FONT_M, "LEVEL UP!", (eo_frame(now, pose) & 1u) ? C_HI : C_AMB);
            rtext(44, &FONT_L, t, C_WHITE);
            t[0] = 0;
            text_cat(t, "OPEN: LEVELS 1 TO ");
            int_text((int32_t)eo_open(GAME_COPYCAT), n);
            text_cat(t, n);
            ctext(112, &FONT_XS, t, C_GRAY);
        } else {
            rtext(6, &FONT_M, TX[TX_GOOD], C_HI);
            rtext(36, &FONT_L, t, C_WHITE);
            rtext(68, &FONT_XS, "PRESS PLAY", C_DIM);
            rtext(82, &FONT_XS, "TO CONTINUE", C_DIM);
            for (i = 0; i < 3u && ln[i]; i++)
                ctext(98 + (int32_t)i * 15, &FONT_XS, ln[i], i ? C_GRAY : C_WHITE);
        }
        return;
    }
    if (ui.state == ST_READY) {          /* the ready screen: one thing to do, then what this level is */
        rtext(22, &FONT_M, "PRESS PLAY", C_HI);
        rtext(44, &FONT_M, "TO START.", C_HI);
        rtext(68, &FONT_S, "Meow.", C_WHITE);
        t[0] = 0;
        if (set.mode)
            text_cat(t, "PRACTICE");
        if (set.speed != SPEED_DEF) {
            if (t[0])
                text_cat(t, "  ");
            int_text((int32_t)set.speed * 5, n);
            text_cat(t, n);
            text_cat(t, "%");
        }
        rtext(84, &FONT_XS, t, C_DIM);
        ctext(98, &FONT_XS, "Press SEL to see controls again", C_DIM);
        cv_rect(14, 114, 212, 1, C_LINE);
        cv_text(14, 120, &FONT_B, eo_cc_name[eo_level() < COPYCAT_LEVELS ? eo_level() : COPYCAT_LEVELS], C_HI);
        return;
    }
    t[0] = 0;
    text_cat(t, "COPYCAT   LEVEL ");
    int_text((int32_t)eo_level(), n);
    text_cat(t, n);
    rtext(2, &FONT_XS, t, C_GRAY);
    t[0] = 0;
    text_cat(t, lv->lit == LIT_ALL ? "LIGHTS ON" : lv->lit == LIT_CHROMATIC ? "CHROMATIC LIT" : "NO LIGHTS");
    if (set.speed != SPEED_DEF) {
        text_cat(t, "  ");
        int_text((int32_t)set.speed * 5, n);
        text_cat(t, n);
        text_cat(t, "%");
    }
    rtext(17, &FONT_XS, t, C_GRAY);
    rtext(33, &FONT_M, TX[tx], (tx == TX_ROOT || tx == TX_LISTEN || tx == TX_NICE) ? C_HI : C_WHITE);
    if (ans_len && ui.state != ST_READY && lv->contour) {   /* the melody's shape, rising out of the cat's mouth */
        int32_t pitch = 136 / (int32_t)ans_len > 24 ? 24 : 136 / (int32_t)ans_len, cur;
        int32_t x = 104, lo = 127, hi = 0;
        uint32_t heard = eo_heard(&cur), all = ui.state != ST_LISTEN;
        for (i = 0; i < ans_len; i++) {
            lo = ans[i] < lo ? ans[i] : lo;
            hi = ans[i] > hi ? ans[i] : hi;
        }
        for (i = 0; i < ans_len; i++) {
            int32_t y = hi > lo ? 66 - (ans[i] - lo) * 12 / (hi - lo) : 60;
            uint16_t c = C_LINE;
            if (!all && i >= heard)
                continue;                /* not heard yet: the notes come out one at a time */
            if ((int32_t)i == cur)
                c = C_AMB;
            else if ((ui.state == ST_TURN || ui.state == ST_WIN) && i < ans_pos)
                c = C_HI;
            else if (all)
                c = C_GRAY;
            else
                c = C_WHITE;
            cv_rect(x + (int32_t)i * pitch, y, pitch - 6, 5, c);
            if (i && (all || i < heard)) {   /* a line from the last note, so it reads as a shape */
                int32_t py = hi > lo ? 66 - (ans[i - 1u] - lo) * 12 / (hi - lo) : 60;
                cv_rect(x + (int32_t)i * pitch - 6, (py < y ? py : y) + 2, 6, 1, C_LINE);
            }
        }
    } else if (ans_len && ui.state != ST_READY) {   /* one box per note: filled as you play them right */
        int32_t pitch = 136 / (int32_t)ans_len > 18 ? 18 : 136 / (int32_t)ans_len, w = (int32_t)ans_len * pitch - 4;
        int32_t x = 104 + (136 - w) / 2;
        for (i = 0; i < ans_len; i++)
            cv_rect(x + (int32_t)i * pitch, 62, pitch - 4, 10,
                    (ui.state == ST_TURN || ui.state == ST_WIN) && i < ans_pos ? C_HI : C_LINE);
    }
    t[0] = 0;
    if (set.mode) {                      /* practice: which try at this melody */
        text_cat(t, "PRACTICE  TRY ");
        int_text((int32_t)eo_tries, n);
        text_cat(t, n);
    } else {
        text_cat(t, "STREAK ");
        int_text((int32_t)streak, n);
        text_cat(t, n);
        text_cat(t, "   BEST ");
        int_text(set.best[GAME_COPYCAT], n);
        text_cat(t, n);
    }
    rtext(76, &FONT_S, t, C_AMB);
    t[0] = 0;                            /* the root, and the way to the next level */
    if (eo_moves()) {
        text_cat(t, "ROOT MOVES   ");
    } else {
        note_name(KEY_NOTE0 + (int32_t)set.root, n);
        text_cat(t, "ROOT ");
        text_cat(t, n);
        text_cat(t, "   ");
    }
    if (set.mode) {
        text_cat(t, "NOTHING COUNTS");
    } else if (eo_level() >= COPYCAT_LEVELS) {
        text_cat(t, "TOP LEVEL");
    } else {
        text_cat(t, "LEVEL UP ");
        int_text(set.prog[GAME_COPYCAT], n);
        text_cat(t, n);
        text_cat(t, "/");
        int_text((int32_t)eo_rounds(GAME_COPYCAT), n);
        text_cat(t, n);
    }
    ctext(98, &FONT_XS, t, C_DIM);
    if (ui.state == ST_TURN) {
        ctext(113, &FONT_XS, "PLAY AGAIN  SELECT STEP  HOME STOP", C_DIM);
    } else {
        ctext(113, &FONT_XS, "HOME STOP", C_DIM);
    }
}


static void vol_overlay(int32_t y, uint32_t now, uint32_t pct)   /* the volume, for a moment after it changes */
{
    char t[12];
    if (now >= ui.vol_until)
        return;
    cv_text(178, y, &FONT_XS, "VOL", C_GRAY);
    int_text((int32_t)pct, t);
    text_cat(t, "%");
    cv_text(204, y, &FONT_XS, t, C_HI);
}

static void keyboard_paint(uint32_t bright, uint32_t mid, uint32_t dim)   /* the keys, black above white, in LED levels */
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
    static const uint8_t AT[11] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};   /* the white key each black key follows */
    uint32_t i;
    for (i = 0; i < 16u; i++)
        key_cell(4 + (int32_t)i * 14, 14, 13, 14, WK[i], C_LINE, bright, mid, dim);
    for (i = 0; i < 11u; i++)
        key_cell(4 + (int32_t)AT[i] * 14 + 8, 0, 11, 12, BK[i], C_LINE, bright, mid, dim);
}

/* Copycat during a round: the mode and level, the cat (the main thing), what it says, YOUR TURN with the note dashes,
 * and the streak. The root and the way to the next level show only in the pause between rounds; the keyboard only
 * slides in after a miss with the lights off, with the answer lit. */
static void draw_round(uint32_t now, uint32_t pct)
{
    char t[48], n[12];
    uint32_t i, tx = eo_text(), bright, mid, dim;
    const copycat_level_t *lv = copycat_level(eo_level());
    int32_t kh = 0, lh;
    key_levels(&bright, &mid, &dim);
    cv_begin(240, 24, C_BLACK);          /* the mode and level, or a message for a moment (voice, speed, mode changed) */
    if (now < ui.msg_until && !eo_streq(ui.msg[0], "YOUR TURN") && !eo_streq(ui.msg[0], "LISTEN") &&
        !eo_streq(ui.msg[0], "ROOT") && !eo_streq(ui.msg[0], "LEVEL") && !eo_streq(ui.msg[0], "AGAIN")) {
        int32_t x = cv_text(10, 4, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 4, &FONT_B, ui.msg[1], C_HI);
    } else {
        t[0] = 0;
        text_cat(t, set.mode ? "PRACTICE" : "CHALLENGE");
        text_cat(t, "   LEVEL ");
        int_text((int32_t)eo_level(), n);
        text_cat(t, n);
        text_cat(t, lv->lit == LIT_ALL ? "   LIGHTS ON" : lv->lit == LIT_CHROMATIC ? "   CHROMATIC LIT" : "   NO LIGHTS");
        if (set.speed != SPEED_DEF) {
            text_cat(t, "   ");
            int_text((int32_t)set.speed * 5, n);
            text_cat(t, n);
            text_cat(t, "%");
        }
        ctext(5, &FONT_XS, t, C_GRAY);
    }
    cv_blit(0, 0);
    draw_cat_only(now);
    if (ui.kb_show) {                    /* the keyboard slides up from the bottom edge */
        uint32_t el = now - ui.kb_at;
        kh = el >= 300u ? 30 : (int32_t)(el * 30u / 300u);
    }
    lh = 94 - kh;
    cv_begin(240, (uint32_t)(lh > 1 ? lh : 1), C_BLACK);
    if (ui.say[0] && now < ui.say_until)     /* the cat speaks */
        ctext(text_w(&FONT_S, ui.say) <= 236 ? 2 : 4, text_w(&FONT_S, ui.say) <= 236 ? &FONT_S : &FONT_XS, ui.say, C_WHITE);
    ctext(20, &FONT_M, eo_word(tx), (tx == TX_ROOT || tx == TX_LISTEN || tx == TX_NICE) ? C_HI : C_WHITE);
    if (ans_len) {
        if (lv->contour) {               /* the melody's shape: each note a dash, high or low, appearing as it is heard */
            int32_t pitch = 224 / (int32_t)ans_len > 26 ? 26 : 224 / (int32_t)ans_len, cur;
            int32_t x0 = (240 - (int32_t)ans_len * pitch) / 2, lo = 127, hi = 0;
            uint32_t heard = eo_heard(&cur), all = ui.state != ST_LISTEN;
            for (i = 0; i < ans_len; i++) {
                lo = ans[i] < lo ? ans[i] : lo;
                hi = ans[i] > hi ? ans[i] : hi;
            }
            for (i = 0; i < ans_len; i++) {
                int32_t y = hi > lo ? 58 - (ans[i] - lo) * 12 / (hi - lo) : 52;
                uint16_t c;
                if (!all && i >= heard)
                    continue;
                if ((int32_t)i == cur)
                    c = C_AMB;
                else if ((ui.state == ST_TURN || ui.state == ST_WIN) && i < ans_pos)
                    c = C_HI;
                else
                    c = all ? C_GRAY : C_WHITE;
                cv_rect(x0 + (int32_t)i * pitch, y, pitch - 8, 5, c);
                if (i && (all || i < heard)) {
                    int32_t py = hi > lo ? 58 - (ans[i - 1u] - lo) * 12 / (hi - lo) : 52;
                    cv_rect(x0 + (int32_t)i * pitch - 8, (py < y ? py : y) + 2, 8, 1, C_LINE);
                }
            }
        } else {                         /* one box per note: filled as you play them right */
            int32_t pitch = 224 / (int32_t)ans_len > 20 ? 20 : 224 / (int32_t)ans_len, w = (int32_t)ans_len * pitch - 4;
            int32_t x = (240 - w) / 2;
            for (i = 0; i < ans_len; i++)
                cv_rect(x + (int32_t)i * pitch, 50, pitch - 4, 10,
                        (ui.state == ST_TURN || ui.state == ST_WIN) && i < ans_pos ? C_HI : C_LINE);
        }
    }
    t[0] = 0;
    if (set.mode) {
        text_cat(t, "PRACTICE   TRY ");
        int_text((int32_t)eo_tries, n);
        text_cat(t, n);
    } else {
        text_cat(t, "STREAK ");
        int_text((int32_t)streak, n);
        text_cat(t, n);
        text_cat(t, "    BEST ");
        int_text(set.best[GAME_COPYCAT], n);
        text_cat(t, n);
    }
    ctext(64, &FONT_S, t, C_AMB);
    if (ui.state == ST_GAP) {            /* in the pause between rounds: the root, and the way to the next level */
        t[0] = 0;
        if (eo_moves()) {
            text_cat(t, "ROOT MOVES");
        } else {
            note_name(KEY_NOTE0 + (int32_t)set.root, n);
            text_cat(t, "ROOT ");
            text_cat(t, n);
        }
        text_cat(t, "      ");
        if (set.mode) {
            text_cat(t, "NOTHING COUNTS");
        } else if (eo_level() >= COPYCAT_LEVELS) {
            text_cat(t, "TOP LEVEL");
        } else {
            text_cat(t, "LEVEL UP ");
            int_text(set.prog[GAME_COPYCAT], n);
            text_cat(t, n);
            text_cat(t, "/");
            int_text((int32_t)eo_rounds(GAME_COPYCAT), n);
            text_cat(t, n);
        }
        ctext(79, &FONT_XS, t, C_GRAY);
    }
    vol_overlay(79, now, pct);
    cv_blit(0, 146);
    if (kh > 0) {
        cv_begin(240, (uint32_t)kh, C_BLACK);
        keyboard_paint(bright, mid, dim);
        cv_blit(0, 240 - (uint32_t)kh);
    }
}


/* ------------------------------------------------- the power-on movie and the game select --- */
/* Power on: ASilagy presents, the title (sound effects only), then the intro music over a montage of the cast, cut to
 * the music's hits, and the title again, waiting for a key. Any key skips to the game select. The picture is drawn in
 * the three bands from one scene function in screen coordinates (mv_oy is the band's top). The cast is placeholders
 * (coloured blobs) except the cat and the dog, until their art arrives. */
typedef struct { const char *game, *cap, *quip; uint8_t r, g, b; } eo_char_t;
static const eo_char_t eo_chars[12] = {      /* in the order of the montage */
    {"COPYCAT", "THE CRITIC", "He will grade your ears.", 246, 152, 56},
    {"CHORD DOGTOR", "THE CLERIC", "Please be okay. Please.", 70, 130, 140},
    {"SIMONE SAYS", "THE CLAIRVOYANT", "Saw this coming. Forgot why.", 255, 180, 50},
    {"PITCH PLEASE", "THE LISTENER", "...", 150, 150, 165},
    {"NAME THAT INTERVAL", "THE SURVEYOR", "Here for the snacks.", 110, 200, 90},
    {"CHORD DETECTIVE", "THE INQUISITOR", "Big Major is watching.", 120, 110, 120},
    {"BEEP SWEEP", "THE SEEKER", "Everything is energy.", 240, 110, 70},
    {"TUNA TUNER", "THE HEAVY", "Sorry, little guy.", 140, 90, 50},
    {"WRONG NOTE", "THE NPC", "Note four was wrong.", 185, 175, 155},
    {"TWEET SHEET", "THE ENSEMBLE", "Woof.", 90, 160, 230},
    {"TRANSPOSE ECHO", "THE G.O.A.T.", "Hydrate!", 235, 235, 225},
    {"SCALE RACER", "THE SWIFT", "Gotta go gotta go.", 220, 70, 70},
};
static const uint16_t MV_B[13] = {0, 820, 1650, 2070, 2380, 2800, 3310, 3730, 3940, 4560, 4980, 5390, 5600};   /* the music's hits */
static int32_t mv_oy, mv_h;
#define SEL_VAN 100                      /* a select slot that is not one of the three games: Van's hangout */
#define SEL_PITCH 101                    /* Pitch Please: in development, its own state */
#define SEL_WN 102                       /* Wrong Note (the hedgehog): its own state */
#define SEL_CD 103                       /* Chord Detective (the raccoon): its own state */
#define SEL_TT 104                       /* Tuna Tuner (the bear): its own state */
#define SEL_BS 105                       /* Beep Sweep (the crab): its own state */
#define SEL_TS 106                       /* Tweet Sheet (the birds): its own state */
#define SEL_TE 107                       /* Transpose Echo (the goat): its own state */
#define SEL_N 11u                         /* the select's pages */
static const int8_t sel_game[SEL_N] = {GAME_COPYCAT, GAME_DOGTOR, GAME_SIMON, SEL_VAN, SEL_PITCH, SEL_WN, SEL_CD, SEL_TT, SEL_BS, SEL_TS, SEL_TE};
static const uint8_t sel_ch[SEL_N] = {0, 1, 2, 4, 3, 8, 5, 7, 6, 9, 10};     /* the slot's character (eo_chars is in the montage's order) */

static void mrect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { cv_rect(x, y - mv_oy, w, h, c); }
static void mtext(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x, y - mv_oy, f, s, c); }
static void mctext(int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* centered; '~' is e-acute */
{
    char pl[64], pre[64];
    uint32_t k, j;
    int32_t x0;
    plain_e(pl, s);
    x0 = (240 - text_w(f, pl)) / 2;
    mtext(x0, y, f, pl, c);
    for (k = 0; s[k] && k < 63u; k++)
        if (s[k] == '~') {
            int32_t ew = text_w(f, "e"), ex;
            for (j = 0; j < k; j++)
                pre[j] = pl[j];
            pre[j] = 0;
            ex = x0 + text_w(f, pre) + ew / 2;
            mrect(ex, y + 1, 2, 1, c);
            mrect(ex - 1, y + 2, 2, 1, c);
        }
}

static uint32_t eo_strlen(const char *s)               /* (the firmware has no libc) */
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}

static void mgame(int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* a game's name, centred; the font has no e-acute, so SIMONE gets a drawn accent */
{
    int32_t x = (240 - text_w(f, s)) / 2;
    mtext(x, y, f, s, c);
    if (s[0] == 'S' && s[1] == 'I' && s[2] == 'M' && s[3] == 'O' && s[4] == 'N' && s[5] == 'E') {
        int32_t ex = x + text_w(f, "SIMON"), ew = text_w(f, "E");
        mrect(ex + ew / 2, y - 1, 3, 2, c);
        mrect(ex + ew / 2 - 2, y + 1, 3, 2, c);
    }
}

static uint16_t mv_scale(uint16_t c, uint32_t n)         /* a colour at n/8 of its brightness */
{
    uint32_t r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    return (uint16_t)(((r * n / 8u) << 11) | ((g * n / 8u) << 5) | (b * n / 8u));
}

static void mdisc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t y = cy + dy - mv_oy, dx;
        if (y < 0 || y >= mv_h)
            continue;
        dx = (int32_t)fm_sqrtf((float)(r * r - dy * dy));
        cv_rect(cx - dx, y, 2 * dx + 1, 1, c);
    }
}

/* a picture drawn from a pixel reader: the colour (RGB565) at x, y, or -1 for clear; scaled by num/den (nearest) */
typedef int32_t (*spr_px_t)(const void *s, int32_t x, int32_t y);
static const uint16_t *spr_pal;          /* the palette of the cast sprite being drawn */
static int32_t cast_px(const void *s, int32_t x, int32_t y)
{
    uint32_t i = (uint32_t)y * EO_CAST_W + (uint32_t)x, b = ((const uint8_t *)s)[i >> 1], v = (i & 1u) ? b & 15u : b >> 4;
    return v ? (int32_t)spr_pal[v] : -1;
}
static int32_t dog_px(const void *s, int32_t x, int32_t y)
{
    char c = EO_DOGP((uint32_t)(uintptr_t)s)[y][x];
    return c == '.' ? -1 : (int32_t)eo_dog_col(c);
}
static uint8_t spr_flip;                 /* paint the sprite mirrored (facing the other way) */
static int32_t spr_jit;          /* a sprite shiver: how far each row may shake, in tenths of a pixel (0 = none) */
static float spr_jit_t;
static int32_t spr_clip_on, spr_clip_x0, spr_clip_y0, spr_clip_x1, spr_clip_y1;   /* a box the sprite painter stays inside (on when spr_clip_on is 1): a head zoomed into a profile picture */
static void spr_paint2(spr_px_t px, const void *s, int32_t w, int32_t h, int32_t ox, int32_t oy, int32_t nx, int32_t dx, int32_t ny, int32_t dy2)   /* a sprite at its own width and height scale (squash and stretch) */
{
    int32_t dh = h * ny / dy2, dy;
    for (dy = 0; dy < dh; dy++) {
        int32_t y = oy + dy - mv_oy, sy = dy * dy2 / ny, x = 0, jx = spr_jit ? (int32_t)((float)spr_jit * (fm_sinf((float)dy * 1.7f + spr_jit_t * 0.11f) + 0.6f * fm_sinf(spr_jit_t * 0.083f)) * 0.1f) : 0;
        if (y < 0 || y >= mv_h || (spr_clip_on && (oy + dy < spr_clip_y0 || oy + dy >= spr_clip_y1)))
            continue;
        while (x < w) {
            int32_t c = px(s, spr_flip ? w - 1 - x : x, sy), e = x + 1;
            while (e < w && px(s, spr_flip ? w - 1 - e : e, sy) == c)
                e++;
            if (c >= 0) {
                int32_t rx = ox + jx + x * nx / dx, rw = e * nx / dx - x * nx / dx;
                if (spr_clip_on) {
                    if (rx < spr_clip_x0) {
                        rw -= spr_clip_x0 - rx;
                        rx = spr_clip_x0;
                    }
                    if (rx + rw > spr_clip_x1)
                        rw = spr_clip_x1 - rx;
                }
                if (rw > 0)
                    cv_rect(rx, y, rw, 1, (uint16_t)c);
            }
            x = e;
        }
    }
}
static void spr_paint(spr_px_t px, const void *s, int32_t w, int32_t h, int32_t ox, int32_t oy, int32_t num, int32_t den)
{
    spr_paint2(px, s, w, h, ox, oy, num, den, num, den);
}
static int32_t spr_rc = 256, spr_rs, spr_rx, spr_ry;     /* a turn: cos and sin times 256, and the centre it turns about (screen pixels) */
static int16_t spr_wsh[240], spr_wsc[240];               /* a row-by-row warp (mode 7 style): each screen row has its own sideways shift (pixels) and width (256 = normal) */
static uint8_t spr_warp_on;
static int32_t spr_rx_of(int32_t x, int32_t y)           /* x measured from the turn's centre with that row's shift and width taken out, so the painter reads the right pixel of the picture */
{
    if (spr_warp_on && y >= 0 && y < 240)
        return (x - spr_rx - spr_wsh[y]) * 256 / spr_wsc[y];
    return x - spr_rx;
}
static void spr_warp_pt(int32_t *x, int32_t y)          /* the same warp for a single point (the lights drawn on her) */
{
    if (spr_warp_on && y >= 0 && y < 240)
        *x = spr_rx + (*x - spr_rx) * spr_wsc[y] / 256 + spr_wsh[y];
}
static void spr_paint_rot(spr_px_t px, const void *s, int32_t w, int32_t h, int32_t ox, int32_t oy, int32_t num, int32_t den)   /* a sprite turned about (spr_rx, spr_ry): every painted pixel looks back to the picture */
{
    int32_t dw = w * num / den, dh = h * num / den, pad = (dw > dh ? dw : dh) / 5 + 2 + (spr_warp_on ? 12 : 0), y, x;
    for (y = oy - pad; y < oy + dh + pad; y++) {
        int32_t yy = y - mv_oy;
        if (yy < 0 || yy >= mv_h)
            continue;
        x = ox - pad;
        while (x < ox + dw + pad) {
            int32_t c = -1, e;
            for (; x < ox + dw + pad; x++) {          /* the first pixel that is painted */
                int32_t rx = spr_rx_of(x, y), ry = y - spr_ry, lx = spr_rx + (rx * spr_rc + ry * spr_rs) / 256 - ox, ly = spr_ry + (ry * spr_rc - rx * spr_rs) / 256 - oy;
                if (lx >= 0 && lx < dw && ly >= 0 && ly < dh && (c = px(s, lx * den / num, ly * den / num)) >= 0)
                    break;
            }
            if (c < 0)
                break;
            for (e = x + 1; e < ox + dw + pad; e++) {   /* how far the same colour goes */
                int32_t rx = spr_rx_of(e, y), ry = y - spr_ry, lx = spr_rx + (rx * spr_rc + ry * spr_rs) / 256 - ox, ly = spr_ry + (ry * spr_rc - rx * spr_rs) / 256 - oy;
                if (!(lx >= 0 && lx < dw && ly >= 0 && ly < dh) || px(s, lx * den / num, ly * den / num) != c)
                    break;
            }
            cv_rect(x, yy, e - x, 1, (uint16_t)c);
            x = e;
        }
    }
}
static void cast_paint(uint32_t who, uint32_t pose, int32_t ox, int32_t oy, int32_t num, int32_t den)
{
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[who];
    spr_paint(cast_px, EO_CASTP(who, pose), EO_CAST_W, EO_CAST_H, ox, oy, num, den);
}
static void dog_paint_sc(uint32_t pose, int32_t ox, int32_t oy, int32_t num, int32_t den)
{
    if (!eo_res_ok())
        return;
    spr_paint(dog_px, (const void *)(uintptr_t)pose, EO_DOG_W, EO_DOG_H, ox, oy, num, den);
}

static void mv_montage(uint32_t tm)
{
    uint32_t s = 0, age;
    int32_t k, sh, drop, bob;
    const eo_char_t *c;
    uint16_t a;
    while (s < 11u && tm >= MV_B[s + 1u])
        s++;
    age = tm - MV_B[s];
    c = &eo_chars[s];
    a = EO_RGB(c->r, c->g, c->b);
    sh = (int32_t)(tm / 7u % 48u);
    for (k = -2; k < 11; k++)
        mrect(k * 24 + sh, 0, 24, 240, (k & 1) ? mv_scale(a, 3u) : mv_scale(a, 2u));
    drop = age < 160u ? (int32_t)((160u - age) * (160u - age) / 400u) : 0;
    bob = ((tm / 155u) & 1u) ? 3 : 0;
    if (s == 0u) {
        cast_paint(EO_CAST_CAT, age >= 120u ? 1u : 0u, 24, 38 + bob - drop, 2, 1);
    } else if (s == 1u) {
        dog_paint_sc(((tm / 200u) & 1u) ? DOG_WIN : DOG_LISTEN, 72, 40 + bob - drop, 2, 1);
    } else {                             /* the rest: idle first, then its action (the NPC is slow with his thumb) */
        uint32_t pose = age >= (s == 8u ? 400u : 140u) ? 1u : 0u;
        cast_paint(s - 2u, pose, 24, 38 + bob - drop, 2, 1);
    }
    {
        int32_t cy = 192 + (age < 130u ? (int32_t)(130u - age) / 4 : 0);
        mrect(0, 8, 240, 24, C_BLACK);
        mgame(12, &FONT_S, c->game, a);
        mrect(0, cy - 6, 240, 38, C_BLACK);
        mctext(cy, &FONT_B, c->cap, C_WHITE);
    }
    if (age < 30u)
        mrect(0, 0, 240, 240, C_WHITE);
}

static void art_paint(const uint8_t *rle, const uint16_t *row, const uint16_t *pal, int32_t ox, int32_t oy, uint32_t fade)
{
    int32_t y;
    if (!eo_res_ok())
        return;
    for (y = 0; y < 240; y++) {          /* a 240 x 240 picture in colour runs; black (0) is the background already */
        int32_t py = oy + y - mv_oy, x = 0;
        const uint8_t *p = rle + row[y], *e = rle + row[y + 1];
        if (py < 0 || py >= mv_h)
            continue;
        while (p < e) {
            if (p[0]) {
                uint16_t c = pal[p[0]];
                cv_rect(ox + x, py, p[1], 1, fade < 8u ? mv_scale(c, fade) : c);
            }
            x += p[1];
            p += 2;
        }
    }
}

/* a dissolve to black: 8 x 8 blocks go dark in a dither order as p goes 0..16 (cheap: a few runs of black per block row) */
static void mv_dissolve(uint32_t p)
{
    static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int32_t by, bx;
    for (by = 0; by < 30; by++) {
        if (by * 8 + 8 <= mv_oy || by * 8 >= mv_oy + mv_h)
            continue;                    /* not in this band */
        bx = 0;
        while (bx < 30) {
            int32_t s;
            if (BAYER[(by & 3) * 4 + (bx & 3)] >= p) {
                bx++;
                continue;
            }
            s = bx;
            while (bx < 30 && BAYER[(by & 3) * 4 + (bx & 3)] < p)
                bx++;
            mrect(s * 8, by * 8, (bx - s) * 8, 8, C_BLACK);
        }
    }
}

static void mv_roster(uint32_t tm)                       /* the build-up to the last stab: the whole cast, one by one */
{
    uint32_t tr = tm - MV_ROSTER, i;
    int32_t k, sh = (int32_t)(tm / 3u % 48u);
    for (k = -2; k < 11; k++)
        mrect(k * 24 + sh, 0, 24, 240, (k & 1) ? EO_RGB(30, 24, 52) : EO_RGB(20, 16, 36));
    for (i = 0; i < 12u; i++) {
        uint32_t at = i * 150u, age, pose;
        int32_t x = (int32_t)(i & 3u) * 60 + 2, y = 24 + (int32_t)(i >> 2) * 62, bob = ((tr / 155u) & 1u) ? 2 : 0;
        const eo_char_t *c = &eo_chars[i];
        if (tr < at)
            continue;
        if (y + 56 <= mv_oy || y >= mv_oy + mv_h)
            continue;                    /* not in this band: its picture is not even fetched (12 pictures do not fit the cache's 6:
                                            every band asking for all 12 unpacked 35 a frame, about 20 ms on the chip) */
        age = tr - at;
        mrect(x, y, 56, 54, age < 30u ? C_WHITE : mv_scale(EO_RGB(c->r, c->g, c->b), 3u));
        if (age < 30u)
            continue;
        pose = age >= (i == 8u ? 400u : 140u) ? 1u : 0u;
        if (i == 0u)
            cast_paint(EO_CAST_CAT, pose, x + 1, y + 7 + bob, 9, 16);
        else if (i == 1u)
            dog_paint_sc(((tr / 200u) & 1u) ? DOG_WIN : DOG_LISTEN, x + 13, y + 7 + bob, 5, 8);   /* 48 x 64 -> 30 x 40 */
        else
            cast_paint(i - 2u, pose, x + 1, y + 7 + bob, 9, 16);
    }
}

static void mv_finale(uint32_t tm)                       /* the title lands on the last stab, then waits for a key */
{
    uint32_t tf = tm - MV_FINALE;
    int32_t sh = tf < 300u ? (int32_t)(((tf / 40u) & 1u) ? 3 : -3) * (int32_t)(300u - tf) / 300 : 0;
    if (tf < 60u) {
        mrect(0, 0, 240, 240, C_WHITE);
        return;
    }
    art_paint(EO_TITLE_RLE, EO_TITLE_ROW, EO_TITLE_PAL, sh, -sh / 2, 8u);
    if (tf > 400u && ((tm / 400u) & 1u))
        mctext(212, &FONT_B, "PRESS PLAY", C_WHITE);
}

static void mv_scene(uint32_t now)
{
    uint32_t t = now - mv_t0;
    if (t < MV_PRES_MS) {                /* ASilagy presents: up, still, then a fast block dissolve to black */
        uint32_t a = t < 500u ? t * 8u / 500u : 8u;
        art_paint(EO_PRES_RLE, EO_PRES_ROW, EO_PRES_PAL, 0, 0, a);
        if (t >= 1400u)
            mv_dissolve((t - 1400u) * 16u / (MV_PRES_MS - 1400u));
    } else if (t < MV_MUSIC_MS) {        /* a beat of black before the music */
    } else {
        uint32_t tm = now - mv_m0;
        if (tm < MV_ROSTER)
            mv_montage(tm);
        else if (tm < MV_FINALE)
            mv_roster(tm);
        else
            mv_finale(tm);
    }
}

static uint32_t mv_unp_max;             /* the most pictures unpacked in one frame of the cast's build-up (the host tests read it) */
static void mv_bands(void (*f)(uint32_t), uint32_t now)
{
    static const uint8_t Y[3] = {0, 36, 180}, H[3] = {36, 144, 60};
    uint32_t i, u0 = eo_pic_unpacks;
    for (i = 0; i < 3u; i++) {
        mv_oy = Y[i];
        mv_h = H[i];
        cv_begin(240, H[i], C_BLACK);
        f(now);
        cv_blit(0, Y[i]);
    }
    if (now >= mv_m0 + MV_ROSTER && now < mv_m0 + MV_FINALE && eo_pic_unpacks - u0 > mv_unp_max)
        mv_unp_max = eo_pic_unpacks - u0;
}

static void mv_sfx(uint32_t i, uint32_t at, uint32_t len, uint32_t key, uint8_t vo)
{
    seq_at[i] = (uint16_t)at;
    seq_len[i] = (uint16_t)len;
    seq_key[i] = (uint8_t)key;
    seq_vo_stage[i] = vo;
    seq_hl[i] = 0;
}

static void movie_tick(uint32_t now)                     /* the music starts with the montage; the title screens are silent */
{
    if (mv_stage == 0u && now >= mv_m0) {
        mv_stage = 1;
        mv_wave_t0 = now + MV_WAVE_AT;      /* the wave starts with the climb, 5.919 s into the music */
        eo_smp_trig++;
    }
}


/* ---- the Pitch Live look test (hidden: FX on the select; HOME leaves). It lays out the stream screen from the design doc (header,
 * chat, the room and SpeakHer) so the look can be judged on the real screen. SpeakHer is stored once (80 x 125) with small face patches
 * and two sound-arc patches; she is blown up at draw time (6/5, 7/5 or 8/5 on K1), and the grooving face is turned about 6 degrees (a mode-7-like
 * turn: every painted pixel looks back into the picture). PLAY steps her face, a knob steps the glow (none, green, yellow, red), painted in code over her three
 * display lights and the indicator above her eyes. Everything is placeholder: the names and chat lines are not the game's. */
static const uint16_t *look_pal;
static int32_t look_px4(const void *s, int32_t x, int32_t y, int32_t w, int32_t clear0)
{
    uint32_t i = (uint32_t)y * (uint32_t)w + (uint32_t)x, b = ((const uint8_t *)s)[i >> 1], v = (i & 1u) ? b & 15u : b >> 4;
    return (clear0 && !v) ? -1 : (int32_t)look_pal[v];
}
static const void *lr_s;
static const uint8_t *lr_p;
static int32_t lr_y = -1, lr_at;
static int32_t look_rle(const void *s, int32_t x, int32_t y)    /* a run-length picture (see tools/look/gen_look.py): u16 w, u16 h, a u16 offset per row, then runs of (colour << 4 | length - 1); colour 0 is clear */
{
    const uint8_t *b = (const uint8_t *)s, *p;
    int32_t w = b[0] | b[1] << 8, h = b[2] | b[3] << 8, at = 0, v;
    if (x < 0 || y < 0 || x >= w || y >= h)
        return -1;
    if (s == lr_s && y == lr_y && x >= lr_at) {      /* the same row as the last look, further along: carry on from where that stopped (a turned sprite asks for neighbouring pixels, so almost every look is this) */
        p = lr_p;
        at = lr_at;
    } else {
        p = b + 4 + 2 * h + (b[4 + 2 * y] | b[5 + 2 * y] << 8);
        lr_s = s;
        lr_y = y;
    }
    for (;;) {
        int32_t n = (*p & 15) + 1;
        if (x < at + n) {
            v = *p >> 4;
            lr_p = p;
            lr_at = at;
            return v ? (int32_t)look_pal[v] : -1;
        }
        at += n;
        p++;
    }
}
static int32_t look_px_body(const void *s, int32_t x, int32_t y) { return look_rle(s, x, y); }
static int32_t look_px_face(const void *s, int32_t x, int32_t y) { return look_rle(s, x, y); }
static int32_t look_px_arc(const void *s, int32_t x, int32_t y) { return look_rle(s, x, y); }
static int32_t look_px_mug(const void *s, int32_t x, int32_t y) { return look_px4(s, x, y, EO_LOOK_MUG_W, 1); }

static void look_enter(void)
{
    ui.state = ST_LOOK;
    ui.redraw = 1;
}

/* ---- Pitch Please, the gameplay prototype (on the look test's screen) ----
 * Echo: SpeakHer plays a note (relative to the root, C) and you play it back. Foundation: a chord loop plays and you hold the chord's
 * root under it. A rolling score (0..100) rises while the root is held, falls a little on a chord tone (yellow), more when nothing is
 * held, most on a wrong note (red). To move on to the next level the score at the end must reach PP_PASS. */
#define PP_PASS 70000
#define PP_TOP set.van_hx[0]                 /* the saved progress: how many levels have been passed (0 to 6), in the settings record's spare byte */
#define PP_BARS 24u                          /* the scored bars: A 8, A' 8, B 4, A'' 4 (the last bar is a held C): 64 s at 90 bpm */
#define PP_NBB (PP_BARS + (pp_band == 7u ? 8u : (pp_band >= 9u && pp_band <= 15u) ? 5u : pp_band == 17u ? 17u : 0u))   /* (the same, for the band that plays: in the medley a song keeps its own length and ending) */
#define PP_NB (PP_BARS + (pp_lvl == 16u ? 49u : pp_lvl == 7u ? 8u : (pp_lvl >= 9u && pp_lvl <= 15u) ? 5u : pp_lvl == 17u ? 17u : 0u))   /* (Level 10, baroque: its last verse is the whole eight chords and a held C) */   /* this level's scored bars: Level 8 (disco) plays its last verse three times as long (12 bars), so its key change has time to settle */
#define PP_GRACE 667u                        /* ms after a chord changes in which the old note is not punished (one beat; a listening-test reference) */
#define PP_OCT 48                            /* the octave of the chords (C3): her notes and yours sound here */
enum { PP_CHECK, PP_RES, PP_PLAY, PP_END, PP_AD };           /* the sound check (a count-in, then notes together), its result, a level, the end of a level */
static uint8_t pp_ph, pp_lvl, pp_ok, pp_pass, pp_bar, pp_auto;
static uint8_t pp_perf;                      /* 1: the speed readout is on (REC toggles it inside Pitch Please): what the chip is doing, to find what makes it feel slow */
static uint32_t pp_perf_dt16, pp_perf_dus, pp_perf_dmax;   /* the gap between frames (in 1/16 ms), the time a redraw takes (us), and its worst in the last 2 s */
static uint32_t pp_match;                 /* ms of the sound check that you were on her note */
static int8_t pp_cur;
static uint8_t pp_listen;                 /* 1 while the chords go round twice with no score: hear the pattern, then it repeats */
static uint32_t pp_t0, pp_last;
static int32_t pp_score;
/* the rescue: a player who keeps missing chords (3 of the last 6) sees the root light up on the keys, every one of that note so no octave is "the" one, chord after chord, until three have been found. Then the lights go out and it is ears again. A lit root pays under half, so the lights cannot pass the level for you */
static uint8_t pc_gag_n, pc_gag_nx, pc_gag_b = 255u;   /* the running gag (snooty wigs, synthwave): lines said; the scored bar the next one may come in; the bar of the last one */
static void pc_gag_reset(void);
static uint8_t pp_resc_soon;                /* she has said she will help; the light comes on with the next bar */
static uint8_t pp_resc, pp_resc_ok, pp_resc_bar = 255u, pp_resc_hist, pp_resc_n;   /* on; chords found while on; the bar being watched; the last six bars, a bit for each miss; rescues so far */
static uint32_t pp_resc_root, pp_resc_el;   /* this bar: ms on the root, ms in all */
static void pp_resc_reset(void)
{
    pp_resc_soon = 0u;
    pc_gag_reset();
    pp_resc = pp_resc_ok = pp_resc_hist = pp_resc_n = 0u;
    pp_resc_bar = 255u;
    pp_resc_root = pp_resc_el = 0u;
}
static uint32_t pp_bar_len;                  /* how long the last bar took */
static uint32_t pp_bar_t;                   /* when the frame saw the bar start (for the countdown) */
static uint32_t pp_hold;                    /* ms the root has been held (builds the groove) */
static uint32_t pp_ok_t;                    /* when the root was last held: letting go for a moment (pulsing to the beat) is not punished */
static uint32_t pp_grace_end;               /* until this time the root of the chord before is not punished */
/* THE CHAT. The score is never shown: the stream reacts instead. Messages come from SpeakHer (who, 0), the Helper (1) and the Drive-by (2 to 4, a different name each level); the last few stay on screen and scroll up. */
#define PC_N 5
static const char *pc_txt[PC_N];            /* oldest first */
static uint8_t pc_who[PC_N], pc_cnt;
static uint8_t pc_trl, pc_trw, pc_kicked, pc_npr, pc_tout, pc_alt;   /* (and pranks this level, timeouts, whether the prank is a comeback under a new name) */     /* the prank in progress (0 none, 1 a prankster spoke, 2 the mod has warned), who it is, and how many have been kicked this level */
static char pc_sb[2][40];                       /* the system lines that are built from names */
static uint8_t pc_sbi, pc_nsys;
static uint8_t pc_cv, pc_cvl, pc_ncv, pc_nnudge, pc_nvan, pc_nstory;   /* the chatters talking to each other: the exchange in progress, the line it is on, how many lines were said, and the help ladder's chatter nudges */
static volatile uint8_t pp_thin_req, pp_thin_on, pp_thin_n;   /* the help ladder's first step: the next bar is thinned (like the bridge), once */
static uint8_t pc_nmsg, pc_nhint;           /* messages and Helper hints posted since the chat was cleared (host tests read them) */
static uint8_t pc_bad, pc_cool, pc_noted, pc_gprev;
static int32_t pc_prev;                     /* the score at the last bar: is it falling? */
static uint32_t pc_offt, pc_ont, pc_hint_t;   /* ms in a row off the root, ms in a row on it, and when the Helper last spoke */
static uint8_t pc_hintn, pc_hbi;            /* hints since you last found the root; which text buffer is next */
static char pc_hb[PC_N + 1][24];            /* the Helper's exact hints are built here (a message keeps pointing at its text, so each has its own) */
static uint8_t pc_helped;                   /* a hint is out and you have not found the root since */
static uint32_t pc_exc_t;                   /* her excited face lasts until this time (the music has just grown) */
static uint8_t pp_pre, pp_csel;             /* before the opening: 1 the Pitch Live splash, 2 the list of new creators (pp_csel is the one picked), 0 neither */
static uint32_t pp_cine_t;                   /* the opening's clock: when the room (pp_pre 1) or the list (pp_pre 2) began */
static int32_t pp_cur_x = -99, pp_cur_y;     /* the mouse pointer on the monitor (-99: none) */
static uint8_t pp_cur_dn, pp_ping_n, pp_type_n, pp_cur_auto, pp_crk_n;   /* the button is pressed; the chat pings and keyboard clicks so far (the tests read them) */
#define PP_ROOM_MS 3800u                     /* the dark room, the screen coming on, and the zoom into it */
static uint32_t pp_nope_t;                  /* when a channel that is offline was picked */
static uint8_t pp_intro, pp_intro_n, pp_first;   /* the opening: she talks to her one viewer before the sound check (until it ends or PLAY skips it) */
static uint32_t pp_intro_t;
static uint8_t pp_ad_k, pp_ad_next;         /* the ad on screen (0 gear, 1 AI) and what follows it (0 the level, 1 the end card) */
static uint32_t pp_ad_t0, pp_ad_el, pp_ad_bt, pp_ad_pt;
static int32_t pp_lt_x[4], pp_lt_y[4], pp_lt_r;   /* her indicator and the three display lights, as last drawn */
static uint16_t pp_lt_g;
static uint8_t pp_ad_pf;                     /* 1 while the Premium card is up, after the ad */         /* when it began, and how long it has been up */
static uint32_t pp_view, pp_hearts, pp_hacc, pp_vacc, pc_h0, pp_vpeak;   /* the viewers (they follow how you are doing) and the hearts (they only go up, while you hold the root), and the hearts at the start of this level */
/* the sound check: step 1 she plays a test tone, C, for a bar, and you match it; step 2 she plays a C major chord for two bars and you play the same C on it (the root: home). Four beats of count-in first. */
static const int8_t PP_SC[3][6] = {{0, -1}, {0, 0}, {0, 0, 0, 0, 0, 0}};
static const uint8_t PP_SCN[3] = {1, 2, 6};   /* bars: the test tone, the chord on it, and the knobs (the band goes round while you turn them) */
static const uint8_t PP_CH[14][3] = {{0, 4, 7}, {9, 0, 4}, {5, 9, 0}, {7, 11, 2}, {2, 5, 9}, {4, 7, 11}, {4, 8, 11}, {11, 2, 5}, {2, 6, 9}, {0, 3, 7}, {8, 0, 3}, {10, 2, 5}, {11, 3, 6}, {7, 11, 5}};   /* C, Am, F, G, Dm, Em, E (E7 on Level 12: G sharp), Bdim (B D F), D (D7 on Level 14: F sharp), Cm, Ab, Bb, B (Level 16: the door to E minor) (pitch classes) */
#define PP_NCH 14u                            /* how many chords there are; a chord index this big or more is none (9) */
/* the ladder, one new thing a level, one tempo throughout: C to Dm (no notes in common), C to F, C to G, C to Am, I IV V, then C Am F G */
static const uint8_t PP_SEQ[PP_NLVL][4] = {{0, 4, 0, 4}, {0, 2, 0, 2}, {0, 3, 0, 3}, {0, 1, 0, 1}, {0, 2, 3, 0}, {0, 1, 2, 3}, {4, 3, 4, 3}, {0, 1, 0, 1}, {0, 4, 4, 3}, {0, 1, 2, 3}, {0, 2, 0, 3}, {0, 2, 0, 2}, {1, 4, 3, 0}, {0, 4, 3, 0}, {1, 6, 1, 1}, {9, 10, 11, 9}, {0, 1, 0, 1}, {0, 0, 11, 8}};   /* (Level 9: C, D7, Dm, G: the second bar's D is major, a II7, see pp_d7) */
/* the B section's four bars, per level. DRAFT: a first guess to be judged by ear. Levels 1-3 keep their two chords and change the groove only; later levels change the harmony too */
static const uint8_t PP_B[PP_NLVL][4] = {{0, 4, 0, 4}, {0, 2, 0, 2}, {2, 2, 0, 3}, {1, 1, 0, 0}, {2, 2, 3, 3}, {2, 3, 1, 1}, {2, 2, 3, 3}, {0, 1, 0, 1}, {2, 3, 0, 0}, {2, 2, 3, 3}, {2, 2, 0, 3}, {0, 0, 2, 2}, {4, 6, 1, 6}, {2, 0, 3, 3}, {2, 0, 4, 6}, {10, 11, 10, 3}, {0, 1, 0, 1}, {0, 0, 0, 0}};
static const uint8_t PP_CYC[PP_NLVL] = {2, 2, 2, 2, 4, 4, 2, 2, 4, 4, 4, 2, 4, 2, 2, 4, 2, 6};   /* bars in one go round of the chords */
static const uint16_t PP_PER[PP_NLVL] = {375u, 333u, 300u, 385u, 250u, 333u, 288u, 240u, 260u, 300u, 200u, 238u, 238u, 326u, 375u, 288u, 385u, 208u};   /* an eighth in ms: 90 bpm, but Level 1 (lo-fi) is 80 bpm and swings */

#define PP_MED 16u                           /* Level 17, the medley: nine earlier songs in a row, each in its own key; each song's last bar moves to the next key's V7 with a fill and speeds up into the next song */
#define PP_MN 9u                             /* its songs */
static const uint8_t PP_MBAND[PP_MN] = {3u, 1u, 2u, 6u, 8u, 14u, 7u, 4u, 9u};   /* reggae, pop, funk, moody jazz, bossa, music box, disco, rock, and the baroque orchestra to finish */
static const int8_t PP_MKEY[PP_MN] = {5, 0, 2, -3, -3, -3, -3, 5, 2};          /* and their keys (half steps from C): F, C, D, B minor (the jazz's Dm G vamp, so B Dorian), A, F sharp minor, A, F, D */
static const uint8_t PP_MSC[PP_MN] = {8u, 8u, 8u, 8u, 8u, 8u, 8u, 0u, 20u};    /* where in its own song each one plays from (8: its repeat, the full band; the rock from its first verse, before its stop; the baroque its last verse and held last chord) */
/* each join, the last bar of a song: the chord its band plays there (with a fill, speeding up or slowing into the next song's tempo) and the key that chord is in.
 * 1 G7 into C (the ii of F made major); 2 A7 into D (the vi of C made major); 3 the funk lands on its vi, B minor, which is the jazz's new home;
 * 4 the diminished door: G sharp diminished (the vii of A) out of the jazz's vamp, into A; 5 the bossa lands on its vi, F sharp minor, the music box's home;
 * 6 the music box turns to its relative major: E7 to A; 7 the deceptive cadence: the disco's E7 promises A and lands on F (the flat six), the rock's home;
 * 8 the tritone sub: E flat 7 (in place of A7) slides down a half step into D, the finale */
static const uint8_t PP_MJCH[PP_MN - 1u] = {13u, 13u, 1u, 7u, 1u, 13u, 13u, 13u};
static const int8_t PP_MJKEY[PP_MN - 1u] = {0, 2, 2, -3, -3, -3, -3, -4};
static uint32_t pp_root_ix(int32_t pc, uint32_t dflt)   /* a chord whose root is pitch class pc (for the bass to walk to), or dflt */
{
    uint32_t i;
    pc = (pc % 12 + 12) % 12;
    for (i = 0; i < PP_NCH; i++)
        if ((int32_t)PP_CH[i][0] == pc)
            return i;
    return dflt;
}
static uint32_t pp_med_where(uint32_t b, uint32_t *l)  /* which song a medley bar belongs to and its bar in that song: 0..6 the song, 7 the join (the last song: 7 its V7, 8 the last bar, home) */
{
    uint32_t sc;
    if (b < 4u) {                            /* (while you listen: the reggae, already full) */
        *l = b;
        return 0u;
    }
    sc = b - 4u;
    if (sc >= 8u * PP_MN) {
        *l = 8u;
        return PP_MN - 1u;
    }
    *l = sc & 7u;
    return sc >> 3;
}
static uint32_t pp_th_chord(uint32_t b, int32_t *ks, uint32_t *fig, int32_t *tr, uint32_t *m)   /* Level 18 (the Ear Olympics theme), a bar: its chord, its key in half steps from C, which figure the lead and brass play, how far that figure moves from G, and what kind of bar it is (m: 0 to 3 the theme's four bars, 4 to 7 the climb, 8 the end, 9 B, 12 the montage, 11 the vamp, 14 the theme with the brass punching) */
{
    static const uint8_t LP[4] = {0, 0, 11, 8};      /* the theme: I, I, bVII, II (G G F A in G) */
    static const uint8_t TC[4] = {1, 5, 2, 3};       /* the turnaround: Em Bm C D (the D leads home) */
    static const uint8_t BCH[8] = {1, 2, 0, 3, 1, 2, 4, 3};   /* B: Em C G D, Em C Am D */
    static const uint8_t MC[4] = {4, 11, 2, 0};      /* the montage: Am F C G */
    static const uint8_t BC[4] = {0, 7, 8, 8};       /* the climb: C, C sharp diminished, D (sus), D7: the V7 that brings the theme home */
    static const int8_t BK[4] = {0, 2, 0, 0};
    uint32_t lis = 2u * PP_CYC[17], sc, l;
    *tr = 0;
    *ks = -5;
    if (b < 4u) {                                    /* the vamp: G F G F, the bass and the drums (a pad the second time) */
        *fig = 22u + b;
        *m = 11u;
        return (b & 1u) ? 11u : 0u;
    }
    if (b < lis) {                                   /* while you listen: the theme, then its turnaround */
        l = b - 4u;
        *fig = l < 4u ? l : 26u + l;
        *m = l < 4u ? l : 0u;
        return l < 4u ? LP[l] : TC[l - 4u];
    }
    sc = b - lis;
    if (sc < 8u) {                                   /* the theme again: the lead drops out and the lead keeps the tune and the brass hits short punchy stabs in its gaps; then the turnaround, the lead back */
        l = sc & 3u;
        *fig = sc < 4u ? 26u + l : 30u + l;
        *m = sc < 4u ? l : 0u;
        return sc < 4u ? LP[l] : TC[l];
    }
    if (sc < 16u) {                                  /* B: a new tune, lighter, then the same higher and fuller */
        l = sc - 8u;
        *fig = 9u + l;
        *m = 9u;
        return BCH[l];
    }
    if (sc < 24u) {                                  /* the montage: a ladder of notes climbing over Am F C G, twice, the second time in sixteenths */
        l = (sc - 16u) & 3u;
        *fig = (sc < 20u ? 17u : 34u) + l;
        *m = 12u;
        return MC[l];
    }
    if (sc < 28u) {                                  /* the climb: the bass rises, a diminished chord on the in-between notes, a suspended D, then D7 held */
        l = sc - 24u;
        *ks = BK[l];
        *fig = 5u + l;
        *m = 4u + l;
        return BC[l];
    }
    if (sc < 36u) {                                  /* the return: the theme at home in G with everything, then its turnaround */
        l = sc - 28u;
        *fig = l < 4u ? l : 26u + l;
        *m = l < 4u ? l : 0u;
        return l < 4u ? LP[l] : TC[l - 4u];
    }
    if (sc < 40u) {                                  /* the last time: the brass punches it again, the lead comes back for the climb, which has a fill */
        l = sc - 36u;
        *fig = l == 3u ? 21u : 26u + l;
        *m = l;
        return LP[l];
    }
    *fig = 4u;                                       /* and one firm last chord on the downbeat, left to ring */
    *m = 8u;
    return 0u;
}
static uint32_t pp_chord_for(uint32_t lvl, uint32_t bar)    /* the chord of a bar of the round: the loop while you listen, then A, A', B, A'' and a last C */
{
    uint32_t lis = 2u * PP_CYC[lvl], sc;
    if (lvl == 17u) {                        /* Level 18 (the Ear Olympics theme): see pp_th_chord */
        int32_t ks, tr;
        uint32_t fg, m;
        return pp_th_chord(bar, &ks, &fg, &tr, &m);
    }
    if (lvl == PP_MED) {                     /* the medley: each song's own chords (in its own key); a join is the chord in PP_MJCH; the last song plays its own ending */
        uint32_t l, m;
        if (bar < 4u)
            return pp_chord_for(PP_MBAND[0], 2u * PP_CYC[PP_MBAND[0]] + PP_MSC[0] + bar);
        m = pp_med_where(bar, &l);
        if (l == 7u && m + 1u < PP_MN)
            return PP_MJCH[m];
        return pp_chord_for(PP_MBAND[m], 2u * PP_CYC[PP_MBAND[m]] + PP_MSC[m] + l);
    }
    if (lvl == 9u) {                         /* Level 10 (baroque): eight chords, a new root every bar (C G Am Em F C F G); the bridge Am Em F G; it ends on a held C */
        static const uint8_t CN[8] = {0, 3, 1, 5, 2, 0, 2, 3}, CB[4] = {1, 5, 2, 3};
        if (bar < lis)
            return CN[bar & 7u];
        sc = bar - lis;
        if (sc >= 16u && sc < 20u)
            return CB[sc - 16u];
        if (sc >= 28u)
            return 0u;
        return CN[(sc >= 20u ? sc - 20u : sc) & 7u];
    }
    if (lvl == 15u) {                        /* Level 16 (synthwave): a far-away key, and a door into it. While you listen, C minor, Cm Ab Bb Cm Cm Ab Bb G (G pulls home to C minor). The verse Cm Ab Bb Cm, then Ab G Am B: G belongs to both keys (C minor's pull home, and E minor's own), and Am B is E minor's strongest way home, so B arrives only as the door. The chorus in E minor, Em C D Em Em C D G (G pulls back to C minor). The bridge Ab Bb Ab G. The last verse Cm G Am B, then the chorus; it ends on a held E minor */
        static const uint8_t LM[8] = {9, 10, 11, 9, 9, 10, 11, 3}, VM[8] = {9, 10, 11, 9, 10, 3, 1, 12}, VJ[8] = {5, 0, 8, 5, 5, 0, 8, 3}, BW[4] = {10, 11, 10, 3}, LV[4] = {9, 3, 1, 12};
        if (bar < lis)
            return LM[bar & 7u];
        sc = bar - lis;
        if (sc >= 28u)
            return 5u;
        if (sc >= 16u && sc < 20u)
            return BW[sc - 16u];
        if (sc >= 20u)
            return sc < 24u ? LV[sc - 20u] : VJ[sc - 24u];
        return sc < 8u ? VM[sc] : VJ[sc - 8u];
    }
    if (lvl == 14u) {                        /* Level 15 (music box, A minor): Am E7 Am Am C G Am E7 (E7 brings G sharp, pulling home to A minor); the bridge F C Dm E7; it ends on a held A minor */
        static const uint8_t CM[8] = {1, 6, 1, 1, 0, 3, 1, 6}, BM[4] = {2, 0, 4, 6};
        if (bar < lis)
            return CM[bar & 7u];
        sc = bar - lis;
        if (sc >= 16u && sc < 20u)
            return BM[sc - 16u];
        if (sc >= 28u)
            return 1u;
        return CM[(sc >= 20u ? sc - 20u : sc) & 7u];
    }
    if (lvl == 13u) {                        /* Level 14 (prelude): C Dm/C G/B C Am/C D7/C G/B C (the bass is often not the root); the bridge on a G pedal, F/G C/G G7 G7; it ends on a held C */
        static const uint8_t CP[8] = {0, 4, 3, 0, 1, 8, 3, 0}, BP[4] = {2, 0, 3, 3};
        if (bar < lis)
            return CP[bar & 7u];
        sc = bar - lis;
        if (sc >= 16u && sc < 20u)
            return BP[sc - 16u];
        if (sc >= 28u)
            return 0u;
        return CP[(sc >= 20u ? sc - 20u : sc) & 7u];
    }
    if (lvl == 12u) {                        /* Level 13 (vivace, A minor): a chain of falling fifths, Am Dm G C F Bdim E Am; the bridge (a storm) Dm E Am E; it ends on a held A minor */
        static const uint8_t CV[8] = {1, 4, 3, 0, 2, 7, 6, 1}, BV[4] = {4, 6, 1, 6};
        if (bar < lis)
            return CV[bar & 7u];
        sc = bar - lis;
        if (sc >= 16u && sc < 20u)
            return BV[sc - 16u];
        if (sc >= 28u)
            return 1u;
        return CV[(sc >= 20u ? sc - 20u : sc) & 7u];
    }
    if (lvl == 11u) {                        /* Level 12 (gospel, 12/8): C E7 Am F C G F C (E7 pulls into A minor; F to C is the Amen); the bridge F G E7 Am; it ends on a held C */
        static const uint8_t CG[8] = {0, 6, 1, 2, 0, 3, 2, 0}, BG[4] = {2, 3, 6, 1};
        if (bar < lis)
            return CG[bar & 7u];
        sc = bar - lis;
        if (sc >= 16u && sc < 20u)
            return BG[sc - 16u];
        if (sc >= 28u)
            return 0u;
        return CG[(sc >= 20u ? sc - 20u : sc) & 7u];
    }
    if (lvl == 10u) {                        /* Level 11 (waltz): each engine bar is two bars of three; C G7 G7 C C F G7 C; the bridge Am Dm G G; it ends on a held C */
        static const uint8_t CW[8] = {0, 3, 3, 0, 0, 2, 3, 0}, BW[4] = {1, 4, 3, 3};
        if (bar < lis)
            return CW[bar & 7u];
        sc = bar - lis;
        if (sc >= 16u && sc < 20u)
            return BW[sc - 16u];
        if (sc >= 28u)
            return 0u;
        return CW[(sc >= 20u ? sc - 20u : sc) & 7u];
    }
    if (bar < lis)
        return PP_SEQ[lvl][bar & 3u];
    sc = bar - lis;
    if (lvl == 1u && (sc == 7u || sc == 15u || sc == 19u))   /* Level 2's turnarounds: the last bar of each section is G, so the way back to C is a cadence */
        return 3u;
    if (sc >= 16u && sc < 20u)
        return PP_B[lvl][sc - 16u];
    return PP_SEQ[lvl][sc & 3u];
}
static void pp_chord(uint32_t ix)            /* the chord of this bar (the riff plays it); 9 = none: the stabs stop */
{
    uint32_t j;
    pp_ch_now = (uint8_t)ix;
    if (ix >= PP_NCH)
        for (j = 0; j < CHORD_VOICES; j++)
            eo_chord_note[j] = -1;
}
/* THE SIX LEVELS' MUSIC (all DRAFT, to be judged by ear). Eight eighth-note steps a bar; bit n of a mask is step n (0 is beat 1, 2 beat 2, 4 beat 3, 6 beat 4).
 * 1 lo-fi, 2 pop, 3 funk, 4 offbeat (reggae), 5 rock, 6 dreamy. Each has its own kick, brush, stab, bass line and a melody. */
static const uint8_t PP_KICK[PP_NLVL] = {0x21, 0x55, 0x00, 0x10, 0x19, 0x11, 0x51, 0x55, 0x11, 0x00, 0x11, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};    /* kick: lo-fi 1 and the and of 3; pop four on the floor; funk 1, and of 2, and of 3; offbeat on 3 only; rock 1, and of 2, 3; dreamy 1 and 3 */
static const uint8_t PP_SNR[PP_NLVL] = {0x44, 0x44, 0x00, 0x10, 0x44, 0x00, 0x44, 0x44, 0x00, 0x00, 0x44, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};   /* the snare (steps of the bar): the backbeat on 2 and 4; reggae the one drop on 3; dreamy none */
static const uint8_t PP_SNV[PP_NLVL] = {45, 75, 80, 70, 90, 0, 70, 60, 35, 0, 85, 75, 0, 0, 0, 0, 0, 0};            /* and how hard, in hundredths */
static const uint8_t PP_ACC[PP_NLVL] = {0x44, 0x44, 0x44, 0x10, 0x44, 0x10, 0x44, 0xAA, 0x00, 0x00, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};     /* the loud brush (a backbeat) */
static const uint8_t PP_BRV[PP_NLVL] = {15, 30, 30, 20, 40, 10, 18, 25, 25, 0, 25, 15, 0, 0, 0, 0, 0, 0};                 /* the quiet brush, in hundredths */
static const uint8_t PP_STABM[PP_NLVL] = {0x08, 0x55, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};   /* the chord stabs */
static const uint8_t PP_LONG[PP_NLVL] = {6, 0, 0, 0, 3, 7, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0};                       /* 0: a short stab; else it rings for this many eighths */
/* the bass line per step: 0 none, 1 the root, 2 its octave, 3 the fifth, 4 the third, 5 and 6 the two steps that lead to the next root */
static const uint8_t PP_GHOST[PP_NLVL] = {0x20, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};   /* where a bassist adds a quiet ghost note in a gap of the level's line, once your groove is on (steps of the bar; the busy levels have none) */
static volatile uint32_t pp_pluck_n;         /* the groove's bass notes struck so far (the tests count them) */
static const uint8_t PP_BASS[PP_NLVL][8] = {{1, 0, 0, 0, 3, 0, 5, 6}, {1, 2, 1, 2, 1, 2, 5, 6}, {1, 0, 2, 1, 0, 3, 5, 6}, {0, 1, 0, 1, 3, 0, 4, 6}, {1, 1, 1, 1, 1, 1, 5, 6}, {1, 0, 0, 0, 0, 0, 5, 6}, {1, 1, 1, 1, 1, 1, 5, 6}, {1, 2, 1, 2, 2, 1, 5, 6}, {1, 0, 0, 1, 3, 0, 0, 3}, {1, 0, 2, 0, 3, 0, 5, 6}, {1, 0, 4, 0, 3, 0, 5, 6}, {1, 0, 0, 1, 0, 3, 5, 6}, {1, 1, 1, 1, 1, 1, 1, 1}, {1, 0, 0, 0, 1, 0, 0, 0}, {1, 0, 0, 0, 1, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1, 1}, {1, 0, 0, 0, 1, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}};
/* the melody, two bars that alternate: a scale step from the chord's root (1 root, 3 third, 5 fifth, 8 the octave, 2 4 6 7 9 passing), 0 keep the note going, 15 a rest. It always has a chord tone on beat 1 */
#define R_ 15
static const uint8_t PP_MEL[PP_NLVL][2][8] = {
    {{5, 0, 0, 0, 3, 0, 0, 0}, {3, 0, 2, 0, 1, 0, 0, 0}},
    {{1, 0, 3, 0, 5, 0, 3, 0}, {5, 0, 6, 0, 5, 0, 3, 0}},
    {{1, R_, R_, 3, R_, 5, R_, R_}, {5, R_, R_, 6, 5, R_, 3, R_}},
    {{1, R_, R_, 3, R_, 5, R_, 3}, {5, R_, R_, 6, R_, 5, R_, 3}},
    {{5, 3, 5, 3, 5, 3, 5, 6}, {1, 3, 5, 3, 1, 3, 5, 3}},
    {{1, 3, 5, 8, 5, 3, 5, 3}, {3, 5, 8, 9, 8, 5, 8, 5}},
    {{5, 5, 3, 5, 5, 5, 3, 5}, {1, 1, 5, 1, 1, 1, 3, 5}},          /* surf: a twangy, repeated-note riff */
    {{1, 3, 5, 8, 5, 3, 5, 8}, {8, 5, 3, 5, 6, 5, 3, 1}},          /* disco: a string line that climbs and falls */
    {{3, 0, 0, 5, 0, 0, 3, 0}, {2, 0, 0, 3, 0, 0, 1, 0}},          /* bossa: a lazy line that leans into each chord */
    {{R_, 5, R_, 5, R_, 5, R_, 8}, {R_, 3, R_, 3, R_, 5, R_, 3}},  /* house: an offbeat stab-like riff */
    {{1, 0, 3, 0, 5, 0, 6, 5}, {8, 0, 6, 0, 5, 0, 3, 0}},          /* gospel: a call that climbs and an answer that comes home */
    {{5, 0, 0, 0, R_, R_, R_, R_}, {3, 0, 0, 0, R_, R_, R_, R_}},   /* (11: unused; Level 12 has its own singers) */
    {{R_, R_, R_, R_, R_, R_, R_, R_}, {R_, R_, R_, R_, R_, R_, R_, R_}},   /* (12: unused; Level 13 has its own soloist) */
    {{R_, R_, R_, R_, R_, R_, R_, R_}, {R_, R_, R_, R_, R_, R_, R_, R_}},   /* (13: unused; Level 14 has its own tune) */
    {{R_, R_, R_, R_, R_, R_, R_, R_}, {R_, R_, R_, R_, R_, R_, R_, R_}},   /* (14: unused; Level 15 has its own music box) */
    {{R_, R_, R_, R_, R_, R_, R_, R_}, {R_, R_, R_, R_, R_, R_, R_, R_}},   /* (15: unused; Level 16 has its own lead) */
    {{R_, R_, R_, R_, R_, R_, R_, R_}, {R_, R_, R_, R_, R_, R_, R_, R_}}, {{R_, R_, R_, R_, R_, R_, R_, R_}, {R_, R_, R_, R_, R_, R_, R_, R_}}};   /* (16: unused; the medley's songs bring their own) */
static const uint8_t PP_SCALE[14] = {0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23};   /* C major over two octaves: the song stays in C, so every melody note is in the key */
static uint32_t pp_sidx(uint32_t pc)         /* where a pitch class sits in the scale (every chord root of the game is in C major) */
{
    uint32_t i = 0;
    while (i < 6u && PP_SCALE[i] != pc)
        i++;
    return i;
}
static volatile int32_t pp_key_note = -1;    /* the note of the key you hold (already two octaves down), or -1; the frame sets it, the beat reads it */
static volatile int32_t pp_off;              /* what the beat adds to your note: the groove's jumps */
static volatile float pp_gate = 1.0f;        /* and how loud it is of its usual: the groove's accents and gaps */
static volatile uint8_t pp_gon;              /* the groove is sounding now (only late in a phrase, with the music's lift on)  */
static volatile uint8_t pp_groove;           /* 0..255: how far your held root has turned into a bass groove */
static volatile uint32_t pp_md_join_n;        /* the medley's joins and last chord so far (the tests count them) */
static volatile uint8_t pp_mcur, pp_ml;      /* the medley: the song playing and its bar */
static void pp_med_filter(uint32_t step)     /* the medley, every eighth: the low-pass around the rock (it opens over the rock's first two bars, closes through its last; the disco closes into it, the finale opens out of it) */
{
    float u = 1.0f, lo = 0.06f;
    uint32_t b = PP_MBAND[pp_mcur], nb = pp_mcur + 1u < PP_MN ? PP_MBAND[pp_mcur + 1u] : 255u, pb = pp_mcur ? PP_MBAND[pp_mcur - 1u] : 255u, t = pp_ml * 8u + step;
    if (b == 4u && pp_ml < 2u)
        u = (float)t / 16.0f;                /* (into the rock: from dark to open) */
    else if (b == 4u && pp_ml == 7u)
        u = 1.0f - (float)(step + 1u) / 8.0f;   /* (out of it) */
    else if (nb == 4u && pp_ml == 7u)
        u = 1.0f - 0.85f * (float)(step + 1u) / 8.0f;   /* (the song before it darkens into it) */
    else if (pb == 4u && pp_ml < 2u)
        u = 0.25f + 0.75f * (float)t / 16.0f;   /* (the song after it opens out of it) */
    eo_md_k = u >= 0.999f ? 1.0f : lo * fm_exp2f(4.06f * u);   /* (0.06 to 1: about 400 Hz to fully open) */
}
static volatile uint16_t pp_mper_to;         /* the medley: the tempo a join speeds up to (the next song's eighth, ms) */
static void pp_med_bar(uint32_t b)           /* the medley starts a bar: which song, its key, its chord, its tempo. A join is the song's own last bar: its band plays the next key's V7 with a fill, speeding up into the next song */
{
    uint32_t l, m = pp_med_where(b, &l), last = m + 1u >= PP_MN, hold = b < 4u ? 0u : l == 8u ? 2u : l == 7u ? (last ? 3u : 1u) : 0u, nx;   /* (3: the finale's last V, broadening into the held home) */
    int32_t ks = hold == 1u ? PP_MJKEY[m] : PP_MKEY[m];
    pp_mhold = (uint8_t)hold;
    pp_mcur = (uint8_t)m;
    pp_ml = (uint8_t)(b < 4u ? 0u : l);
    pp_band = PP_MBAND[m];
    pp_btbar = (uint8_t)(2u * PP_CYC[PP_MBAND[m]] + PP_MSC[m] + (b < 4u ? b : l));   /* (each song plays as in its own repeat: the full band, from the first bar) */
    pp_ch_now = (uint8_t)pp_chord_for(PP_MED, b);
    nx = b + 1u < 4u + PP_NB ? b + 1u : b;
    if (b >= 4u && l == 6u && !last)         /* (before a join: its root, in the key we are still in) */
        pp_ch_next = (uint8_t)pp_root_ix((int32_t)PP_CH[PP_MJCH[m]][0] + PP_MJKEY[m] - PP_MKEY[m], pp_ch_now);
    else if (hold == 1u) {                   /* (in a join: the next song's first root, in the join's key) */
        uint32_t c = pp_chord_for(PP_MED, nx);
        pp_ch_next = (uint8_t)pp_root_ix((int32_t)PP_CH[c][0] + PP_MKEY[m + 1u] - PP_MJKEY[m], c);
    } else
        pp_ch_next = (uint8_t)pp_chord_for(PP_MED, nx);
    pp_phr = (uint8_t)(l & 3u);
    pp_sec = 1u;
    pp_final = 0u;
    eo_ppglide = 0u;
    pp_build = (uint8_t)(hold == 1u ? 2u : 0u);   /* (a join: the fill builds through the whole second half) */
    pp_fill = (uint8_t)(b >= 4u && hold < 2u && (l == 3u || l == 7u));
    eo_pplvl = PP_MBAND[m];
    if (hold == 0u)
        pp_beat_per = PP_PER[PP_MBAND[m]];
    pp_mper_to = hold == 1u ? PP_PER[PP_MBAND[m + 1u]] : pp_beat_per;
    if (hold == 1u || hold == 2u)
        pp_md_join_n++;
    if (ks != pp_keysemi) {
        pp_keysemi = ks;
        eo_keymul = ks ? fm_exp2f((float)ks / 12.0f) : 1.0f;
        pp_key_n++;
    }
}
static void pp_tick_bar(void)                /* the beat has started a bar: set its chord, the next chord, and where it is in the song */
{
    uint32_t lis = 2u * PP_CYC[pp_lvl], b = pp_tbar, sc = b >= lis ? b - lis : 0u;
    if (pp_lvl == PP_MED) {
        if (b < lis + PP_NB) {
            pp_med_bar(b);
        } else {                             /* the end: the band stops on the downbeat after the last bar */
            pp_btbar = 255u;
            pp_ch_now = PP_NCH;
        }
        return;
    }
    if (pp_lvl == 17u) {                     /* Level 18: each bar names its own key (G, the climb, then a half step up) */
        int32_t ks, nks, tr;
        uint32_t fg, m, nx, nch;
        pp_mhold = 0u;
        eo_md_k = 1.0f;
        pp_band = 17u;
        pp_btbar = (uint8_t)b;
        if (b >= lis + PP_NB)
            return;
        if (b == 0u) {
            eo_tw_fig = 22u;                 /* (a figure with no notes, so nothing stale plays) */
            eo_tw_rs_trig++;                 /* (the band's synth starts clean) */
        }
        pp_ch_now = (uint8_t)pp_th_chord(b, &ks, &fg, &tr, &m);
        nx = b + 1u < lis + PP_NB ? b + 1u : b;
        nch = pp_th_chord(nx, &nks, &fg, &tr, &m);
        pp_ch_next = (uint8_t)pp_root_ix((int32_t)PP_CH[nch][0] + nks - ks, nch);   /* (the next bar's root, in the key we are in) */
        pp_phr = (uint8_t)(b & 3u);
        pp_sec = (uint8_t)(b < lis ? 0u : sc < 8u ? 0u : sc < 16u ? 1u : sc < 24u ? 2u : 3u);
        pp_final = 0u;
        eo_ppglide = 0u;
        pp_build = 0u;
        pp_fill = 0u;
        eo_pplvl = 17u;
        if (ks != pp_keysemi) {
            pp_keysemi = ks;
            eo_keymul = ks ? fm_exp2f((float)ks / 12.0f) : 1.0f;
            pp_key_n++;
        }
        return;
    }
    pp_mhold = 0u;
    eo_md_k = 1.0f;
    pp_band = pp_lvl;
    pp_btbar = (uint8_t)b;
    if (b >= lis + PP_NB)
        return;
    pp_ch_now = (uint8_t)pp_chord_for(pp_lvl, b);
    pp_ch_next = (uint8_t)pp_chord_for(pp_lvl, b + 1u < lis + PP_NB ? b + 1u : b);   /* (the last bar points at nothing) */
    pp_phr = (uint8_t)(b & 3u);
    pp_sec = (uint8_t)(b < lis ? 0u : sc < 8u ? 0u : sc < 16u ? 1u : sc < 20u ? 2u : 3u);
    pp_final = 0u;
    eo_ppglide = (uint8_t)(pp_sec == 2u);
    /* a sixteenth-note drum fill ramps into the downbeat at the end of a section (bars 8, 16, 20) and out of the round (bar 24: the stream cuts to the card), and at bars 4 and 12 once the lift is on: here and there, not every change */
    pp_build = (uint8_t)(pp_lvl == 1u && b >= lis ? (sc == 6u ? 1u : sc == 7u ? 2u : 0u) : 0u);
    pp_fill = (uint8_t)(b >= lis && (sc == 7u || sc == 15u || sc == 19u || sc == 23u || sc == PP_NB - 1u || (pp_emb >= 2u && (sc == 3u || sc == 11u))));
}
static volatile uint32_t pp_stab_n;          /* the chord stabs struck so far (the tests count them) */
static volatile uint32_t pp_mel_n;           /* the melody notes played since this level began (the tests count them) */
static volatile uint32_t pp_bed_n;           /* how many notes the sound check's bed has played (the tests count them) */
static void pp_bed(uint32_t e)               /* one eighth of the sound check's bed (0..7 in a bar) */
{
    static const int8_t BASS[8] = {0, -1, 7, 12, -1, 0, 7, -1};    /* the root and the fifth, hopping */
    static const int8_t BLOOP[8] = {-1, -1, -1, 79, -1, -1, 72, 84};
    if (BASS[e] >= 0) {
        eo_bass_note = 36 + BASS[e];
        eo_bass_vel = e == 0u ? 0.85f : 0.6f;
        eo_bass_trig++;
        pp_bed_n++;
    }
    if (e & 1u) {
        eo_brush_vel = 0.32f;
        eo_brush_trig++;
    }
    (void)BLOOP;                             /* (the bloops were Van's chirp voice: it sounded like him talking, so the bed no longer uses it) */
}
/* Level 1 (lo-fi): the drums sit a little behind the beat, each hit a few ms off by its own fixed amount, like a hand on an MPC. The beat and the chord changes never move: only the sounds are late. */
static uint8_t pp_legacy;                  /* test only: 1 puts Level 1 back on the old 90 bpm grid with no swing, so the older scripts' bar timings still hold */
static uint8_t pp_lag_k, pp_lag_s, pp_lag_h, pp_lag_last;
static float pp_lag_sv, pp_lag_hv;
#define PP_SWING 22u                         /* the odd eighths of Level 1 come this many ms late (the bar still lands on the grid) */
static uint32_t pp_hash(uint32_t x)          /* a fixed scramble of a step number: the same looseness every time, so the test can count on it */
{
    x *= 2654435761u;
    x ^= x >> 15;
    x *= 2246822519u;
    return x ^ (x >> 13);
}
static const uint8_t PP_EXT[14][3] = {{11, 2, 9}, {7, 11, 2}, {4, 7, 2}, {5, 9, 4}, {0, 4, 7}, {2, 9, 2}, {2, 6, 2}, {9, 9, 9}, {0, 4, 0}, {10, 2, 10}, {7, 10, 7}, {9, 0, 9}, {4, 4, 4}, {2, 9, 2}};   /* the 7th, the 9th and a colour tone (13th, or the 11th for the minor chords) of C, Am, F, G, Dm */
static void pp_lofi_ext(uint32_t emb, uint32_t bm)   /* the jazz notes over the stab: a 7th first, then the 9th, then the colour tone, as the arrangement grows. They sit above the triad, never under the root. */
{
    uint32_t ch = pp_ch_now, r, j;
    for (j = 0; j < 3u; j++)
        eo_xnote[j] = -1;
    if (bm || ch >= PP_NCH)
        return;
    r = PP_CH[ch][0];
    if (emb >= 1u) {
        int32_t n = PP_OCT + (int32_t)PP_EXT[ch][0];
        if (n < PP_OCT + (int32_t)r + 9)
            n += 12;
        eo_xnote[0] = n;
    }
    if (emb >= 2u)
        eo_xnote[1] = PP_OCT + 12 + (int32_t)PP_EXT[ch][1];
    if (emb >= 3u)
        eo_xnote[2] = PP_OCT + 12 + (int32_t)PP_EXT[ch][2];
}
static void pp_lofi_pad(uint32_t step)       /* the floating pad that arrives with the repeat (bar 9 of 24): the root and a fifth high up, and a third voice that walks the scale with passing tones, never leaving the chord for long */
{
    static const uint8_t FIG[2][8] = {{8, 0, 0, 0, 6, 0, 5, 0}, {4, 0, 0, 5, 6, 0, 7, 0}};
    uint32_t ch = pp_ch_now, r, si, k = FIG[pp_btbar & 1u][step];
    if (ch >= PP_NCH)
        return;
    r = PP_CH[ch][0];
    si = pp_sidx(r);
    if (step == 0u) {
        eo_padnote[0] = 84 + (int32_t)r;
        eo_padnote[1] = 79 + (int32_t)r;
    }
    if (k) {
        uint32_t ix = si + k;
        if (ix > 13u)
            ix = 13u;
        eo_padnote[2] = 72 + (int32_t)PP_SCALE[ix];
    }
}
/* Level 1's tune, in the spirit of Satie's Gymnopedies: slow, spare, a little wistful, over the C and Dm bars. Four phrases of two bars (C bar, Dm bar), one every four bars. Numbers are scale steps up from the chord's root, 0 lets the last note ring. A few notes leave the chord for a moment (the 6th over C, the 6th over Dm) and come back. */
static const uint8_t PP_LMEL[4][2][8] = {
    {{5, 0, 0, 0, 3, 0, 0, 0}, {3, 0, 0, 0, 2, 0, 1, 0}},
    {{5, 0, 0, 0, 7, 0, 0, 0}, {5, 0, 0, 0, 4, 0, 3, 0}},
    {{3, 0, 0, 0, 5, 0, 6, 0}, {7, 0, 0, 0, 5, 0, 0, 0}},
    {{6, 0, 0, 0, 5, 0, 0, 0}, {3, 0, 0, 0, 2, 0, 0, 0}}};
/* Level 2's tune: a four-bar hook over C F C F, a call and then an answer that comes home (the same hook every phrase, so it sticks), and a variation for the second half of the repeat. Scale steps from the chord's root; 0 rings on. */
static const uint8_t PP_PMEL[2][4][8] = {
    {{5, 0, 0, 6, 5, 0, 3, 0}, {3, 0, 5, 0, 3, 0, 0, 0}, {5, 0, 0, 6, 5, 0, 8, 0}, {6, 0, 5, 0, 3, 0, 1, 0}},
    {{8, 0, 0, 6, 5, 0, 6, 8}, {5, 0, 6, 0, 8, 0, 0, 0}, {8, 0, 0, 6, 5, 0, 3, 5}, {6, 0, 5, 3, 5, 0, 1, 0}}};
static const uint8_t PP_PGL[4] = {0x08, 0x04, 0x40, 0x44};   /* Level 2's tune slides into a few chosen notes (steps of each hook bar): the 6th in the call, the leap up to the C, the way home */
static volatile uint32_t pp_glide_n;         /* the melody notes that slid into place so far (the tests count them) */
static const uint8_t PP_BASSB[8] = {1, 2, 0, 1, 2, 3, 5, 6};   /* Level 2's bass for the second half of the song: a syncopated root and octave, then the fifth, in place of the steady root-octave pumping */
/* ---- Level 3 (funk): P-Funk. A rubbery synth bass is the centre; a nasal clav chops around it; synth brass answers and hits together with everything; a spacey pad and a filter sweep wander. Sixteenths: a bar has 16 positions, the even ones fall on the eighth ticks, the odd ones half an eighth later. ---- */
/* the bass, a bar a line (the chords go C G C G): 0 rest, 1 root, 2 octave up (slides in), 3 fifth, 4 third, 5 sixth, 6 fourth, 7 the ninth up high (slides in), 8 a note leading to the next root (slides in), 9 a muted ghost note. First set: the first half of the song, second: the repeat. */
static const uint8_t PP_FB[2][4][16] = {
    {{1, 0, 0, 2, 0, 0, 1, 9, 0, 0, 3, 5, 0, 0, 12, 0}, {1, 0, 0, 2, 0, 0, 1, 9, 0, 0, 3, 0, 5, 0, 12, 0}, {1, 0, 0, 2, 0, 0, 1, 9, 0, 0, 3, 5, 0, 0, 12, 0}, {1, 0, 0, 2, 0, 0, 1, 9, 0, 0, 3, 5, 6, 0, 4, 12}},
    {{1, 0, 0, 2, 0, 9, 1, 0, 0, 0, 3, 5, 0, 13, 12, 0}, {1, 0, 0, 2, 0, 0, 1, 9, 0, 3, 0, 5, 0, 0, 12, 0}, {1, 0, 0, 2, 0, 9, 1, 0, 0, 0, 3, 5, 0, 13, 12, 0}, {1, 0, 0, 2, 0, 0, 1, 9, 7, 0, 3, 5, 6, 0, 4, 12}}};
/* the drums, a bar a line, a bit a sixteenth: the kick locks with the bass's hits (1, the a of 1, the and of 3), the snare is a dry backbeat on 2 and 4, and its ghost notes sit in the gaps */
static const uint16_t PP_FKK[2][4] = {{0x0409, 0x0409, 0x0409, 0x0449}, {0x0449, 0x0409, 0x0449, 0x0449}};
/* the clav's chops (a bit a position), and the brass's stabs; a bar a line, then the repeat's */
static const uint16_t PP_FCL[2][4] = {{0x9124, 0x3224, 0x9124, 0xB244}, {0x3324, 0x3224, 0x3324, 0xB244}};
static const uint16_t PP_FBR[2][4] = {{0x4000, 0x1100, 0x4000, 0x1440}, {0x5440, 0x1110, 0x4040, 0x1444}};
/* the lead (scale steps from the chord's root, 0 rings on, R_ rests), the steps that slide into their note, and the steps that scoop up into it */
static const uint8_t PP_FMEL[2][4][8] = {
    {{5, 0, 0, 6, 5, 0, 3, R_}, {R_, R_, R_, R_, 3, 5, 8, 0}, {5, 0, 0, 6, 5, 0, 8, 0}, {R_, R_, 3, 0, 5, 0, R_, R_}},
    {{8, 0, 6, 5, 0, 3, 5, R_}, {R_, 3, 0, 5, R_, 8, 0, R_}, {8, 0, 6, 5, 3, 0, 5, 6}, {R_, R_, 5, 0, 8, 0, 9, 0}}};
static const uint8_t PP_FGL[2][4] = {{0x08, 0x00, 0x40, 0x00}, {0x04, 0x00, 0x88, 0x10}};
static const uint8_t PP_FSC[2][4] = {{0x00, 0x10, 0x00, 0x04}, {0x00, 0x22, 0x00, 0x04}};
static volatile uint32_t pp_fk_ex_n;         /* Level 3: the extras (dive-bombs, claps, vocoder hits) so far */
static volatile uint32_t pp_fk_bs_n, pp_fk_sl_n, pp_fk_cl_n, pp_fk_br_n, pp_fk_hit_n, pp_fk_pd_n;   /* bass notes, slides, clav chops, brass stabs, ensemble hits, pad chords so far (the tests count them) */
static void pp_funk_pos(uint32_t pos)        /* one sixteenth of Level 3 (pos 0..15 in the bar): the bass, the clav, the brass, the pad and the sweep, and the sixteenth drums */
{
    uint32_t emb = pp_emb, bm = (pp_sec == 2u) || pp_thin_on, bar = pp_btbar & 3u, v = pp_sec >= 1u ? 1u : 0u, e, r, nr, code, j;
    int32_t n = -1;
    float vel = 0.8f, len = 0.2f;
    uint8_t slide = 0u;
    uint32_t drop;
    if (pp_ch_now >= PP_NCH || pp_btbar >= 2u * PP_CYC[2] + PP_NBB)
        return;
    r = PP_CH[pp_ch_now][0];
    nr = pp_ch_next < PP_NCH ? PP_CH[pp_ch_next][0] : r;
    e = (uint32_t)(pp_fill && !bm && emb >= 2u && pp_btbar >= 2u * PP_CYC[2]);   /* an ensemble bar: a break, then the hits together on the last two eighths */
    drop = (uint32_t)(!bm && !e && emb >= 1u && pp_btbar >= 2u * PP_CYC[2] ? ((bar == 1u && pos >= 12u) ? 1u : (bar == 2u && pos >= 8u && pos < 12u) ? 2u : (v == 0u && bar == 0u && pos >= 8u && pos < 12u) ? 3u : 0u) : 0u);   /* a drop-out beat: 1 the last beat of a phrase's second bar, everything but the bass and the drums stops; 2 the third beat of its third bar, the bass stops and the rest play on */
    if (e && pos == 8u) {                    /* a dive-bomb falls through the break */
        eo_dv_trig++;
        pp_fk_ex_n++;
    }
    if (e && pos > 8u && pos != 12u && pos != 14u) {   /* (the break: everything stops) */
        return;
    }
    if (emb >= 2u && !bm && drop != 1u && (pos == 4u || pos == 12u)) {   /* handclaps with the backbeat */
        eo_clap_vel = pos == 4u ? 0.8f : 0.95f;
        eo_clap_trig++;
        pp_fk_ex_n++;
    }
    if (emb >= 2u && !bm && drop != 1u && v == 1u && bar == 2u && (pos == 0u || pos == 2u)) {   /* the vocoder chant: "funk, funk" on the one */
        eo_vc_note = 48 + (int32_t)r;
        eo_vc_vow = pos == 0u ? 3u : 1u;
        eo_vc_trig++;
        pp_fk_ex_n++;
    }
    if (pos == 4u && bar == 3u && !bm && !e) {   /* the last bar of every four: a long synth line scoops in on beat 2 and sings on with a deep vibrato (the vamp's Bernie Worrell moment) */
        eo_mg_note = 72 + (int32_t)((r + 7u) % 12u);
        eo_mg_ms = 5u * (uint32_t)pp_beat_per + (uint32_t)pp_beat_per / 2u;
        eo_mg_depth = pp_btbar < 2u * PP_CYC[2] ? 2.6f : 1.0f;   /* the vamp's line (the first, about 8 seconds in) bends almost a semitone each way */
        eo_mg_trig++;
        pp_mg_n++;
    }
    if (pos == 0u) {                         /* the sweep and the pad follow the phrase */
        eo_fk_soup = (uint8_t)(pp_sec == 2u);
        eo_fk_sw = bm ? 0.55f + 0.1f * (float)bar : 0.10f + 0.07f * (float)bar + (emb >= 3u ? 0.25f : 0.0f);
        if (!pp_thin_on && (emb >= 3u || pp_sec == 2u) && (bar < 2u || pp_sec == 2u)) {   /* (the pad sits out the second half of each phrase: air for the rest) */
            eo_fk_pd[0] = 60 + (int32_t)r;
            eo_fk_pd[1] = 67 + (int32_t)r;
            eo_fk_pd[2] = 64 + (int32_t)r;
            eo_fk_pd_vol = pp_sec == 2u ? 1.3f : 0.9f;
            pp_fk_pd_n++;
        } else {
            eo_fk_pd_vol = 0.0f;
        }
    }
    if (drop == 1u)
        eo_fk_pd_vol = 0.0f;
    code = PP_FB[v][bar][pos];
    if (drop == 2u)
        code = 0u;
    if (bm)                                  /* the bridge (and a bar the help ladder thins): long notes that slide */
        code = pos == 0u ? 10u : pos == 8u ? 11u : pos == 14u ? 8u : 0u;
    if (e)
        code = pos <= 8u ? code : pos == 12u ? 1u : 2u;
    switch (code) {
    case 1: n = 36 + (int32_t)r; vel = pos == 0u ? 1.0f : 0.85f; len = pos == 0u ? 0.30f : 0.12f; break;
    case 2: n = 48 + (int32_t)r; vel = 0.8f; len = 0.16f; slide = 1u; break;
    case 3: n = 43 + (int32_t)r; vel = 0.8f; len = 0.12f; break;
    case 4: n = 40 + (int32_t)r; vel = 0.75f; len = 0.14f; break;
    case 5: n = 45 + (int32_t)r; vel = 0.75f; len = 0.14f; slide = 1u; break;
    case 6: n = 41 + (int32_t)r; vel = 0.7f; len = 0.14f; break;
    case 7: n = 50 + (int32_t)r; vel = 0.7f; len = 0.14f; slide = 1u; break;
    case 8: n = 36 + (int32_t)nr - (nr == 0u ? 1 : 2); vel = 0.7f; len = 0.11f; slide = 1u; break;
    case 9: n = 36 + (int32_t)r; vel = 0.3f; len = 0.06f; break;
    case 13: n = 48 + (int32_t)r; vel = 0.85f; len = 0.07f; break;   /* an octave pop */
    case 12: n = 36 + (int32_t)nr; vel = 0.95f; len = pos == 15u ? 0.12f : 0.26f; break;   /* the anticipation: the next chord's root, a sixteenth or two early */
    case 10: n = 36 + (int32_t)r; vel = 0.9f; len = 0.50f; break;
    case 11: n = 43 + (int32_t)r; vel = 0.8f; len = 0.42f; slide = 1u; break;
    default: break;
    }
    if (n >= 0) {
        if (!(pos & 1u) && pp_gon && pp_key_note >= 0 && !bm && code >= 1u && code <= 3u) {   /* your groove: the bassist plays your note on the same hits */
            n = 36 + ((pp_key_note - pp_keysemi) % 12 + 12) % 12 + (code == 2u ? 12 : code == 3u ? 7 : 0);
            vel = vel * 1.15f > 1.0f ? 1.0f : vel * 1.15f;
            pp_pluck_n++;
        }
        eo_bass_note = n;
        eo_bass_vel = vel;
        eo_bass_len = len;
        eo_bass_slide = slide;
        eo_bass_trig++;
        pp_fk_bs_n++;
        if (slide)
            pp_fk_sl_n++;
    }
    if (emb >= 1u && !bm && !(drop & 1u) && (((PP_FCL[v][bar] >> pos) & 1u) || (e && (pos == 12u || pos == 14u)))) {   /* the clav: chops in the gaps of the bass; the answering bars voice the chord a little differently */
        uint32_t hj = pp_hash(pp_btbar * 16u + pos);
        for (j = 0; j < 3u; j++)
            eo_fk_cl[j] = PP_OCT + 12 + (int32_t)PP_CH[pp_ch_now][(bar & 1u) ? (j + 1u) % 3u : j] + ((bar & 1u) && j == 2u ? 12 : 0);
        eo_fk_cl_vel = e ? 1.0f : (pos & 3u) == 3u ? 0.45f : pos == 15u ? 0.95f : (hj & 1u) ? 0.8f : 0.65f;
        eo_fk_cl_trig++;
        pp_fk_cl_n++;
    }
    if (emb >= 2u && !bm && !(drop & 1u) && (((PP_FBR[v][bar] >> pos) & 1u) || (e && (pos == 12u || pos == 14u)))) {   /* the brass: stabs that answer the lead, and the ensemble hits */
        for (j = 0; j < 3u; j++)
            eo_fk_br[j] = PP_OCT + (int32_t)PP_CH[pp_ch_now][j];
        eo_fk_br_vel = e ? 1.0f : 0.85f;
        eo_fk_br_len = (pos == 14u || e) ? 0.15f : 0.07f;
        eo_fk_br_trig++;
        pp_fk_br_n++;
        if (e)
            pp_fk_hit_n++;
    }
    {   /* the drums: a tight kick, a dry backbeat a touch late (the laid-back pocket), and closed hats on every sixteenth */
        uint32_t kk = bm ? 0x0101u : PP_FKK[v][bar], sn = bm ? 0x0100u : 0x1010u, fl = pp_fill && !e && !bm;
        float sv = 0.85f, hv;
        if (e && pos > 8u)
            kk = (pos == 12u || pos == 14u) ? 1u << pos : 0u, sn = kk;
        if (fl && pos >= 12u) {              /* a short fill: the snare climbs the last four sixteenths */
            sn |= 1u << pos;
            sv = pos == 12u ? 0.85f : pos == 13u ? 0.5f : pos == 14u ? 0.65f : 0.8f;
        }
        if ((kk >> pos) & 1u)
            eo_step_trig++;
        if ((sn >> pos) & 1u) {
            pp_lag_sv = e ? 0.95f : sv;
            pp_lag_s = 9u;
        } else if (!bm && !e && emb >= 1u && (pos == 7u || pos == 9u || pos == 15u)) {   /* ghost snares */
            pp_lag_sv = pos == 7u ? 0.17f : 0.13f;
            pp_lag_s = 9u;
        }
        if (bm) {                            /* the bridge: half time, a hat on the eighths */
            if (!(pos & 1u)) {
                eo_brush_vel = 0.2f;
                eo_brush_open = 0u;
                eo_brush_trig++;
            }
        } else if (!(e && pos > 8u)) {
            hv = (pos & 3u) == 0u ? 0.30f : (pos & 3u) == 2u ? 0.22f : 0.12f;
            eo_brush_open = (uint8_t)(pos == 14u && !fl);   /* an open hat on the and of 4 */
            eo_brush_vel = eo_brush_open ? 0.40f : hv;
            eo_brush_trig++;
        }
    }
}
static volatile uint32_t pp_rg_hn_n;          /* Level 4: the horn notes so far */
static volatile uint32_t pp_rg_sk_n, pp_rg_og_n, pp_rg_thr_n, pp_rg_spr_n;   /* Level 4: the skanks, the organ bubbles and the dub throws so far (the tests count them) */
static volatile uint32_t pp_rk_sy_n;
static volatile uint8_t pp_rk_stop;           /* Level 5: 1 in the last two beats of a verse: the band stops dead on beat 3 (the chord left ringing) and the guitar taps a run alone into the downbeat */
static volatile uint32_t pp_rk_gt_n, pp_rk_tap_n, pp_rk_cr_n;   /* Level 5: guitar plucks, tapped runs, crashes so far */
/* the solo over the bridge, a sixteenth a step, four bars: a bend and a falling run; picked-fast repeats up high; a run up the neck; a bend to the top, held with a wide vibrato, then a dive-bomb.
 * 0 the note rings on; -1 a rest; above 200: the note (minus 200) bent up into; above 100: the note (minus 100) dived down from */
static const int16_t PP_SOLO[4][16] = {
    {274, 0, 0, 0, 84, 81, 79, 76, 81, 79, 76, 74, 79, 76, 74, 72},
    {84, 81, 84, 81, 86, 81, 86, 81, 88, 84, 88, 84, 86, 84, 81, 79},
    {67, 69, 71, 74, 76, 79, 81, 83, 86, 88, 91, 88, 86, 83, 86, 88},
    {291, 0, 0, 0, 0, 0, 0, 0, 0, 0, 191, 0, 0, 0, -1, 0}};
static volatile uint32_t pp_rk_so_n;          /* Level 5: solo notes so far */
static void pp_rock_solo(uint32_t pos)       /* one sixteenth of the solo (the bridge of Level 5) */
{
    uint32_t lis = 2u * PP_CYC[4], sc;
    int16_t v;
    if (pp_btbar >= lis && !pp_thin_on && pp_emb >= 1u && pp_ch_now < PP_NCH) {   /* the synth riff (The Cars): bouncing octaves on beats 3 and 4, in the second half of the repeat and in the last verse */
        uint32_t b = pp_btbar - lis;
        if (0 && ((b >= 12u && b <= 14u) || (b >= 20u && b <= 22u)) && pos >= 8u) {   /* (taken out: the hard-sync sound is saved for a harder, big-beat level) */
            static const int8_t RF[8] = {24, 12, 19, 12, 24, -1, 16, 19};
            int8_t q = RF[pos - 8u];
            if (q >= 0) {
                int32_t r = 48 + (int32_t)PP_CH[pp_ch_now][0];
                eo_rk_sy_note = r + (q == 16 ? 12 + (int32_t)((PP_CH[pp_ch_now][1] + 12u - PP_CH[pp_ch_now][0]) % 12u) : q);
                eo_rk_sy_trig++;
                pp_rk_sy_n++;
            }
        }
    }
    if (pp_btbar < lis || pp_sec != 2u || pp_thin_on)
        return;
    sc = pp_btbar - lis;
    if (sc < 16u || sc > 19u)
        return;
    v = PP_SOLO[sc - 16u][pos];
    if (v == 0)
        return;
    eo_rk_so_fl = (uint8_t)(v > 200 ? 1u : v > 100 ? 2u : 0u);
    eo_rk_so_note = v < 0 ? -1 : v > 200 ? v - 200 : v > 100 ? v - 100 : v;
    eo_rk_so_trig++;
    if (v > 0)
        pp_rk_so_n++;
}
/* Level 7's bass riff (an original Dorian ostinato, semitones above the chord's root; -1 a rest), an eighth a step; the second row leads to the next chord */
static const int8_t PP_STB[2][8] = {{0, -1, 7, 10, 12, 10, 7, 5}, {0, -1, 7, 10, 12, -1, 10, 7}};
/* the Rhodes solo (the repeat), a sixteenth a step, MIDI notes: 0 rings on, -1 lets go. Dm, G, Dm, G; the fifth row ends it */
static const int8_t PP_STSO[5][16] = {   /* phrases, not arpeggios: a note struck again and again, then a run down the Dorian scale (the figure liked at 34 s, worked through the solo) */
    {81, -1, 81, -1, 81, 79, 77, 74, 77, -1, 77, -1, 74, 0, 0, -1},
    {77, -1, 77, -1, 77, 74, 72, 69, 72, -1, 72, -1, 69, 0, 0, -1},   /* (over G the solo keeps to D minor's pentatonic, D F G A C, no B: it stays moody) */
    {86, -1, 86, -1, 84, 81, 77, 74, 81, -1, 79, -1, 77, -1, 74, 0},
    {81, 77, 79, 76, 77, 74, 76, 72, 74, 0, 0, 0, 0, 0, -1, 0},   /* (a Manzarek-style fall: down a third, up a step, down a third, up a step, A F G E F D E C, resolving on D) */
    {79, -1, 79, -1, 77, 74, 72, 0, 74, 0, 0, 0, 0, 0, -1, 0}};
static volatile uint32_t pp_st_rh_n, pp_st_so_n, pp_st_th_n;   /* Level 7: Rhodes chords, solo notes, thunderclaps so far */
static void pp_storm_pos(uint32_t pos)       /* one sixteenth of Level 7 (storm): the bass riff, the Rhodes (comping, a falling lick, the solo), the weather */
{
    uint32_t lis = 2u * PP_CYC[6], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, brk = (uint32_t)(pp_sec == 2u && !pp_thin_on), e8 = pos >> 1, k;
    int32_t r;
    eo_st_rain = 0u;                         /* (no rain or thunder: taken out) */
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB)
        return;
    r = 36 + (int32_t)((PP_CH[ch][0] + 10u) % 12u) - 10;   /* the bass: D2, G1 */
    r = r < 31 ? r + 12 : r;
    if (0) {                                 /* (thunder: taken out) */
        eo_st_th_v = pp_btbar == lis + 16u ? 1.0f : 0.6f;
        eo_st_th_trig++;
        pp_st_th_n++;
    }
    if ((pos & 1u) == 0u) {                  /* the bass riff, on the eighths */
        int8_t q = PP_STB[(pp_btbar & 1u)][e8];
        if (q >= 0) {
            eo_bass_note = r + q;
            eo_bass_vel = e8 == 0u ? 0.9f : 0.7f;
            eo_bass_trig++;
        }
    }
    {   /* the Rhodes: close voicings around middle C (rootless sevenths that move by step) */
        int32_t t3 = 60 + (int32_t)((PP_CH[ch][1] + 12u - 0u) % 12u), t5 = 60 + (int32_t)(PP_CH[ch][2] % 12u), t7 = 60 + (int32_t)((PP_CH[ch][0] + 10u) % 12u);
        uint32_t len = 0u;
        float v = 0.0f;
        if (brk) {                           /* the storm: one long chord a bar, the tremolo throbbing through the rain */
            if (pos == 0u) {
                len = (uint32_t)pp_beat_per * 8u * 44u;
                v = 0.8f;
            }
        } else if (sc >= 8u && sc < 16u && pp_btbar >= lis) {   /* (the solo: the comping thins to one chord a bar) */
            if (pos == 0u) {
                len = (uint32_t)pp_beat_per * 3u * 44u;
                v = 0.55f;
            }
        } else if (pp_btbar < 2u) {          /* (the song builds: the first two bars are the bass and the ride alone) */
        } else if (pp_btbar < lis) {          /* (then the Rhodes comes in, one chord a bar) */
            if (pos == 0u) {
                len = (uint32_t)pp_beat_per * 6u * 44u;
                v = 0.7f;
            }
        } else if (pos == 0u || pos == 6u || pos == 12u) {   /* comping: 1, the and of 2, 4 */
            len = (uint32_t)pp_beat_per * (pos == 0u ? 3u : 1u) * 44u;
            v = pos == 0u ? 0.85f : 0.6f;
        }
        if (len) {
            static const int8_t VO[5][4] = {{64, 67, 71, -1}, {64, 67, 72, -1}, {65, 69, 72, -1}, {65, 71, 74, -1}, {65, 69, 72, -1}};   /* (draft 2) close rootless voicings that move by step: Dm7 F A C, G7 F B D, F F A C */   /* close voicings that move by step: Dm7 F A C, G7 F B D (F holds, A to B, C to D), F F A C, C E G B, Am E G C */
            (void)t3;
            (void)t5;
            (void)t7;
            for (k = 0; k < 4u; k++)          /* (the same voicing all through) */
                eo_st_rh[k] = VO[ch][k];
            eo_st_rh_v = v;
            eo_st_rh_len = len;
            eo_st_rh_trig++;
            pp_st_rh_n++;
        }
    }
    if (pp_btbar >= lis && sc >= 8u && sc < 16u && !pp_thin_on) {   /* the Rhodes solo, through the repeat */
        static const int8_t SM[8] = {0, -1, -1, 3, -1, 1, -1, 4};   /* the solo's eight bars: a phrase, space, space, the fall (down a third, up a step), space, a phrase, space, the ending (no phrase twice) */
        int8_t row = SM[sc - 8u], q = row < 0 ? (pos == 0u ? -1 : 0) : PP_STSO[row][pos];
        if (q != 0) {
            eo_st_so = q < 0 ? -1 : q;
            eo_st_so_trig++;
            if (q > 0)
                pp_st_so_n++;
        }
    } else if (!brk && (pos & 1u) == 0u && pp_btbar >= lis && ((sc >= 4u && sc < 6u) || sc >= 20u)) {   /* the hook: first when the band is all in (bars 5 and 6), then again for the last verse (home again). It used to play every two bars from the very start (the listening rounds too): the minor third repeated, then down to the root; then a long low G for the G bar. An anchor for your ear */
        static const int8_t HK[2][8] = {{77, 77, 77, 77, 74, 0, 0, -1}, {67, 0, 0, 0, 0, 0, -1, 0}};   /* F F F F D: the minor third, repeated, then down to the root (it lands on D) */
        int8_t q = HK[pp_btbar & 1u][e8];
        if (q != 0) {
            eo_st_so = q < 0 ? -1 : q;
            eo_st_so_trig++;
        }
    } else if (eo_st_so >= 0 && pos == 0u) {
        eo_st_so = -1;
        eo_st_so_trig++;
    }
    if (pos == 8u && !brk && (pp_btbar & 1u) && pp_btbar >= lis && (pp_hash(pp_btbar + 31u) & 1u)) {   /* now and then the brush is rubbed round the head, swelling into the next downbeat (it breathes) */
        eo_st_sw_len = (uint32_t)pp_beat_per * 4u * 441u / 10u;
        eo_st_sw_trig++;
    }
    (void)k;
}
/* Level 9's flute (MIDI; 0 rings on, -1 lets go), an eighth a step, over C, D7, Dm, G7: the same little figure climbs with the chords, then falls home */
static const int8_t PP_BNFL[4][8] = {{76, 0, 0, 79, 0, 0, 77, 76}, {78, 0, 0, 81, 0, 0, 79, 78}, {77, 0, 0, 81, 0, 0, 79, 77}, {79, 0, 77, 0, 74, 0, 71, 0}};
static volatile uint32_t pp_bn_gt_n, pp_bn_fl_n, pp_bn_rim_n, pp_bn_rich_n;   /* Level 9: guitar plucks, flute notes, rim clicks, the rich voicings struck so far */
static void pp_bossa_pos(uint32_t pos)       /* one sixteenth of Level 9 (bossa): the guitar's batida, the clave, the shaker, the flute */
{
    uint32_t lis = 2u * PP_CYC[8], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, e8 = pos >> 1, k, ev = (pos & 1u) == 0u;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB)
        return;
    pp_d7 = (uint8_t)(ch == 4u && (pp_btbar & 3u) == 1u && pp_sec != 2u);   /* (the second bar of the four: D7) */
    if (ev && ((pp_btbar & 1u) == 0u ? (e8 == 0u || e8 == 3u || e8 == 6u) : (e8 == 2u || e8 == 5u)) && pp_btbar >= 2u) {   /* the bossa clave on the rim: 1, the and of 2, 4 | 2, the and of 3 */
        eo_bn_rim_trig++;
        pp_bn_rim_n++;
    }
    eo_bn_sh_v = (pos & 3u) == 2u ? 0.9f : (pos & 1u) ? 0.35f : 0.55f;   /* the shaker: every sixteenth, the off-beats leaning */
    eo_bn_sh_trig++;
    if (ev && ((pp_btbar & 1u) == 0u ? (e8 == 0u || e8 == 3u || e8 == 5u) : (e8 == 2u || e8 == 4u || e8 == 7u))) {   /* the guitar: the chord plucked on a syncopated two-bar figure */
        static const int8_t VB[5][4] = {{64, 67, 71, -1}, {64, 67, 72, -1}, {64, 69, 72, -1}, {65, 71, 74, -1}, {65, 69, 72, -1}};   /* plain sevenths, rootless: Cmaj7 E G B, Fmaj7 E A C, G7 F B D, Dm7 F A C */
        static const int8_t VR[5][4] = {{64, 67, 71, 74}, {64, 67, 72, 76}, {64, 67, 69, 72}, {65, 69, 71, 76}, {65, 69, 72, 76}};   /* richer: Cmaj9 E G B D, Fmaj9 E G A C, G13 F A B E, Dm9 F A C E */
        uint32_t rich = (uint32_t)(pp_btbar >= lis && pp_emb >= 2u && !pp_thin_on);   /* (like Level 1: the colours come in as you play well) */
        for (k = 0; k < 4u; k++)
            eo_bn_gt[k] = rich ? VR[ch == 13u ? 3u : ch][k] : VB[ch == 13u ? 3u : ch][k];
        if (pp_d7) {                         /* D7 (plain F# A C; rich D9: F# A C E) */
            eo_bn_gt[0] = 66;
            eo_bn_gt[1] = 69;
            eo_bn_gt[2] = 72;
            eo_bn_gt[3] = rich ? 76 : -1;
        }
        eo_bn_gt_v = e8 == 0u ? 0.9f : 0.7f;
        {                                /* the palm: the first chord of a bar rings open, the plucks after it are muted, more or less as the phrase goes (the last bar of four opens up) */
            float m = e8 == 0u ? 0.15f : 0.75f;
            if ((pp_btbar & 3u) == 3u)
                m -= 0.35f;
            if ((pp_hash(pp_btbar * 8u + e8) & 3u) == 0u)
                m -= 0.25f;
            eo_bn_gt_mute = m < 0.0f ? 0.0f : m;
        }
        eo_bn_gt_trig++;
        pp_bn_gt_n++;
        if (rich)
            pp_bn_rich_n++;
    }
    if (ev && (e8 == 0u || e8 == 4u)) {      /* the counter-melody: from the second half of the repeat to the end, two long notes a bar: G A | F# | F | F E (the bridge: A, B, G, G) */
        static const int8_t CM[4][2] = {{67, 69}, {66, 66}, {65, 65}, {65, 64}}, CB[4][2] = {{69, 69}, {71, 71}, {67, 67}, {67, 67}};
        if (pp_btbar >= lis + 12u && !pp_thin_on)
            eo_bn_cm = pp_sec == 2u ? CB[sc - 16u][e8 >> 2] : CM[pp_btbar & 3u][e8 >> 2];
        else
            eo_bn_cm = -1;
    }
    if (ev && pp_btbar >= lis && !pp_thin_on) {   /* the flute: the tune in the verses, long notes in the bridge */
        int8_t q;
        if (pp_sec == 2u) {
            static const int8_t BF[4] = {81, 79, 76, 72};
            q = e8 == 0u ? BF[sc - 16u] : e8 == 7u ? -1 : 0;
        } else {
            q = PP_BNFL[pp_btbar & 3u][e8];
            if (sc >= 20u && sc == PP_NBB - 1u && e8 >= 2u)
                q = e8 == 2u ? 72 : 0;           /* (it ends on C) */
        }
        if (q != 0) {
            eo_bn_fl = q < 0 ? -1 : q;
            eo_bn_fl_trig++;
            if (q > 0)
                pp_bn_fl_n++;
        }
    }
}
static volatile uint32_t pp_bq_hp_n, pp_bq_v1_n, pp_bq_v2_n, pp_bq_v3_n, pp_bq_br_n, pp_bq_tr_n;   /* Level 10: harpsichord plucks, first-violin notes, second-violin notes so far (the tests count them) */
/* Level 10's tune (DRAFT, an original line in a baroque style, not Pachelbel's; draft 4): one bar per chord of C G Am Em F C F G, in eighths; 0 holds, -1 rests */
static const int8_t PP_BQM[8][8] = {
    {76, 0, 0, 77, 76, 0, 74, 0}, {79, 0, 0, 0, 83, 0, 81, 0}, {84, 0, 0, 0, 81, 0, 79, 0}, {76, 0, 0, 0, 79, 0, 0, 0},
    {77, 0, 81, 0, 84, 0, 0, 0}, {79, 0, 0, 81, 79, 0, 76, 0}, {84, 0, 0, 0, 72, 0, 74, 0}, {79, 0, 0, 0, 74, 0, 0, 0}};
/* (draft 4: long notes to sing on; every strong beat is a note of this bar's chord AND of the chord two bars on, so the round under it never clashes) */
static void pp_bq_defaults(void)            /* the synth orchestra's usual settings (Level 13 changes them) */
{
    eo_bq_br_att = 0.0005f;
    eo_bq_br_rel = 0.00025f;
    eo_bq_br_brt = 0.0f;
    eo_bq_dyn_k = 0.00006f;
    eo_bq_ld_fast = 0;
    eo_bq_br_rebite = 0;
    eo_bq_cm_g = 1.0f;
    eo_bq_hp_g = 1.0f;
    eo_bq_hp_dk = 0.99990f;
}
static void pp_bq_play(uint32_t k, int32_t n)
{
    if (n == 0)
        return;
    eo_bq_vn[k] = n < 0 ? -1 : n;
    eo_bq_vn_trig[k]++;
    if (n > 0) {
        if (k == 0u)
            pp_bq_v1_n++;
        else if (k == 1u)
            pp_bq_v2_n++;
        else
            pp_bq_v3_n++;
    }
}
static void pp_baroque_pos(uint32_t pos)     /* one sixteenth of Level 10 (baroque): the harpsichord's broken chord, the violins' canon */
{
    uint32_t lis = 2u * PP_CYC[9], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, e8 = pos >> 1, ev = (pos & 1u) == 0u, last, full;
    int32_t t[5], b;
    eo_bq_br_g = 1.0f;
    pp_bq_defaults();
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB) {
        if (eo_bq_vn[0] >= 0 || eo_bq_vn[1] >= 0 || eo_bq_vn[2] >= 0) {
            pp_bq_play(0u, -1);
            pp_bq_play(1u, -1);
            pp_bq_play(2u, -1);
        }
        eo_bq_bs = -1;
        eo_bq_br[0] = eo_bq_br[1] = eo_bq_br[2] = eo_bq_br[3] = -1;
        return;
    }
    last = (uint32_t)(pp_btbar >= lis && sc == PP_NBB - 1u);
    full = (uint32_t)(pp_btbar >= lis && pp_emb >= 1u && !pp_thin_on);   /* (sixteenths once you are playing along; eighths while you listen and in a thinned bar) */
    b = 48 + (int32_t)PP_CH[ch][0];
    if (b > 55)
        b -= 12;
    t[0] = b;
    t[1] = b + (int32_t)((PP_CH[ch][1] + 12u - PP_CH[ch][0]) % 12u);
    t[2] = b + (int32_t)((PP_CH[ch][2] + 12u - PP_CH[ch][0]) % 12u);
    t[3] = b + 12;
    t[4] = t[1] + 12;
    {   /* the dynamics (like a player's, not a machine's): soft while you listen; each verse swells and falls back; the repeat is bigger; the bridge drops soft and builds; the last verse is full; the end tapers away */
        float f = (float)pos / 16.0f, x, d;
        if (pp_btbar < lis)
            d = 0.5f + 0.12f * ((float)pp_btbar + f) / (float)lis;
        else if (last)
            d = 0.8f - 0.45f * f;
        else {
            x = (float)sc + f;
            d = sc < 8u ? 0.62f + 0.18f * fm_sinf(3.14159f * x / 8.0f)
              : sc < 16u ? 0.75f + 0.22f * fm_sinf(3.14159f * (x - 8.0f) / 8.0f)
              : sc < 20u ? 0.48f + 0.5f * (x - 16.0f) / 4.0f
              : x < 26.0f ? 1.0f : 1.0f - 0.2f * (x - 26.0f) / 2.0f;
        }
        eo_bq_dyn = d;
    }
    if ((pos & 3u) == 0u) {                  /* the bass: its own line, only notes of the chord (no leading notes): a broken octave in quarters in the verses, halves while you listen, a long note a bar in the bridge, a held C at the end */
        int32_t r = 36 + (int32_t)PP_CH[ch][0], q = (int32_t)(pos >> 2), n = 0;
        static const int8_t BQ[4] = {0, 7, 12, 7};
        if (last)
            n = q == 0 ? 36 : 0;
        else if (pp_sec == 2u && pp_btbar >= lis)
            n = q == 0 ? r : 0;
        else if (pp_btbar < lis || pp_thin_on)
            n = (q & 1u) ? 0 : r + (q == 2 ? 7 : 0);
        else
            n = r + BQ[q];
        if (n > 0) {
            eo_bq_bs = n;
            eo_bq_bs_trig++;
        }
    }
    if (pos == 0u) {                         /* the brass: the chord held under a bar, root at the bottom, so the root is easy to find: while you listen, through the bridge, in the last verse */
        uint32_t on = (uint32_t)(!pp_thin_on && (pp_btbar < lis || pp_sec == 2u || pp_sec == 3u));
        int32_t r = 48 + (int32_t)PP_CH[ch][0];
        if (r < 55)
            r += 12;
        eo_bq_br[0] = on ? r : -1;
        eo_bq_br[1] = on ? r + (int32_t)((PP_CH[ch][1] + 12u - PP_CH[ch][0]) % 12u) : -1;
        eo_bq_br[2] = on ? r + (int32_t)((PP_CH[ch][2] + 12u - PP_CH[ch][0]) % 12u) : -1;
        eo_bq_br[3] = on && (pp_sec == 3u || last) ? r + 12 : -1;
        eo_bq_br_trig++;
        if (on)
            pp_bq_br_n++;
    }
    if (last ? pos < 5u : (full || ev)) {    /* the harpsichord: up and down the chord (the last bar: one slow roll up, then it rings) */
        static const uint8_t UP[16] = {0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 4, 3, 2, 1};
        eo_bq_hp = t[last ? pos : full ? UP[pos] : UP[e8 * 2u] ];
        eo_bq_hp_v = last ? 0.9f : pos == 0u ? 0.95f : (pos & 3u) == 0u ? 0.8f : 0.6f;
        if (pp_sec == 2u && pp_btbar >= lis)      /* (the bridge: the arpeggio comes forward, an octave up) */
            eo_bq_hp += 12;
        eo_bq_hp_trig++;
        pp_bq_hp_n++;
    }
    if (!ev || pp_btbar < lis)
        return;
    if (pp_thin_on) {                        /* (a bar the help ladder thins: the violins rest) */
        if (e8 == 0u) {
            pp_bq_play(0u, -1);
            pp_bq_play(1u, -1);
            pp_bq_play(2u, -1);
        }
        return;
    }
    if (last) {                              /* the end: all hold the chord */
        if (e8 == 0u) {
            pp_bq_play(0u, 84);
            pp_bq_play(1u, 76);
            pp_bq_play(2u, 72);
        }
        return;
    }
    if (pp_sec == 2u) {                      /* the bridge (Am Em F G): long notes, two a bar on top, one a bar under it */
        static const int8_t B1[4][2] = {{76, 0}, {79, 0}, {81, 84}, {83, 86}}, B2[4] = {69, 67, 65, 67};   /* (the top climbs while the round falls: a build into the last verse) */
        if (e8 == 0u || e8 == 4u)
            pp_bq_play(0u, B1[sc - 16u][e8 >> 2]);
        if (e8 == 0u) {
            pp_bq_play(1u, B2[sc - 16u]);
            if (sc == 16u)
                pp_bq_play(2u, -1);
        }
        return;
    }
    {
        uint32_t m = (sc >= 20u ? sc - 20u : sc) & 7u;
        if (pp_sec == 1u) {                  /* the tune passes from section to section, as in an orchestra: the lead has it first, the strings take the repeat, both play it (an octave apart) in the last verse */
            if (sc == 8u && e8 == 0u)
                pp_bq_play(0u, -1);
            pp_bq_play(2u, PP_BQM[m][e8]);
        } else {
            int32_t n = PP_BQM[m][e8];
            pp_bq_play(0u, n);
            if (pp_sec == 3u)
                pp_bq_play(2u, n > 0 ? n - 12 : n);
            if (pp_sec == 3u && e8 == 4u && (m == 3u || m == 7u) && pp_emb >= 1u) {   /* a baroque trill on the long note that ends each half of the tune (the last verse): from the note above, G-A, then D-E with a closing turn into the cadence */
                eo_bq_tr_up = m == 3u ? 81 : 76;
                eo_bq_tr_lo = m == 7u ? 72 : -1;
                eo_bq_tr_len = m == 7u ? 0.85f : 0.7f;
                eo_bq_tr_trig++;
                pp_bq_tr_n++;
            }
        }
        if (sc >= 8u && pp_emb >= 1u)        /* the second violin: the same tune two bars behind and an octave down, a round (from the repeat, once you are playing along) */
        {
            int32_t n = PP_BQM[(m + 6u) & 7u][e8];
            pp_bq_play(1u, n > 0 ? n - 12 : n);
        } else if (e8 == 0u && eo_bq_vn[1] >= 0)
            pp_bq_play(1u, -1);
    }
}
static volatile uint32_t pp_wz_oom_n, pp_wz_pah_n, pp_wz_mel_n, pp_wz_cl_n;   /* Level 11: bass "ooms", brass "pahs", tune notes so far (the tests count them) */
/* Level 11's tune (DRAFT, an original waltz line, not the Blue Danube's): one engine bar (two bars of three) per chord of C G7 G7 C C F G7 C, in eighths; 0 holds, -1 rests */
static const int8_t PP_WZM[8][12] = {
    {79, 0, 0, 0, 76, 0, 72, 0, 0, 0, 76, 79}, {83, 0, 0, 0, 81, 0, 77, 0, 0, 0, 74, 0}, {79, 0, 0, 0, 77, 0, 74, 0, 0, 0, 77, 79}, {76, 0, 0, 0, 0, 0, 0, 0, 0, 0, 72, 74},
    {76, 0, 0, 0, 79, 0, 84, 0, 0, 0, 0, 0}, {81, 0, 0, 0, 84, 0, 81, 0, 0, 0, 77, 0}, {79, 0, 0, 0, 77, 0, 74, 0, 0, 0, 71, 0}, {72, 0, 0, 0, 0, 0, 0, 0, 0, 0, 74, 77}};
static const int8_t PP_WZB[4][12] = {   /* the bridge (Am Dm G G): the synth clarinet alone, softly */
    {76, 0, 0, 0, 0, 0, 72, 0, 0, 0, 74, 76}, {77, 0, 0, 0, 0, 0, 74, 0, 0, 0, 76, 77}, {79, 0, 0, 0, 0, 0, 77, 0, 0, 0, 76, 74}, {71, 0, 0, 0, 0, 0, 74, 0, 0, 0, 0, 0}};
static const int8_t PP_WZC[8][2] = {{64, 67}, {65, 65}, {65, 71}, {72, 67}, {64, 67}, {69, 72}, {71, 65}, {64, 64}};   /* the counter line (the synth clarinet, under the tune): a long note each bar of three, the chords' inner voices (E, the F of G7, B, A), moving against the tune */
static void pp_waltz_pos(uint32_t step)      /* one eighth of Level 11 (the waltz): the oom-pah-pah, the tune passed between the sections, the dynamics */
{
    uint32_t lis = 2u * PP_CYC[10], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, wb = step / 6u, bt = step % 6u, last, m;
    int32_t r, n;
    pp_off = 0;
    pp_gate = 1.0f;
    pp_gon = 0u;
    eo_bq_br_g = 5.0f;
    pp_bq_defaults();
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB) {   /* the end: everyone stops */
        pp_bq_play(0u, -1);
        pp_bq_play(1u, -1);
        pp_bq_play(2u, -1);
        eo_bq_bs = -1;
        eo_bq_br[0] = eo_bq_br[1] = eo_bq_br[2] = eo_bq_br[3] = -1;
        eo_bq_br_trig++;
        return;
    }
    if (step == 0u) {                        /* (the surprise key, as on every level) */
        int32_t ks = pp_basekey;
        if (ks != pp_keysemi) {
            pp_keysemi = ks;
            eo_keymul = ks ? fm_exp2f((float)ks / 12.0f) : 1.0f;
        }
    }
    last = (uint32_t)(pp_btbar >= lis && sc == PP_NBB - 1u);
    {   /* the dynamics: soft while you listen, the first verse sweet, the second fuller, the bridge hushed and growing, the last verse full, the end fading */
        float f = (float)step / 12.0f, x = (float)sc + f, d;
        if (pp_btbar < lis)
            d = 0.62f + 0.1f * ((float)pp_btbar + f) / (float)lis;
        else if (last)
            d = 0.85f - 0.5f * f;
        else
            d = sc < 8u ? 0.6f + 0.15f * fm_sinf(3.14159f * x / 8.0f)
              : sc < 16u ? 0.78f + 0.18f * fm_sinf(3.14159f * (x - 8.0f) / 8.0f)
              : sc < 20u ? 0.45f + 0.5f * (x - 16.0f) / 4.0f
              : 1.0f;
        eo_bq_dyn = d;
    }
    r = 36 + (int32_t)PP_CH[ch][0];
    if (bt == 0u) {                          /* oom: the bass on the one, the root, then (the second bar of the chord) the fifth below */
        n = last ? (wb == 0u ? 36 : 0) : wb == 0u ? r : (r + 7 > 47 ? r - 5 : r + 7);
        if (n > 0) {
            eo_bq_bs = n;
            eo_bq_bs_trig++;
            pp_wz_oom_n++;
        }
    } else if (bt == 2u && !last) {          /* (short, like a plucked double bass) */
        eo_bq_bs = -1;
    }
    {   /* pah-pah: the brass chord on two and three, short (from the top of the bar: root at the bottom, so it helps you find the root); the last bar holds it */
        int32_t b = 48 + (int32_t)PP_CH[ch][0], q[3];
        uint32_t k;
        if (b < 55)
            b += 12;
        q[0] = b;
        q[1] = b + (int32_t)((PP_CH[ch][1] + 12u - PP_CH[ch][0]) % 12u);
        q[2] = b + (int32_t)((PP_CH[ch][2] + 12u - PP_CH[ch][0]) % 12u);
        if (ch == 3u && !last)
            q[1] = b + 10;                   /* (G7: the seventh, F, in place of the third: the pull home) */
        if (last ? step == 0u : (bt == 2u || bt == 4u) && !pp_thin_on) {
            for (k = 0; k < 3u; k++)
                eo_bq_br[k] = q[k];
            eo_bq_br[3] = -1;
            eo_bq_br_trig++;
            pp_wz_pah_n++;
        } else if (!last && (bt == 3u || bt == 5u || bt == 0u)) {
            eo_bq_br[0] = eo_bq_br[1] = eo_bq_br[2] = eo_bq_br[3] = -1;
            eo_bq_br_trig++;
        }
    }
    if (pp_btbar < lis)
        return;
    if (pp_thin_on) {
        if (step == 0u) {
            pp_bq_play(0u, -1);
            pp_bq_play(1u, -1);
            pp_bq_play(2u, -1);
        }
        return;
    }
    if (last) {
        if (step == 0u) {
            pp_bq_play(0u, 84);
            pp_bq_play(1u, 76);
            pp_bq_play(2u, 72);
        }
        return;
    }
    m = (sc >= 20u ? sc - 20u : sc) & 7u;
    if (pp_sec == 2u) {                      /* the bridge: the clarinet alone */
        if (sc == 16u && step == 0u) {
            pp_bq_play(0u, -1);
            pp_bq_play(2u, -1);
        }
        pp_bq_play(1u, PP_WZB[sc - 16u][step]);
        return;
    }
    n = PP_WZM[m][step];
    if (n > 0)
        pp_wz_mel_n++;
    if (pp_sec != 0u && (step == 0u || step == 6u)) {   /* the counter line, from the repeat on */
        pp_bq_play(1u, PP_WZC[m][step / 6u]);
        pp_wz_cl_n++;
    }
    if (pp_sec == 0u)                        /* the first verse: the strings have the tune (it is Vienna) */
        pp_bq_play(2u, n);
    else if (pp_sec == 1u) {                 /* the repeat: the lead takes it, the strings an octave under it */
        pp_bq_play(0u, n);
        pp_bq_play(2u, n > 0 ? n - 12 : n);
    } else {                                 /* the last verse: the lead, the strings under it, and a sparkle on top of each note */
        pp_bq_play(0u, n);
        pp_bq_play(2u, n > 0 ? n - 12 : n);
        if (n > 0) {
            eo_bq_hp = n + 12;
            eo_bq_hp_v = 0.5f;
            eo_bq_hp_trig++;
        }
    }
}
static volatile uint32_t pp_gs_org_n, pp_gs_pn_n, pp_gs_run_n, pp_gs_ld_n, pp_gs_ch_n, pp_gs_cl_n;   /* Level 12: organ strikes, piano chords, run notes, sung notes, choir entries, claps so far (the tests count them) */
/* Level 12's tune (DRAFT, an original gospel line): one 12/8 bar per chord of C E7 Am F C G F C, in eighths (beats at 0, 3, 6, 9); 0 holds, -1 rests. The lead calls in the first half of the odd bars and rests: the choir answers */
static const int8_t PP_GSM[8][12] = {
    {67, 0, 0, 72, 0, 74, 76, 0, 0, 79, 0, 76}, {80, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0}, {81, 0, 0, 79, 0, 76, 72, 0, 0, 74, 0, 76}, {77, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0},
    {67, 0, 0, 72, 0, 74, 76, 0, 0, 79, 0, 81}, {79, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0}, {84, 0, 0, 81, 0, 77, 76, 0, 0, 74, 0, 72}, {72, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0}};
static const int8_t PP_GSA[4][2][3] = {   /* the choir's answers (the odd bars, beats 3 and 4): E7 (G# B D, then E on top), F (A C F, then F A C), G7 (G B D, then F B D), Amen (C F G, then C E G) */
    {{68, 71, 74}, {68, 71, 76}}, {{69, 72, 77}, {65, 69, 72}}, {{67, 71, 74}, {65, 71, 74}}, {{67, 72, 77}, {67, 72, 76}}};
static const int8_t PP_GSB[4][12] = {   /* the bridge (F G E7 Am, stop time): she sings over the hits */
    {77, 0, 0, 0, 0, 0, 76, 0, 0, 74, 0, 72}, {74, 0, 0, 0, 0, 0, 77, 0, 0, 79, 0, 0}, {80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {81, 0, 0, 0, 0, 0, 79, 0, 0, 76, 0, 79}};
static int32_t pp_gs_up(int32_t pc, int32_t lo)   /* the pitch class pc at or above note lo */
{
    int32_t n = lo + ((pc - lo % 12) % 12 + 12) % 12;
    return n;
}
static void pp_gospel_pos(uint32_t pos)      /* one half eighth of Level 12 (gospel, 12/8): the organ, the piano, the singers, the bass, the drums, claps and tambourine */
{
    uint32_t lis = 2u * PP_CYC[11], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, e = pos >> 1, ib = e % 3u, ev = (pos & 1u) == 0u, last, m, sec = pp_sec, k;
    int32_t r, n;
    pp_off = 0;
    pp_gate = 1.0f;
    pp_gon = 0u;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB) {   /* the end */
        if (ev) {
            for (k = 0; k < 4u; k++)
                eo_gs_org[k] = -1;
            eo_gs_ld = eo_gs_bs = -1;
            eo_gs_ch[0] = eo_gs_ch[1] = eo_gs_ch[2] = -1;
            eo_gs_ld_trig++;
            eo_gs_ch_trig++;
        }
        return;
    }
    if (pos == 0u) {                         /* (the surprise key) */
        int32_t ks = pp_basekey;
        if (ks != pp_keysemi) {
            pp_keysemi = ks;
            eo_keymul = ks ? fm_exp2f((float)ks / 12.0f) : 1.0f;
        }
    }
    last = (uint32_t)(pp_btbar >= lis && sc == PP_NBB - 1u);
    m = (sc >= 20u ? sc - 20u : sc) & 7u;
    if (pp_btbar < lis)
        m = pp_btbar & 7u;
    r = (int32_t)PP_CH[ch][0];
    {   /* the dynamics: the organ alone and soft, the band in, the repeat fuller, the bridge's hits, the shout chorus, the Amen */
        float x = (float)sc + (float)e / 12.0f;
        eo_gs_dyn = pp_btbar < lis ? 0.45f + 0.25f * ((float)pp_btbar + (float)e / 12.0f) / (float)lis
                  : last ? 1.0f : sec == 0u ? 0.7f : sec == 1u ? 0.82f : sec == 2u ? 0.8f + 0.2f * (x - 16.0f) / 4.0f : 1.0f;
        eo_gs_fast = (uint8_t)(pp_btbar >= lis && (sec == 3u || last || (sec == 2u && sc >= 18u)));   /* (the Leslie goes fast for the E7 in the bridge and the shout chorus) */
        eo_gs_vow = (uint8_t)(sec >= 2u && pp_btbar >= lis);
    }
    if (pos == 0u) {                         /* the organ: the chord held under the bar (root at the bottom, so it helps you find it); struck again each bar */
        int32_t b = pp_gs_up(r, 55);
        eo_gs_org[0] = b;
        eo_gs_org[1] = pp_gs_up((int32_t)PP_CH[ch][1], b);
        eo_gs_org[2] = pp_gs_up((int32_t)PP_CH[ch][2], b);
        eo_gs_org[3] = ch == 6u ? pp_gs_up(2, b) : b + 12;   /* (E7: its seventh, D) */
        eo_gs_org_trig++;
        pp_gs_org_n++;
    }
    if (pp_btbar < lis) {                     /* while you listen: the organ alone, then the bass; a church run into the first verse */
        if (pp_btbar >= 2u && ev && (e == 0u || e == 6u)) {
            eo_gs_bs = 36 + r + (e == 6u ? 7 : 0);
            eo_gs_bs_trig++;
        }
        if (pp_btbar == lis - 1u && pos >= 18u) {
            static const int8_t RN[6] = {84, 81, 79, 76, 74, 72};
            eo_gs_run = RN[pos - 18u];
            eo_gs_run_trig++;
            pp_gs_run_n++;
        }
        return;
    }
    if (last) {                              /* the Amen: everyone holds the C chord; one big hit */
        if (pos == 0u) {
            eo_step_trig++;
            eo_snare_vel = 1.0f;
            eo_snare_trig++;
            eo_gs_ld = 84;
            eo_gs_ld_trig++;
            eo_gs_ch[0] = 67;
            eo_gs_ch[1] = 72;
            eo_gs_ch[2] = 76;
            eo_gs_ch_trig++;
            eo_gs_bs = 36;
            eo_gs_bs_trig++;
            for (k = 0; k < 4u; k++)
                eo_gs_pn[k] = k == 0u ? 48 : 60 + (int32_t)PP_CH[0][k - 1u];
            eo_gs_pn_v = 1.0f;
            eo_gs_pn_trig++;
        }
        if (ev && e >= 1u && e <= 5u) {     /* (the tambourine shakes on) */
            eo_gs_tb_v = 0.9f;
            eo_gs_tb_trig++;
        }
        return;
    }
    if (pp_thin_on) {                        /* (a bar the help ladder thins: the organ and the bass only) */
        if (pos == 0u) {
            eo_gs_ld = -1;
            eo_gs_ld_trig++;
            eo_gs_ch[0] = eo_gs_ch[1] = eo_gs_ch[2] = -1;
            eo_gs_ch_trig++;
            eo_gs_bs = 36 + r;
            eo_gs_bs_trig++;
        }
        return;
    }
    if (sec == 2u) {                         /* the bridge: stop time (the band hits the one, the organ holds, she sings over it); the E7 holds with the Leslie flying; then the drums build into the shout chorus */
        if (pos == 0u) {
            eo_step_trig++;
            eo_snare_vel = 0.9f;
            eo_snare_trig++;
            eo_gs_cl_trig++;
            pp_gs_cl_n++;
            eo_gs_bs = 36 + r;
            eo_gs_bs_trig++;
            for (k = 0; k < 3u; k++)
                eo_gs_ch[k] = pp_gs_up((int32_t)PP_CH[ch][k], 64);
            eo_gs_ch_trig++;
            pp_gs_ch_n++;
            for (k = 0; k < 4u; k++)
                eo_gs_pn[k] = k == 0u ? 48 + r : pp_gs_up((int32_t)PP_CH[ch][k - 1u], 60);
            eo_gs_pn_v = 1.0f;
            eo_gs_pn_trig++;
            pp_gs_pn_n++;
        }
        if (ev) {
            n = PP_GSB[sc - 16u][e];
            if (n != 0) {
                eo_gs_ld = n < 0 ? -1 : n;
                eo_gs_ld_trig++;
                if (n > 0)
                    pp_gs_ld_n++;
            }
        }
        if (sc == 19u && ev) {               /* (the build: the snare in triplets, louder and louder) */
            eo_snare_vel = 0.25f + 0.7f * (float)e / 11.0f;
            eo_snare_trig++;
        }
        return;
    }
    if (ev) {   /* the drums (12/8): kick on 1 and 3 (and a push before them in the shout), snare on 2 and 4, the ride in triplets (a soft brush), claps from the repeat, tambourine in the shout */
        uint32_t beat = e / 3u;
        if (ib == 0u && (beat == 0u || beat == 2u))
            eo_step_trig++;
        else if (sec == 3u && (e == 5u || e == 11u))
            eo_step_trig++;
        if (ib == 0u && (beat == 1u || beat == 3u)) {
            eo_snare_vel = sec == 0u ? 0.55f : sec == 1u ? 0.7f : 0.9f;
            eo_snare_trig++;
            if (sec >= 1u) {
                eo_gs_cl_trig++;
                pp_gs_cl_n++;
            }
        }
        eo_brush_vel = ib == 0u ? 0.55f : 0.3f;
        eo_brush_trig++;
        if (sec == 3u) {
            eo_gs_tb_v = ib == 0u ? 0.9f : 0.5f;
            eo_gs_tb_trig++;
        }
        if (ib != 1u) {                      /* the piano: the chord on each beat and on its last triplet (1 . a 2 . a), the beats leaning */
            for (k = 0; k < 4u; k++)
                eo_gs_pn[k] = k == 0u ? 48 + r : pp_gs_up((int32_t)PP_CH[ch][k - 1u], 60);
            if (ch == 6u)
                eo_gs_pn[3] = 62;            /* (E7: the D on top) */
            eo_gs_pn_v = ib == 0u ? 0.75f : 0.4f;
            eo_gs_pn_trig++;
            pp_gs_pn_n++;
        }
        {   /* the bass: the root on 1 (sliding up into it), again on the last triplet of 2, the fifth on 3, then a step that leads into the next chord (E7 to A minor: from G sharp) */
            int32_t bn = -2;
            if (e == 0u || e == 5u)
                bn = 36 + r;
            else if (e == 6u)
                bn = 36 + (int32_t)PP_CH[ch][2] + ((int32_t)PP_CH[ch][2] < r ? 12 : 0);
            else if (e == 11u) {
                int32_t nr = (int32_t)PP_CH[pp_ch_next < PP_NCH ? pp_ch_next : 0u][0];
                bn = (ch == 6u && pp_ch_next == 1u) ? 44 : pp_scale_step(36 + nr, 1);
                if (bn > 47)
                    bn -= 12;
            }
            if (bn >= 0) {
                eo_gs_bs = bn;
                eo_gs_bs_trig++;
            }
        }
    }
    if (ev) {   /* the singers */
        n = PP_GSM[m][e];
        if (n != 0) {
            eo_gs_ld = n < 0 ? -1 : n;
            eo_gs_ld_trig++;
            if (n > 0)
                pp_gs_ld_n++;
        }
        if ((m & 1u) && (e == 6u || e == 9u)) {   /* the choir answers the call */
            const int8_t *a = PP_GSA[m >> 1][e == 9u ? 1u : 0u];
            for (k = 0; k < 3u; k++)
                eo_gs_ch[k] = a[k];
            eo_gs_ch_trig++;
            pp_gs_ch_n++;
        } else if (e == 0u) {
            if (sec == 1u) {                 /* the repeat: the choir hums the chord under her ("ooh") */
                for (k = 0; k < 3u; k++)
                    eo_gs_ch[k] = pp_gs_up((int32_t)PP_CH[ch][k], 60);
                pp_gs_ch_n++;
            } else if (sec == 0u) {
                eo_gs_ch[0] = eo_gs_ch[1] = eo_gs_ch[2] = -1;
            }
            eo_gs_ch_trig++;
        }
        if (sec == 3u && !(m & 1u) && n > 0) {   /* the shout chorus: the choir sings her line with her, in harmony (a third and a sixth below) */
            int32_t h1 = pp_scale_step(pp_scale_step(n, -1), -1), h2 = h1;
            for (k = 0; k < 3u; k++)
                h2 = pp_scale_step(h2, -1);
            eo_gs_ch[0] = h2;
            eo_gs_ch[1] = h1;
            eo_gs_ch[2] = n - 12;
            eo_gs_ch_trig++;
            pp_gs_ch_n++;
        }
    }
    if ((m == 3u || m == 7u) && pos >= 18u && sec != 0u) {   /* a church run down the scale into the next phrase (from the repeat on) */
        static const int8_t RN[6] = {84, 81, 79, 76, 74, 72};
        eo_gs_run = RN[pos - 18u];
        eo_gs_run_trig++;
        pp_gs_run_n++;
    }
}
static volatile uint32_t pp_vv_mot_n, pp_vv_solo_n, pp_vv_th_n;   /* Level 13: motor strokes, solo-violin notes, theme notes so far (the tests count them) */
/* Level 13's theme (DRAFT, an original ritornello in Vivaldi's manner, not his): one bar per chord of the chain Am Dm G C F Bdim E Am, in eighths; each bar the same shape a step lower (a sequence), then the lift to the cadence; 0 holds */
static const int8_t PP_VVM[8][8] = {
    {84, 0, 81, 76, 84, 0, 83, 81}, {81, 0, 77, 74, 81, 0, 79, 77}, {79, 0, 74, 71, 79, 0, 77, 76}, {76, 0, 72, 67, 76, 0, 74, 72},
    {77, 0, 72, 69, 77, 0, 76, 74}, {77, 0, 74, 71, 77, 0, 76, 74}, {80, 0, 76, 71, 80, 0, 81, 83}, {81, 0, 76, 0, 72, 0, 76, 0}};
static int32_t pp_vv_fix(int32_t n, uint32_t ch)   /* (a scale note made to fit the chord: E's G sharp) */
{
    if (ch == 6u && n % 12 == 7)
        return n + 1;
    return n;
}
static void pp_vivace_pos(uint32_t pos)      /* one sixteenth of Level 13 (vivace): the continuo, the strings' motor, the theme (tutti), the solo violin's episodes, the storm, the echoes */
{
    uint32_t lis = 2u * PP_CYC[12], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, e8 = pos >> 1, ev = (pos & 1u) == 0u, last, m, tutti, solo, storm;
    int32_t t[5], b, r;
    eo_bq_br_g = 9.0f;
    eo_bq_br_att = 0.02f;
    eo_bq_br_rel = 0.004f;
    eo_bq_br_brt = 1300.0f;
    eo_bq_br_rebite = 1;
    eo_bq_cm_g = 1.9f;                       /* (the lines under the tune come forward) */
    eo_bq_hp_g = 1.5f;
    eo_bq_hp_dk = 0.99990f;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB) {
        if (eo_bq_vn[0] >= 0 || eo_bq_vn[1] >= 0 || eo_bq_vn[2] >= 0) {
            pp_bq_play(0u, -1);
            pp_bq_play(1u, -1);
            pp_bq_play(2u, -1);
        }
        eo_bq_bs = -1;
        eo_bq_br[0] = eo_bq_br[1] = eo_bq_br[2] = eo_bq_br[3] = -1;
        eo_bq_br_trig++;
        return;
    }
    last = (uint32_t)(pp_btbar >= lis && sc == PP_NBB - 1u);
    m = pp_btbar < lis ? (pp_btbar & 7u) : (sc >= 20u ? sc - 20u : sc) & 7u;
    storm = (uint32_t)(pp_btbar >= lis && pp_sec == 2u);
    solo = (uint32_t)(pp_btbar >= lis && sc >= 8u && sc < 12u);
    tutti = (uint32_t)(pp_btbar >= lis && !storm && !solo && !(sc == 24u || sc == 25u));
    {   /* the intensity, the way a good ensemble shapes it (draft 2): quiet and muted to begin, building through the introduction; each tutti grows as it goes; the solo and the echo drop back to muted; the storm surges; the last ritornello is the hardest of all */
        float y = (float)pos / 16.0f, it;
        if (pp_btbar < lis)
            it = pp_btbar < 4u ? 0.12f + 0.04f * ((float)pp_btbar + y) : 0.28f + 0.3f * ((float)(pp_btbar - 4u) + y) / 4.0f;
        else if (last)
            it = 1.0f;
        else if (solo)
            it = 0.22f + 0.12f * ((float)(sc - 8u) + y) / 4.0f;
        else if (storm)
            it = 0.45f + 0.55f * ((float)(sc - 16u) + y) / 4.0f;
        else if (sc == 24u || sc == 25u)
            it = 0.3f;
        else if (sc < 8u)
            it = 0.62f + 0.25f * ((float)sc + y) / 8.0f;
        else if (sc < 16u)
            it = 0.72f + 0.2f * ((float)(sc - 12u) + y) / 4.0f;
        else
            it = sc >= 26u ? 1.0f : 0.85f + 0.1f * ((float)(sc - 20u) + y) / 4.0f;
        eo_bq_br_int = it;
        eo_bq_dyn = 0.15f + 0.85f * it;
        eo_bq_dyn_k = 0.003f;
    }
    eo_bq_ld_fast = (uint8_t)(solo || storm);
    r = (int32_t)PP_CH[ch][0];
    b = 48 + r;
    if (b > 55)
        b -= 12;
    t[0] = b;
    t[1] = b + (int32_t)((PP_CH[ch][1] + 12u - PP_CH[ch][0]) % 12u);
    t[2] = b + (int32_t)((PP_CH[ch][2] + 12u - PP_CH[ch][0]) % 12u);
    t[3] = b + 12;
    t[4] = t[1] + 12;
    if (last) {                              /* the end: everyone holds A minor */
        if (pos == 0u) {
            pp_bq_play(0u, 81);
            pp_bq_play(1u, 76);
            pp_bq_play(2u, 69);
            eo_bq_bs = 33;
            eo_bq_bs_trig++;
            eo_bq_br_rebite = 0;
            eo_bq_br[0] = 57;
            eo_bq_br[1] = 60;
            eo_bq_br[2] = 64;
            eo_bq_br[3] = 69;
            eo_bq_br_trig++;
            eo_bq_hp = 45;
            eo_bq_hp_v = 1.0f;
            eo_bq_hp_trig++;
        }
        return;
    }
    {   /* the continuo bass: repeated eighths on the root, short (the Vivaldi drive); in the storm a tremolo, every sixteenth */
        int32_t bn = 36 + r;
        if (bn > 45)
            bn -= 12;
        if (storm || ev) {
            eo_bq_bs = bn + ((e8 & 3u) == 2u && !storm ? 12 : 0);
            eo_bq_bs_trig++;
        } else if (!storm)
            eo_bq_bs = -1;
    }
    if (ev) {                                /* the harpsichord: the chord broken in eighths, quietly under it all */
        static const uint8_t UP[8] = {0, 2, 1, 3, 2, 4, 3, 1};
        eo_bq_hp = t[UP[e8]] + 12;
        eo_bq_hp_v = 0.55f;
        eo_bq_hp_trig++;
    }
    {   /* the strings' motor: the chord struck on every sixteenth when the whole band plays (on eighths while you listen, in the solo and the echo), brighter and wilder in the storm */
        int32_t q = 57 + ((r - 57) % 12 + 12) % 12;
        uint32_t on = (uint32_t)((tutti || storm) ? 1u : ev && (pp_btbar >= 4u));
        if (on && !pp_thin_on) {
            eo_bq_br_v = (pos & 3u) == 0u ? (pos == 0u ? 1.15f : 1.0f) : 0.55f;   /* (the beats lean in, the downbeat most) */
            eo_bq_br[0] = q;
            eo_bq_br[1] = q + (int32_t)((PP_CH[ch][1] + 12u - PP_CH[ch][0]) % 12u);
            eo_bq_br[2] = q + (int32_t)((PP_CH[ch][2] + 12u - PP_CH[ch][0]) % 12u);
            eo_bq_br[3] = (tutti || storm) && eo_bq_br_int > 0.6f ? q - 12 : -1;   /* (the cellos dig in an octave under it when it is loud) */
            eo_bq_br_trig++;
            pp_vv_mot_n++;
        } else if (pp_btbar < 4u || pp_thin_on) {
            eo_bq_br[0] = eo_bq_br[1] = eo_bq_br[2] = eo_bq_br[3] = -1;
            eo_bq_br_trig++;
        }
        eo_bq_br_brt = storm ? 2200.0f : tutti ? 1300.0f : 600.0f;
    }
    if (pp_btbar < lis)
        return;
    if (pp_thin_on) {
        if (pos == 0u) {
            pp_bq_play(0u, -1);
            pp_bq_play(1u, -1);
            pp_bq_play(2u, -1);
        }
        return;
    }
    if (solo) {                              /* the solo violin: running sixteenths across the chord (up and back, the bow rocking over the strings), the band soft under it */
        static const uint8_t UP[16] = {0, 1, 2, 3, 4, 3, 2, 1, 0, 2, 1, 3, 2, 4, 3, 2};
        if (sc == 8u && pos == 0u) {
            pp_bq_play(2u, -1);
            pp_bq_play(1u, -1);
        }
        pp_bq_play(0u, t[UP[pos]] + 24);
        pp_vv_solo_n++;
        return;
    }
    if (storm) {                             /* the storm (Dm E Am E): the solo violin rips down the scale and back up, the clarinet holds a long top note, the strings tremble */
        int32_t n = t[3] + 24, j;
        if (pos < 8u)
            for (j = 0; j < (int32_t)pos; j++)
                n = pp_scale_step(n, -1);
        else
            for (n = pp_scale_step(t[3] + 24, -1), j = 0; j < 7 - (int32_t)(pos - 8u); j++)
                n = pp_scale_step(n, -1);
        pp_bq_play(0u, pp_vv_fix(n, ch));
        pp_vv_solo_n++;
        if (pos == 0u) {
            pp_bq_play(1u, t[2] + 24);
            pp_bq_play(2u, -1);
        }
        return;
    }
    if (ev) {                                /* the theme: the lead with the strings an octave under it (the tutti); in the echo the lead alone, softly */
        int32_t n = PP_VVM[m][e8];
        if (sc == 20u && pos == 0u)
            pp_bq_play(1u, -1);
        if (n > 0)
            pp_vv_th_n++;
        pp_bq_play(0u, n);
        if (tutti)
            pp_bq_play(2u, n > 0 ? n - 12 : n);
        else if (pos == 0u)
            pp_bq_play(2u, -1);
    }
}
static volatile uint32_t pp_pr_arp_n, pp_pr_bs_n, pp_pr_ld_n;   /* Level 14: broken-chord notes, bass notes, tune notes so far (the tests count them) */
/* Level 14's chords as Bach might space them (a bass, a middle note, three on top), one bar each: C, Dm over C, G over B, C, Am over C, D7 over C, G over B, C; then the bridge on a G pedal: F over G, C over G, G7, G7. The lowest note is often not the root */
static const int8_t PP_PRV[12][5] = {
    {48, 52, 55, 60, 64}, {48, 50, 57, 62, 65}, {47, 50, 55, 62, 67}, {48, 52, 55, 60, 64}, {48, 52, 57, 60, 64}, {48, 50, 54, 57, 62}, {47, 50, 55, 62, 67}, {48, 52, 55, 60, 64},
    {43, 53, 57, 60, 65}, {43, 52, 55, 60, 64}, {43, 50, 53, 59, 62}, {43, 50, 53, 59, 65}};
/* Level 14's tune (DRAFT, an original line in the spirit of Gounod's song over the Bach, not his): long notes, one bar a chord, in eighths; 0 holds, -1 rests. Bar 6 sings the F sharp of D7 */
static const int8_t PP_PRM[12][8] = {
    {76, 0, 0, 0, 0, 0, 79, 0}, {77, 0, 0, 0, 74, 0, 0, 0}, {74, 0, 0, 0, 0, 0, 71, 0}, {72, 0, 0, 0, 0, 0, 0, 0},
    {76, 0, 0, 0, 81, 0, 0, 0}, {78, 0, 0, 0, 0, 0, 74, 0}, {79, 0, 0, 0, 0, 0, 77, 0}, {76, 0, 0, 0, 0, 0, 0, 0},
    {81, 0, 0, 0, 0, 0, 0, 0}, {79, 0, 0, 0, 76, 0, 0, 0}, {77, 0, 0, 0, 74, 0, 0, 0}, {71, 0, 0, 0, 74, 0, 77, 0}};
static const int8_t PP_PRC[12] = {72, 69, 67, 67, 72, 72, 71, 67, 72, 72, 71, 65};   /* the counter line under the tune (the strings): one long note a bar */
static int32_t pp_vg_up(int32_t n, int32_t lo)   /* a note moved up by octaves to at least lo (out of the player's way) */
{
    while (n < lo)
        n += 12;
    return n;
}
static void pp_prelude_pos(uint32_t pos)     /* one sixteenth of Level 14 (prelude, after Vangelis): the pad, the bass, the pulse, the sequencer, the tune, the bells, timpani and gong. The player's notes (F3 to E4) are left clear */
{
    uint32_t lis = 2u * PP_CYC[13], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, e8 = pos >> 1, ev = (pos & 1u) == 0u, last, v, k, sec = pp_sec;
    static const uint8_t FIG[8] = {0, 1, 2, 3, 4, 2, 3, 4};
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB) {
        eo_vg_pad[0] = eo_vg_pad[1] = eo_vg_pad[2] = eo_vg_pad[3] = -1;
        eo_vg_ld = eo_vg_bs = -1;
        return;
    }
    last = (uint32_t)(pp_btbar >= lis && sc == PP_NBB - 1u);
    v = pp_btbar < lis ? (pp_btbar & 7u) : sec == 2u ? 8u + (sc - 16u) : (sc >= 20u ? sc - 20u : sc) & 7u;
    {   /* the dynamics: a slow dawn while you listen, the pulse's verse, the tune's, the pedal's build, the full last verse, the long fade */
        float y = (float)pos / 16.0f;
        float x = (float)sc + y, ph = 0.07f * fm_sinf(3.14159f * (x - 4.0f * (float)(int32_t)(x / 4.0f)) / 4.0f);   /* (each four-bar phrase swells and ebbs) */
        eo_vg_dyn = pp_btbar < lis ? 0.2f + 0.1f * ((float)pp_btbar + y) / (float)lis   /* (very soft and dark to begin) */
                  : last ? 0.9f - 0.6f * y
                  : sec == 0u ? 0.3f + 0.08f * x / 8.0f + ph
                  : sec == 1u ? 0.42f + 0.1f * (x - 8.0f) / 8.0f + ph
                  : sec == 2u ? 0.45f + 0.55f * (x - 16.0f) / 4.0f   /* (the crescendo into the last verse) */
                  : 1.0f - (x > 26.0f ? 0.08f * (x - 26.0f) / 2.0f : 0.0f);
    }
    if (pos == 0u) {                         /* each bar: the pad's chord (high, above you), the bass (the chord's lowest note, low, under you) */
        int32_t b = 67;
        for (k = 0; k < 3u; k++) {
            eo_vg_pad[k] = pp_vg_up(PP_PRV[last ? 0u : v][2u + k], b);
            b = eo_vg_pad[k] + 1;
        }
        eo_vg_pad[3] = sec >= 2u && pp_btbar >= lis ? eo_vg_pad[0] + 12 : -1;
        if (pp_btbar < lis || sec == 0u)       /* (the pad stays out of the way while the arpeggio carries the first verse: just a breath of it) */
            eo_vg_pad[1] = eo_vg_pad[2] = -1;
        eo_vg_pad_trig++;
        eo_vg_bs = -1;                       /* (no held low bass: it wobbled in small earbuds; the figure's own low note carries the bass) */
        if (pp_btbar == 0u || (pp_btbar >= lis && (sc == 0u || sc == 8u || sc == 20u || last))) {   /* a bell at each new section (and the first bar) */
            eo_vg_bl = pp_vg_up((int32_t)PP_CH[ch][0], 84);
            eo_vg_bl_trig++;
        }
        if (pp_btbar >= lis && (sc == 20u || last)) {   /* a timpani stroke where the big sections land (no percussion before the build into the last verse, about a minute in) */
            eo_vg_tm_v = 1.0f;
            eo_vg_tm_trig++;
        }
        if (pp_btbar >= lis && sc == 19u) {   /* the gong swells for a bar, with the timpani roll, to strike as the last verse lands */
            eo_vg_gg_len = 8.0f * (float)PP_PER[13] / 1000.0f;
            eo_vg_gg_trig++;
        }
    }
    if (last) {                              /* the end: the arpeggio rolls up a C chord from its low C */
        static const int8_t RL[6] = {36, 48, 67, 72, 76, 79};
        if (pos < 6u) {
            eo_vg_ar = RL[pos];
            eo_vg_ar_v = pos == 0u ? 1.2f : 0.8f;
            eo_vg_ar_dk = 0.99996f;
            eo_vg_ar_trig++;
        }
        return;
    }
    if (pp_btbar >= lis && sc == 19u && (pos & 1u) == 0u && pos >= 4u) {   /* the timpani roll into the last verse, growing */
        eo_vg_tm_v = 0.3f + 0.6f * (float)(pos - 4u) / 12.0f;
        eo_vg_tm_trig++;
    }
    {   /* the Well-Tempered figure, the engine of the piece, every sixteenth from the first bar: the chord's lowest note (often not its root) plucked just under your notes, then the rest of the chord climbing above them, the top three twice */
        uint32_t h = pos & 7u;
        int32_t n1 = pp_vg_up(PP_PRV[v][1], 67), n2 = pp_vg_up(PP_PRV[v][2], n1 + 1), n3 = pp_vg_up(PP_PRV[v][3], n2 + 1), n4 = pp_vg_up(PP_PRV[v][4], n3 + 1);
        int32_t F[5];
        F[0] = PP_PRV[v][0];
        F[1] = n1;
        F[2] = n2;
        F[3] = n3;
        F[4] = n4;
        eo_vg_ar = F[FIG[h]];
        eo_vg_ar_v = h == 0u ? 1.15f : h == 1u ? 0.75f : (h == 2u || h == 5u) ? 0.7f : 0.58f;
        eo_vg_ar_dk = h == 0u ? 0.99995f : 0.99985f;   /* (the low note rings through the half bar, as Bach's held bass does) */
        eo_vg_ar_trig++;
        pp_pr_arp_n++;
        if (h == 0u)
            pp_pr_bs_n++;
    }
    if (pp_thin_on || pp_btbar < lis)
        return;
    if (ev && sec >= 2u) {                   /* the pulse: the chord's top note, high, in even eighths (the heartbeat of the big ending: from the bridge on) */
        eo_vg_pl = pp_vg_up(PP_PRV[v][4], 76);
        eo_vg_pl_trig++;
    }
    if (ev && sec != 0u) {                   /* the tune, from the repeat on (an octave up in the last verse) */
        int8_t n = PP_PRM[v][e8];
        if (n != 0) {
            eo_vg_ld = n < 0 ? -1 : n + (sec == 3u ? 12 : 0);
            eo_vg_ld_trig++;
            if (n > 0)
                pp_pr_ld_n++;
        }
    }
}
static volatile uint32_t pp_mb_bx_n, pp_mb_th_n, pp_mb_dr_n;   /* Level 15: music-box tines, theremin notes, drum hits so far (the tests count them) */
/* Level 15's music box (DRAFT, an original tune leaning on its neighbours the way Fur Elise does, not Beethoven's): one bar a chord of Am E7 Am Am C G Am E7, in eighths; 0 holds. G sharp sings over E7 */
static const int8_t PP_MBM[8][8] = {
    {81, 80, 81, 0, 76, 0, 72, 0}, {80, 0, 76, 0, 74, 0, 71, 0}, {72, 0, 76, 0, 81, 0, 84, 0}, {83, 81, 0, 0, 76, 0, 0, 0},
    {79, 0, 84, 0, 83, 0, 79, 0}, {79, 0, 83, 0, 86, 0, 83, 0}, {84, 0, 81, 0, 76, 0, 72, 0}, {80, 0, 0, 0, 83, 0, 80, 0}};
static const int8_t PP_MBT[12] = {76, 74, 72, 76, 79, 74, 72, 71, 77, 79, 77, 80};   /* the theremin: one long note a bar (the verse, then the bridge F C Dm E7) */
static void pp_box_pos(uint32_t pos)         /* one sixteenth of Level 15 (music box): the music box, the beat, the bass, the strings, the theremin, the dynamics */
{
    uint32_t lis = 2u * PP_CYC[14], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, e8 = pos >> 1, ev = (pos & 1u) == 0u, last, m, sec = pp_sec, k, beat;
    int32_t r;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB) {
        eo_mb_th = -1;
        eo_mb_st[0] = eo_mb_st[1] = eo_mb_st[2] = -1;
        eo_mb_st_trig++;
        return;
    }
    last = (uint32_t)(pp_btbar >= lis && sc == PP_NBB - 1u);
    m = pp_btbar < lis ? (pp_btbar & 7u) : (sc >= 20u ? sc - 20u : sc) & 7u;
    r = (int32_t)PP_CH[ch][0];
    beat = pos >> 2;
    {   /* the dynamics: a lone music box, very soft; the beat comes in and it grows; the bridge winds down to almost nothing, then the record catches and the last verse is full; it fades out */
        float y = (float)pos / 16.0f, x = (float)sc + y;
        eo_mb_dyn = pp_btbar < lis ? 0.25f : last ? 0.8f - 0.6f * y : sec == 0u ? 0.35f + 0.2f * x / 8.0f : sec == 1u ? 0.6f + 0.15f * (x - 8.0f) / 8.0f : sec == 2u ? 0.45f - 0.15f * (x - 16.0f) / 4.0f : 1.0f;
        eo_mb_wind = sec == 2u && pp_btbar >= lis && sc == 19u && pos >= 8u ? 0.0f : 1.0f;   /* (the tape-stop: the record grinds to a halt at the end of the bridge, then catches) */
        eo_mb_crk = sec == 2u ? 0.6f : 0.3f;
        eo_mb_flt = pp_btbar < lis ? 0.15f + 0.1f * ((float)pp_btbar + y) / (float)lis   /* (the DJ's filter: the loop starts muffled, opens through the first verse, wide open after; shut down in the bridge) */
                  : sec == 0u ? 0.3f + 0.6f * x / 8.0f : sec == 2u ? 0.35f : 1.0f;
        eo_mb_chop = 1.0f;
        if (pp_btbar >= lis && sec != 2u && (m == 3u || m == 7u) && pos >= 12u && (pos & 1u))
            eo_mb_chop = 0.0f;               /* (the chop: the last beat of a phrase is cut up, a sixteenth on, a sixteenth off) */
    }
    if (last) {
        if (pos == 0u) {
            eo_mb_bx = 81;
            eo_mb_bx_v = 1.0f;
            eo_mb_bx_trig++;
            eo_mb_th = 81;
            eo_mb_th_trig++;
            eo_mb_st[0] = 69;
            eo_mb_st[1] = 72;
            eo_mb_st[2] = 76;
            eo_mb_st_trig++;
            eo_mb_bs = 45;
            eo_mb_bs_trig++;
            eo_mb_kk_trig++;
        }
        if (pos == 8u) {
            eo_mb_th = -1;
            eo_mb_th_trig++;
        }
        return;
    }
    if (ev) {                                /* the music box: the tune (softer in the bridge, where the strings and the theremin sing) */
        int8_t n = PP_MBM[m][e8];
        if (pp_btbar >= lis && sec == 2u)
            n = (e8 & 1u) ? 0 : (int8_t)(PP_MBT[8u + (sc - 16u)] + 12 - (e8 == 2u ? 3 : e8 == 4u ? 5 : e8 == 6u ? 7 : 0));
        if (n > 0 && !pp_thin_on) {
            eo_mb_bx = n;
            eo_mb_bx_v = e8 == 0u ? 1.0f : 0.8f;
            eo_mb_bx_trig++;
            pp_mb_bx_n++;
        }
    }
    if (pp_btbar < lis)
        return;
    if (pos == 0u || pos == 10u) {           /* the bass: plucked on the one and just before three (the trip-hop lope), under your notes */
        eo_mb_bs = 36 + r;
        if (eo_mb_bs > 47)
            eo_mb_bs -= 12;
        eo_mb_bs_trig++;
    }
    if (!pp_thin_on && !(sec == 2u && !(sc == 19u && pos < 8u)) && (sec != 0u || sc >= 2u)) {   /* the break, chopped off a funk record: kick on the one and the and of three, snare on two and four, ghost notes around them, hats in sixteenths; the kick alone at first; at a phrase's end the snare stutters; the bridge drops it, it plays half a bar before the tape-stop */
        uint32_t kick = (uint32_t)(pos == 0u || pos == 10u || (sec >= 1u && pos == 3u)), snare = (uint32_t)(pos == 4u || pos == 12u), ghost = (uint32_t)(pos == 7u || pos == 9u || pos == 15u);
        uint32_t full = (uint32_t)(sec != 0u || sc >= 4u);
        if (kick) {
            eo_mb_kk_trig++;
            pp_mb_dr_n++;
        }
        if (full && (snare || (ghost && sec >= 1u))) {
            eo_mb_sn_v = snare ? 1.0f : 0.28f;
            eo_mb_sn_trig++;
            pp_mb_dr_n++;
        }
        if (full && sec >= 1u && (m == 3u || m == 7u) && pos >= 13u) {   /* (the stutter) */
            eo_mb_sn_v = 0.5f + 0.15f * (float)(pos - 13u);
            eo_mb_sn_trig++;
        }
        if (full) {
            eo_mb_hh_v = (pos & 3u) == 0u ? 0.7f : (pos & 1u) ? 0.3f : 0.5f;
            eo_mb_hh_trig++;
        }
    }
    if (pos == 0u) {                         /* the strings: the chord, dark and slow, from the repeat on (above you) */
        uint32_t on = (uint32_t)(sec >= 1u && !pp_thin_on);
        int32_t b = 67;
        for (k = 0; k < 3u; k++) {
            int32_t n = (int32_t)PP_CH[ch][k];
            while (n < b)
                n += 12;
            eo_mb_st[k] = on ? n : -1;
            b = n + 1;
        }
        eo_mb_st_trig++;
        if (sec >= 1u && !pp_thin_on) {      /* the theremin: one long note a bar, from the repeat on */
            eo_mb_th = PP_MBT[sec == 2u ? 8u + (sc - 16u) : m] + (sec == 3u ? 12 : 0);
            eo_mb_th_trig++;
            pp_mb_th_n++;
        } else if (eo_mb_th >= 0) {
            eo_mb_th = -1;
            eo_mb_th_trig++;
        }
        beat = 0u;
    }
    (void)beat;
}
static volatile uint32_t pp_sw_bs_n, pp_sw_ld_n, pp_sw_dr_n;   /* Level 16: bass sixteenths, lead notes, drum hits so far (the tests count them) */
/* Level 16's hook (DRAFT, original): the chorus in E minor, and the verse's line for the last verse (Cm Ab Bb B: its E flat is the B chord's D sharp, the same note); in eighths; 0 holds, -1 rests */
static const int8_t PP_SWJ[8][8] = {
    {79, 0, 0, 76, 0, 0, 71, 0}, {76, 0, 0, 79, 0, 0, 84, 0}, {86, 0, 0, 0, 81, 0, 78, 0}, {79, 0, 0, 0, 0, 0, 0, 0},
    {79, 0, 0, 76, 0, 0, 71, 0}, {76, 0, 0, 79, 0, 0, 84, 0}, {86, 0, 0, 0, 81, 0, 78, 0}, {79, 0, 0, 0, 0, 0, 74, 0}};   /* (draft 3: the chorus in E minor, Em C D Em Em C D G) */
static const int8_t PP_SWM[4][8] = {
    {79, 0, 0, 75, 0, 0, 72, 0}, {74, 0, 0, 79, 0, 0, 83, 0}, {84, 0, 0, 0, 81, 0, 76, 0}, {78, 0, 0, 0, 0, 0, 75, 0}};   /* (the last verse's way in: Cm G Am B) */
/* Level 16's hook (DRAFT): draft 3's melody, with a small figure (the note, the scale step below it, the note held) placed by hand: on the notes that start the sequence and its echo, never where the sequence lands or resolves (those are plain held notes). The step below follows the key: in E minor G dips to F sharp (a half step) and E to D; in the C minor way in, G dips to F and D to C. {start, length, note} in 48ths of a bar, -1 ends. The chorus (Em C D Em Em C D G) */
static const int8_t SWF0[] = {0, 2, 79, 3, 2, 78, 6, 11, 79, 18, 17, 76, 36, 11, 71, -1};   /* Em: G F# G, E, B */
static const int8_t SWF1[] = {0, 2, 76, 3, 2, 74, 6, 11, 76, 18, 17, 79, 36, 11, 84, -1};   /* C: E D E, G, C (the sequence, a step up) */
static const int8_t SWF2[] = {0, 23, 86, 24, 11, 81, 36, 11, 78, -1};                         /* D: the sequence lands: plain */
static const int8_t SWF3[] = {0, 47, 79, -1};                                                  /* Em: it resolves: one held G */
static const int8_t SWF6[] = {0, 23, 86, 24, 2, 81, 27, 2, 79, 30, 5, 81, 36, 11, 78, -1};   /* D: the echo, the figure moved to the A (A G A) */
static const int8_t SWF7[] = {0, 35, 79, 36, 11, 74, -1};                                      /* G: the phrase ends: plain */
static const int8_t *const SWFJ[8] = {SWF0, SWF1, SWF2, SWF3, SWF0, SWF1, SWF6, SWF7};
/* the last verse's way in (Cm G Am B) */
static const int8_t SWV0[] = {0, 2, 79, 3, 2, 77, 6, 11, 79, 18, 17, 75, 36, 11, 72, -1};   /* Cm: G F G */
static const int8_t SWV1[] = {0, 2, 74, 3, 2, 72, 6, 11, 74, 18, 17, 79, 36, 11, 83, -1};   /* G: D C D */
static const int8_t SWV2[] = {0, 23, 84, 24, 11, 81, 36, 11, 76, -1};                         /* Am: lands: plain */
static const int8_t SWV3[] = {0, 35, 78, 36, 11, 75, -1};                                      /* B: the door: plain */
static const int8_t *const SWFV[4] = {SWV0, SWV1, SWV2, SWV3};
static const int8_t SWFE[] = {0, 40, 83, -1};   /* the end: one long B, ringing over the E minor */
static void pp_wave_pos(uint32_t pos)        /* one sixteenth of Level 16 (synthwave) */
{
    uint32_t lis = 2u * PP_CYC[15], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, ev = (pos & 1u) == 0u, last, sec = pp_sec, k, major, phr;
    int32_t r, lo;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB) {
        eo_sw_pad[0] = eo_sw_pad[1] = eo_sw_pad[2] = eo_sw_ld = -1;
        eo_sw_pad_trig++;
        return;
    }
    last = (uint32_t)(pp_btbar >= lis && sc == PP_NBB - 1u);
    major = (uint32_t)(ch == 0u || ch == 2u || ch == 3u);
    phr = pp_btbar < lis ? (pp_btbar & 7u) : sc >= 20u ? (sc - 20u) & 7u : sc & 7u;
    r = (int32_t)PP_CH[ch][0];
    lo = 29 + ((r - 5 + 12) % 12);           /* (the bass's low note, F1 to E2; its octave stays under your notes) */
    {   /* the dynamics and the light: night while you listen (dark, filtered), the minor verse growing, the sunrise (the chorus in major, bright and open), the bridge's neon, the last verse dark then bright */
        float y = (float)pos / 16.0f, x = (float)sc + y;
        eo_sw_dyn = pp_btbar < lis ? 0.35f + 0.15f * ((float)pp_btbar + y) / (float)lis : last ? 0.95f - 0.5f * y : sec == 0u ? 0.5f + 0.25f * x / 8.0f : sec == 1u ? 0.9f : sec == 2u ? 0.6f + 0.35f * (x - 16.0f) / 4.0f : 1.0f;
        eo_sw_br = (pp_btbar >= lis && (sec == 1u || (sec == 3u && sc >= 24u) || last)) ? 0.95f : 0.25f;   /* (dark in C minor; the far key, E minor, bright and open) */
        (void)major;
    }
    if (pos == 0u && (pp_btbar == lis - 1u || (pp_btbar >= lis && (sc == 7u || sc == 23u)))) {   /* a riser into each far-away chorus */
        eo_sw_rs_len = 8.0f * (float)PP_PER[15] / 1000.0f;
        eo_sw_rs_trig++;
    }
    if (pos == 0u) {                         /* the pad: the chord above you */
        int32_t b = 67;
        for (k = 0; k < 3u; k++) {
            int32_t n = (int32_t)PP_CH[ch][k];
            while (n < b)
                n += 12;
            eo_sw_pad[k] = n;
            b = n + 1;
        }
        eo_sw_pad_trig++;
    }
    if (last) {
        if (pos == 0u) {
            eo_sw_kk_trig++;
            eo_sw_sn_v = 1.0f;
            eo_sw_sn_trig++;
            eo_sw_bar_smp = 16.0f * (float)pp_beat_per * 0.5f * 44.1f;
            eo_sw_fig = SWFE;
            eo_sw_fig_trig++;
            eo_sw_bs = 40;
            eo_sw_bs_trig++;
        }
        return;
    }
    if (!pp_thin_on && (pp_btbar >= 2u || ev)) {   /* the bass: sixteenths bouncing between the root and its octave (eighths at first) */
        eo_sw_bs = lo + ((pos & 1u) ? 12 : 0);
        if (pp_btbar < 2u)
            eo_sw_bs = lo + ((pos & 2u) ? 12 : 0);
        eo_sw_bs_trig++;
        pp_sw_bs_n++;
    }
    {   /* the arpeggio: up the chord in sixteenths, high above you, each note echoed three sixteenths later, quieter (a dotted-eighth delay) */
        static const uint8_t UP[8] = {0, 1, 2, 3, 2, 1, 2, 3};
        int32_t t[4], b = 72;
        for (k = 0; k < 3u; k++) {
            int32_t n = (int32_t)PP_CH[ch][k];
            while (n < b)
                n += 12;
            t[k] = n;
            b = n + 1;
        }
        t[3] = t[0] + 12;
        if (pp_btbar >= 4u || pp_btbar >= lis) {
            eo_sw_ar = t[UP[pos & 7u]];
            eo_sw_ar_v = ((pos & 3u) == 0u ? 0.8f : 0.55f) * (pos >= 3u ? 1.0f : 0.9f);
            eo_sw_ar_trig++;
        }
    }
    if (pp_btbar < lis || pp_thin_on)
        return;
    if (!(sec == 2u && sc < 18u)) {          /* the drums: kick on every beat, the gated snare on two and four, hats in sixteenths (open on the offbeats in the chorus); toms down the kit at a phrase's end */
        uint32_t fill = (uint32_t)((phr == 7u || sc == 19u) && pos >= 12u);
        if ((pos & 3u) == 0u && !fill) {
            eo_sw_kk_trig++;
            pp_sw_dr_n++;
        }
        if ((pos == 4u || pos == 12u) && !fill) {
            eo_sw_sn_v = 1.0f;
            eo_sw_sn_trig++;
            pp_sw_dr_n++;
        }
        if (!fill && (sec != 0u || sc >= 2u)) {
            eo_sw_hh_v = (pos & 3u) == 2u ? (major ? 1.0f : 0.6f) : 0.35f;
            eo_sw_hh_trig++;
        }
        if (fill) {
            static const int16_t TM[4] = {220, 165, 130, 98};
            eo_sw_tm = TM[pos - 12u];
            eo_sw_tm_trig++;
            pp_sw_dr_n++;
        }
    }
    if (pos == 0u) {                         /* the lead: the hook in rhythmic figures, in the chorus and the last verse; a figure a bar (the voice plays it on its own clock, so triplets fit) */
        const int8_t *f = 0;
        if (sec == 1u)
            f = SWFJ[sc - 8u];
        else if (sec == 3u)
            f = sc < 24u ? SWFV[sc - 20u] : SWFJ[sc - 24u];
        eo_sw_bar_smp = 8.0f * (float)pp_beat_per * 44.1f;
        eo_sw_fig = f;
        eo_sw_fig_trig++;
        if (f)
            for (k = 0; f[k * 3u] >= 0; k++)
                pp_sw_ld_n++;
    }
}
static volatile uint32_t pp_ds_bs_n, pp_ds_ar_n, pp_ds_hh_n;   /* Level 8: bass sixteenths, arpeggio notes, hats so far */
static void pp_disco_pos(uint32_t pos)       /* one sixteenth of Level 8 (disco, Moroder): the sequenced bass, the arpeggio, the hats, the clap, the strings, the filter's journey */
{
    uint32_t lis = 2u * PP_CYC[7], ch = pp_ch_now, sc = pp_btbar >= lis ? pp_btbar - lis : 0u, brk = (uint32_t)(pp_sec == 2u && !pp_thin_on), k;
    int32_t r;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB)
        return;
    r = 36 + (int32_t)(PP_CH[ch][0] % 12u);
    r = r > 41 ? r - 12 : r;                 /* (C2, A1) */
    {   /* the filter's journey: dark at the start, opening bar by bar; the breakdown sweeps it up from closed */
        float f = pp_btbar < lis ? 0.15f : 0.25f + 0.6f * (float)(sc < 16u ? sc : 16u) / 16.0f;
        if (brk)
            f = 0.1f + 0.9f * ((float)(sc - 16u) + (float)pos / 16.0f) / 4.0f;
        eo_ds_sweep = f;
    }
    if (!brk) {                              /* the bass: root, octave, fifth, octave, every sixteenth (the machine never stops), the downbeats harder */
        static const int8_t BQ[4] = {0, 12, 7, 12};
        eo_ds_bs_n = r + BQ[pos & 3u];
        eo_ds_bs_acc = (pos & 3u) == 0u ? 1.0f : 0.55f;
        eo_ds_bs_trig++;
        pp_ds_bs_n++;
    }
    if (pp_btbar >= 2u && (pp_btbar >= lis || pp_btbar >= 2u)) {   /* the arpeggio: up the chord and its octave in sixteenths (it joins in the third bar) */
        int32_t a[4];
        a[0] = 60 + (int32_t)(PP_CH[ch][0] % 12u);
        a[1] = 60 + (int32_t)(PP_CH[ch][1] % 12u);
        a[2] = 60 + (int32_t)(PP_CH[ch][2] % 12u);
        for (k = 1; k < 3u; k++)
            if (a[k] < a[k - 1u])
                a[k] += 12;
        a[3] = a[0] + 12;
        eo_ds_ar_n = a[pos & 3u] + (((pos >> 2) & 1u) ? 12 : 0);
        eo_ds_ar_trig++;
        pp_ds_ar_n++;
    }
    {   /* the hats: a closed tick every sixteenth, an open hat on every off-beat eighth (the disco hat) */
        eo_ds_hh_open = (uint8_t)((pos & 3u) == 2u);
        eo_ds_hh_v = eo_ds_hh_open ? 0.9f : ((pos & 1u) ? 0.35f : 0.55f);
        if (pp_btbar >= 1u || eo_ds_hh_open) {
            eo_ds_hh_trig++;
            pp_ds_hh_n++;
        }
    }
    if ((pos == 4u || pos == 12u) && pp_btbar >= lis / 2u)   /* the clap on 2 and 4 */
        eo_ds_cp_trig++;
    if (pos == 0u) {                         /* the string machine: from the repeat on (and through the breakdown), holding the chord */
        for (k = 0; k < 3u; k++)
            eo_ds_pd[k] = PP_OCT + 12 + (int32_t)PP_CH[ch][k];
        eo_ds_pd_vol = (pp_btbar >= lis + 8u && !pp_thin_on) ? 1.0f : 0.0f;
    }
}
static void pp_rock_step(uint32_t step)     /* one eighth of Level 5 (rock): the rhythm guitar (palm-muted chugs, open power chords), the crash, the tapping */
{
    uint32_t emb = pp_emb, bm = (pp_sec == 2u) || pp_thin_on, ch = pp_ch_now, lis = 2u * PP_CYC[4], sc = pp_btbar >= lis ? pp_btbar - lis : 0u, open;
    int32_t r;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB)
        return;
    r = 40 + (int32_t)((PP_CH[ch][0] + 8u) % 12u);   /* the power chord's root, low: E2 to D#3 */
    if (step == 0u && pp_btbar >= lis && (sc == 0u || sc == 8u || sc == 16u || sc == 20u || (emb >= 2u && (sc & 3u) == 0u))) {   /* a crash on the big downbeats */
        eo_rk_crv = (sc & 7u) == 0u || sc == 20u ? 1.0f : 0.6f;
        eo_rk_cr_trig++;
        pp_rk_cr_n++;
    }
    if (pp_rk_stop) {                        /* the stop: one open chord on beat 3, left to ring under the tapped run */
        if (step != 4u)
            return;
        open = 1u;
    } else if (bm) {                                /* the bridge: one big chord a bar, left to ring (the synth stabs take over) */
        if (step != 0u)
            return;
        open = 1u;
    } else {
        open = (uint32_t)(step == 0u || step == 3u || (pp_btbar >= lis + 8u && step == 6u) || (pp_fill && step >= 4u));   /* the riff: open chords on 1, the and of 2, (from the repeat) 4; the rest palm-muted chugs */
    }
    eo_rk_gt[0] = r;
    eo_rk_gt[1] = open ? r + 7 : -1;
    eo_rk_gt[2] = open ? r + 12 : -1;
    eo_rk_mute = (uint8_t)!open;
    eo_rk_gvel = open ? 1.0f : 0.8f;
    eo_rk_gt_trig++;
    pp_rk_gt_n++;
    if (0) {                                 /* (the tapped run: taken out, it did not suit the song) */
        eo_rk_tap[0] = 60 + (int32_t)PP_CH[ch][0];
        eo_rk_tap[1] = 60 + (int32_t)PP_CH[ch][1] + (PP_CH[ch][1] < PP_CH[ch][0] ? 12 : 0);
        eo_rk_tap[2] = 60 + (int32_t)PP_CH[ch][2] + (PP_CH[ch][2] < PP_CH[ch][0] ? 12 : 0);
        eo_rk_tap_gap = (uint32_t)pp_beat_per * 441u / 30u;   /* (a sixteenth-note triplet: a sixth of a beat) */
        eo_rk_tap_trig++;
        pp_rk_tap_n++;
    }
}
static void pp_reggae_pos(uint32_t pos)      /* one sixteenth of Level 4 (reggae, pos 0..15 in the bar): the double skank on 2 and 4, the organ bubble between, the dub throws */
{
    uint32_t emb = pp_emb, bm = (pp_sec == 2u) || pp_thin_on, j, lis = 2u * PP_CYC[3], ch = pp_ch_now;
    if (ch >= PP_NCH || pp_btbar >= lis + PP_NBB)
        return;
    if (pos == 0u) {
        eo_rg_throw = (uint8_t)(pp_sec == 2u && !pp_thin_on && emb >= 1u);   /* the bridge: every skank goes into the echo (a dub section) */
        eo_rg_dub = (uint8_t)(pp_sec == 2u && !pp_thin_on);                 /* and the tape echo runs: a dotted eighth, feeding back */
        eo_rg_td_len = (uint32_t)pp_beat_per * 3u * 2205u / 200u;           /* (a dotted eighth: three sixteenths, in half-rate samples) */
    }
    if ((pos == 4u || pos == 8u || pos == 12u) && !pp_thin_on && pp_btbar >= lis) {   /* the spring: a splash on random hits (often in the bridge, now and then elsewhere) */
        uint32_t h = pp_hash(pp_btbar * 16u + pos + 77u) % 8u;
        if ((pp_sec == 2u && h < 3u) || (pp_sec != 2u && emb >= 1u && h == 0u && pos != 8u)) {
            eo_rg_spr_trig++;
            pp_rg_spr_n++;
        }
    }
    if (pos == 12u && pp_fill && !bm && emb >= 1u && pp_btbar >= lis) {   /* the end of a phrase: the last skank and the cross-stick are thrown into the echo */
        eo_rg_throw = 1u;
        pp_rg_thr_n++;
    }
    if (pos == 4u || pos == 12u || (!bm && (pos == 5u || pos == 13u))) {   /* the skank: a choppy chord on 2 and 4, struck twice (down and up, a sixteenth apart); once in the bridge */
        for (j = 0; j < 3u; j++)
            eo_rg_sk[j] = PP_OCT + 12 + (int32_t)PP_CH[ch][j];
        eo_rg_sk_vel = (pos & 1u) ? 0.6f : 0.95f;
        eo_rg_sk_trig++;
        pp_rg_sk_n++;
    }
    if (emb >= 1u && !bm && (pos == 2u || pos == 3u || pos == 10u || pos == 11u)) {   /* the organ bubble: a low chord then a higher one, on the sixteenths before each skank */
        for (j = 0; j < 3u; j++)
            eo_rg_og[j] = PP_OCT + (pos & 1u ? 12 : 0) + (int32_t)PP_CH[ch][j];
        eo_rg_og_vel = (pos & 1u) ? 0.55f : 0.75f;
        eo_rg_og_trig++;
        pp_rg_og_n++;
    }
}
static volatile uint32_t pp_tw_bs_n, pp_tw_dr_n;   /* Level 18: bass notes and drum hits so far (the tests count them) */
static void pp_theme_pos(uint32_t pos)       /* one sixteenth of Level 18 (the Ear Olympics theme): the bass's pulse, the drums, and at each bar the figure for the lead and the brass (the voice plays those at their own times) */
{
    uint32_t lis = 2u * PP_CYC[17], b = pp_btbar, sc = b >= lis ? b - lis : 0u, fig, m, ch, nch, mask, build;
    int32_t ks, nks, tr, low, nlow;
    float v;
    if (b >= lis + PP_NBB || pp_ch_now >= PP_NCH) {
        eo_tw_bs[0] = eo_tw_bs[1] = -1;
        eo_tw_dr = 0u;
        return;
    }
    ch = pp_th_chord(b, &ks, &fig, &tr, &m);
    low = ((int32_t)PP_CH[ch][0] + ks + 120) % 12;
    low += low < 4 ? 36 : 24;                        /* (the root, low: G1; C to E flat an octave up so they are not too deep to hear) */
    build = (uint32_t)(m >= 4u && m <= 7u);
    if (pos == 0u) {                                 /* a bar: its figure, its levels, how long it is */
        float lift = (b >= lis && sc >= 28u && sc < 36u) ? 1.08f : (b >= lis && sc >= 36u && sc < 40u) ? 1.14f : 1.0f, bi = (float)(m - 4u);
        uint8_t pun = (uint8_t)(fig >= 26u && fig <= 29u), sec = (uint8_t)(b >= lis);
        eo_tw_fig = fig;
        eo_tw_tr = tr;
        eo_tw_bar_smp = 8.0f * (float)pp_beat_per * 44.1f;
        eo_tw_mute = pp_thin_on;
        eo_tw_swell = (uint8_t)(m == 3u);
        eo_tw_vol[0] = (m == 1u || m == 3u ? 0.45f : m == 12u ? (sc < 20u ? 0.50f : 0.58f) : 0.62f) * lift;
        eo_tw_vol[1] = (build ? 0.30f + 0.16f * bi : pun ? 0.72f : m == 3u ? 0.75f : m == 11u ? 0.45f : m == 12u ? (sc < 20u ? 0.34f : 0.50f) : m == 9u ? (sc < 12u ? 0.40f : 0.55f) : 0.47f) * lift;
        eo_tw_vol[2] = (m == 12u ? 0.40f : 0.42f) * lift;
        eo_tw_vol[3] = (m == 12u ? (sc < 20u ? 0.50f : 0.62f) : m == 11u ? 0.48f : m == 9u ? (sc < 12u ? 0.50f : 0.60f) : 0.57f) * lift;
        (void)sec;
        eo_tw_bar_trig++;
    }
    mask = eo_twd[fig][pos];
    if (mask) {
        eo_tw_dr = mask;
        eo_tw_hv = (pos & 3u) == 0u ? 0.72f : 0.5f;
        eo_tw_dr_trig++;
        pp_tw_dr_n++;
    }
    eo_tw_bs[0] = eo_tw_bs[1] = -1;
    if (m <= 1u || build || m == 11u || m == 14u) {  /* the pulse: a deep note on every sixteenth, accented on the beats, with a quieter octave layer that creeps up now and then */
        int32_t up = low + 12;
        v = (pos & 3u) == 0u ? 0.88f : 0.60f;
        if (build)
            v += 0.03f * (float)(m - 4u);
        if (m == 1u && pos >= 14u)
            v = 0.0f;                                /* (the F comes in held, two sixteenths early) */
        else if (pos == 7u || (m == 1u ? (pos >= 11u && pos <= 13u) : pos == 15u))
            up = low + 24;
        if (v > 0.0f) {
            eo_tw_bs[0] = low;
            eo_tw_bsv[0] = v > 1.0f ? 1.0f : v;
            eo_tw_bs[1] = up;
            eo_tw_bsv[1] = (pos & 3u) == 0u ? 0.44f : 0.38f;
            eo_tw_bl = 55.0f;
            eo_tw_bs_trig++;
            pp_tw_bs_n++;
        }
    }
    if ((m == 1u || m == 2u) && pos == 14u) {        /* the next chord, anticipated: its root, held (the F, then the A under the climb) */
        nch = pp_th_chord(b + 1u, &nks, &fig, &tr, &m);
        nlow = ((int32_t)PP_CH[nch][0] + nks + 120) % 12;
        nlow += nlow < 4 ? 36 : 24;
        eo_tw_bs[0] = nlow;
        eo_tw_bsv[0] = m == 2u ? 0.43f : 0.23f;
        eo_tw_bl = 7.0f * (float)pp_beat_per;
        eo_tw_bs_trig++;
        pp_tw_bs_n++;
    } else if (m == 9u && (pos == 0u || pos == 8u || (pos == 14u && sc >= 12u))) {   /* B: the root on the beat, a long note, no gallop */
        eo_tw_bs[0] = low + 12;
        eo_tw_bsv[0] = pos == 0u ? 0.70f : 0.55f;
        eo_tw_bl = (pos == 0u ? 6.5f : pos == 8u ? 5.0f : 1.5f) * (float)pp_beat_per;
        eo_tw_bs_trig++;
        pp_tw_bs_n++;
    } else if (m == 12u && (pos & 1u) == 0u) {      /* the montage: a driving eighth-note bass, the root, with the octave on the off-beats */
        eo_tw_bs[0] = (pos & 3u) == 2u ? low + 12 : low;
        eo_tw_bsv[0] = (pos & 3u) == 0u ? 0.80f : 0.58f;
        eo_tw_bl = 0.95f * (float)pp_beat_per;
        eo_tw_bs_trig++;
        pp_tw_bs_n++;
    } else if (m == 8u && pos == 0u) {               /* the end: one firm bass note under the chord, left to ring */
        eo_tw_bs[0] = low;
        eo_tw_bsv[0] = 0.62f;
        eo_tw_bl = 1800.0f;
        eo_tw_bs_trig++;
        pp_tw_bs_n++;
    }
}
static void pp_beat_tick(void)               /* every ms: a bass riff that walks to the next chord, short chord stabs, a kick and a brush (an eighth is pp_beat_per ms, 8 to a bar) */
{
    static uint32_t seen, acc, step;
    uint32_t fire = 0, j, r, nr, pn;
    if (pp_pro_on) {                         /* the sound check: quarter notes; four of count-in (brush clicks), then a bar a note, she plays on chord voices */
        static uint32_t pacc, pseen, ph;
        uint32_t b, half = 0u;
        if (pseen != pp_pro_sig) {
            pseen = pp_pro_sig;
            pacc = 0u;
            ph = 0u;
            pp_pro_beat = 0u;
        } else if (++pacc >= pp_beat_per) {  /* an eighth: the even ones are the beats of the check, the odd ones belong to the bed */
            pacc = 0u;
            ph++;
            if (ph & 1u)
                half = 1u;
            else
                pp_pro_beat = ph / 2u;
        } else {
            return;
        }
        b = pp_pro_beat;
        if (pp_pro_step != 0u && b >= 4u && b < 4u + 4u * PP_SCN[pp_pro_step])   /* (the test tone is alone: no bed) the bed: a bouncy, wobbly little bass line, ticks on the off-beats and a bubbly bloop now and then, all on the root and the fifth so it never fights her note */
            pp_bed((b - 4u) % 4u * 2u + half);
        if (half)
            return;
        if (b < 4u) {
            eo_brush_vel = b == 0u ? 0.95f : 0.65f;
            eo_brush_trig++;
        } else if (b < 4u + 4u * PP_SCN[pp_pro_step]) {
            if ((b - 4u) % 4u == 0u) {       /* a bar starts: her note, kick */
                int32_t d = PP_SC[pp_pro_step][(b - 4u) / 4u];
                pp_pro_deg = d;
                for (j = 0; j < CHORD_VOICES; j++)   /* step 1: the test tone (the note and its octave); step 2: the major chord on it */
                    eo_chord_note[j] = pp_pro_step == 0u ? (j == 0u ? PP_OCT + d : j == 1u ? PP_OCT + 12 + d : -1) : (j < 3u ? PP_OCT + d + (int32_t)PP_CH[0][j] : -1);
                eo_step_trig++;
                eo_brush_vel = 0.9f;
            } else {
                eo_brush_vel = 0.3f;
            }
            eo_brush_trig++;
        } else {                             /* the check is over */
            pp_pro_deg = -1;
            for (j = 0; j < CHORD_VOICES; j++)
                eo_chord_note[j] = -1;
            pp_pro_done = 1;
        }
        return;
    }
    if (pp_lag_k && --pp_lag_k == 0u)        /* Level 1's late drums */
        eo_step_trig++;
    if (pp_lag_s && --pp_lag_s == 0u) {
        eo_snare_vel = pp_lag_sv;
        eo_snare_trig++;
    }
    if (pp_lag_h && --pp_lag_h == 0u) {
        eo_brush_vel = pp_lag_hv;
        eo_brush_trig++;
    }
    if (pp_band != 0u || !pp_beat_on || pp_btbar >= 2u * PP_CYC[0] + PP_NBB)   /* the lo-fi extras are only for Level 1 */
        for (j = 0; j < 3u; j++)
            eo_xnote[j] = eo_padnote[j] = -1;
    if ((pp_band != 2u && pp_band != 1u) || !pp_beat_on || pp_btbar >= 2u * PP_CYC[pp_band] + PP_NBB)   /* and the funk's pad and sweep (and the pop's strings) are only for Levels 3 and 2 */
        eo_fk_pd_vol = 0.0f;
    if (pp_band != 2u || !pp_beat_on)
        eo_fk_soup = 0;
    if ((pp_band != 4u || !pp_beat_on) && eo_rk_so_note >= 0) {
        eo_rk_so_note = -1;
        eo_rk_so_trig++;
    }
    if (pp_band != 5u || !pp_beat_on)
        eo_dr_sol_vol = 0.0f;
    if (pp_band != 7u || !pp_beat_on)
        eo_ds_pd_vol = 0.0f;
    if (((pp_band != 9u && pp_band != 10u && pp_band != 12u) || !pp_beat_on) && (eo_bq_vn[0] >= 0 || eo_bq_vn[1] >= 0 || eo_bq_vn[2] >= 0))   /* (the synth orchestra's players stop) */
        eo_bq_vn[0] = eo_bq_vn[1] = eo_bq_vn[2] = -1;
    if (pp_band != 11u || !pp_beat_on) {      /* (Level 12's players stop) */
        eo_gs_org[0] = eo_gs_org[1] = eo_gs_org[2] = eo_gs_org[3] = -1;
        eo_gs_ld = eo_gs_bs = -1;
        eo_gs_ch[0] = eo_gs_ch[1] = eo_gs_ch[2] = -1;
    }
    if (pp_band != 17u || !pp_beat_on) {      /* (Level 18's band stops) */
        eo_tw_bs[0] = eo_tw_bs[1] = -1;
        eo_tw_dr = 0u;
        eo_tw_swell = 0u;
    }
    if (pp_band != 15u || !pp_beat_on) {      /* (Level 16's players stop) */
        eo_sw_pad[0] = eo_sw_pad[1] = eo_sw_pad[2] = eo_sw_ld = -1;
    }
    if (pp_band != 14u || !pp_beat_on) {      /* (Level 15's players stop) */
        eo_mb_th = eo_mb_st[0] = eo_mb_st[1] = eo_mb_st[2] = -1;
    }
    if (pp_band != 13u || !pp_beat_on) {      /* (Level 14's players stop) */
        eo_vg_pad[0] = eo_vg_pad[1] = eo_vg_pad[2] = eo_vg_pad[3] = -1;
        eo_vg_ld = eo_vg_bs = -1;
    }
    if ((pp_band != 9u && pp_band != 10u && pp_band != 12u) || !pp_beat_on) {
        eo_bq_bs = -1;
        eo_bq_br[0] = eo_bq_br[1] = eo_bq_br[2] = eo_bq_br[3] = -1;
    }
    if (pp_band != 8u || !pp_beat_on) {
        pp_d7 = 0;
        eo_bn_cm = -1;
        if (eo_bn_fl >= 0) {
            eo_bn_fl = -1;
            eo_bn_fl_trig++;
        }
    }
    if (!pp_beat_on && pp_keysemi) {         /* (back in C whenever the band stops: the ad breaks, the cards) */
        pp_keysemi = 0;
        eo_keymul = 1.0f;
    }
    if (pp_band != 6u || !pp_beat_on) {
        eo_st_rain = 0;
        if (eo_st_so >= 0) {
            eo_st_so = -1;
            eo_st_so_trig++;
        }
    }
    if (pp_band != 3u || !pp_beat_on)
        eo_rg_throw = eo_rg_dub = eo_rg_horn = 0;
    if (pp_band != 1u || !pp_beat_on)
        eo_pop_oct = 0;
    if (!pp_beat_on) {
        seen = pp_beat_sig;
        return;
    }
    pn = (pp_band == 0u && !pp_legacy) ? ((step & 1u) ? pp_beat_per - PP_SWING : pp_beat_per + PP_SWING) : pp_beat_per;
    if (pp_band == 10u && !pp_legacy) {        /* Level 11 (the waltz): rubato as a conductor would shape it (draft 5). The introduction starts broad and settles into tempo (the Viennese way). In a verse the music presses forward toward its high point, lingers a moment on the peak note, presses on through the F and the G7, and comes home in tempo; a short breath (a Luftpause) before each new section. The bridge (the trio) is steadier and a touch broader. The coda presses on into the last chord, which is held. So the chord changes cannot be counted, only heard. And the lilt: beat two early, beat three waits for it */
        uint32_t lis = 2u * PP_CYC[10], sc = pp_btbar >= lis ? pp_btbar - lis : 0u, m = (sc >= 20u ? sc - 20u : sc) & 7u;
        float f = 1.0f, y = (float)step / 12.0f;
        if (pp_btbar < lis) {
            float u = ((float)pp_btbar + y) / 4.0f;
            f = u < 1.0f ? 1.3f - 0.3f * u : 1.0f;   /* (the introduction: broad, then into tempo) */
        } else if (sc == PP_NBB - 1u) {
            f = 1.35f;                       /* (the held last chord) */
        } else if (pp_sec == 2u) {
            f = 1.05f - 0.04f * fm_sinf(3.14159f * ((float)(sc - 16u) + y) / 4.0f);   /* (the trio: steady, a little broad, a gentle push in its middle) */
        } else {
            static const float T0[8] = {1.0f, 0.96f, 0.93f, 0.97f, 0.94f, 0.92f, 0.91f, 0.97f}, T1[8] = {0.96f, 0.93f, 0.95f, 0.99f, 0.92f, 0.92f, 0.93f, 1.0f};
            f = T0[m] + (T1[m] - T0[m]) * y;     /* (the phrase's shape: pressing toward the middle, home in tempo) */
            if (m == 4u && step >= 6u && step < 9u)
                f += 0.16f;                      /* (the peak note, the high C: held a moment, like a singer would) */
            if (pp_sec == 3u && m >= 6u)
                f -= 0.06f * ((float)(m - 6u) + y);   /* (the coda presses on) */
            if (step == 11u && m == 7u && (sc == 7u || sc == 15u))
                f += 0.35f;                      /* (a breath before the next section) */
        }
        pn = (uint32_t)((float)pp_beat_per * f);
        pn = step % 6u < 2u ? pn - 42u : step % 6u >= 4u ? pn + 42u : pn;   /* (draft 3: a broader lilt, beat two about 85 ms early) */
    }   /* this eighth's length (Level 1 swings a little: the bar is as long as ever) */
    if (pp_lvl == PP_MED && pp_mhold == 1u)  /* a medley join: the band speeds up through the bar into the next song's tempo (an accelerando, eighth by eighth) */
        pn = (uint32_t)((int32_t)pp_beat_per + ((int32_t)pp_mper_to - (int32_t)pp_beat_per) * (int32_t)(step + 1u) / 8);
    else if (pp_lvl == PP_MED && pp_mhold == 3u)   /* the finale's last V broadens */
        pn = pp_beat_per * (100u + step * 3u) / 100u;
    else if (pp_lvl == PP_MED && pp_mhold == 2u)   /* and the home chord is held, wide (a triumphant last chord, not a stop) */
        pn = pp_beat_per * (140u + step * 16u) / 100u;
    if (pp_rew) {                            /* the pause is over: the first beat of the bar the music stopped in (that bar is set up again, not counted again) */
        pp_rew = 0;
        seen = pp_beat_sig;
        acc = 0u;
        step = 0u;
        fire = 1u;
        pp_tick_bar();
    } else if (seen != pp_beat_sig) {
        seen = pp_beat_sig;
        acc = 0u;
        step = 0u;
        fire = 1u;
        pp_tbar = 0u;
        pp_tick_bar();
    } else if (++acc >= pn) {
        acc = 0u;
        step = step + 1u >= (pp_band == 10u || pp_band == 11u ? 12u : 8u) ? 0u : step + 1u;   /* (Level 12, gospel, is in 12/8: twelve eighths too) */   /* (Level 11, the waltz: twelve eighths, two bars of three) */
        fire = 1u;
        if (step == 0u) {
            pp_tbar++;
            pp_tick_bar();
            if (pp_lvl == PP_MED)
                pp_med_filter(0u);
            pp_thin_on = pp_thin_req;           /* a bar the help ladder thins: for one bar, then it is over */
            if (pp_thin_on && pp_thin_n < 255u)
                pp_thin_n++;
            pp_thin_req = 0u;
        } else if (pp_lvl == PP_MED) {
            pp_med_filter(step);
        }
    } else if ((pp_band == 2u || pp_band == 3u || pp_band == 4u || pp_band == 6u || pp_band == 7u || pp_band == 8u || pp_band == 9u || pp_band == 11u || pp_band == 12u || pp_band == 13u || pp_band == 14u || pp_band == 15u || pp_band == 17u) && acc == pn / 2u && pp_beat_on) {   /* Levels 3, 4, 5, 7, 8 and 9: the sixteenths between the eighths */
        if (pp_band == 17u)
            pp_theme_pos(step * 2u + 1u);
        else if (pp_band == 11u)
            pp_gospel_pos(step * 2u + 1u);
        else if (pp_band == 12u)
            pp_vivace_pos(step * 2u + 1u);
        else if (pp_band == 13u)
            pp_prelude_pos(step * 2u + 1u);
        else if (pp_band == 14u)
            pp_box_pos(step * 2u + 1u);
        else if (pp_band == 15u)
            pp_wave_pos(step * 2u + 1u);
        else if (pp_band == 9u)
            pp_baroque_pos(step * 2u + 1u);
        else if (pp_band == 8u)
            pp_bossa_pos(step * 2u + 1u);
        else if (pp_band == 7u)
            pp_disco_pos(step * 2u + 1u);
        else if (pp_band == 6u)
            pp_storm_pos(step * 2u + 1u);
        else if (pp_band == 4u)
            pp_rock_solo(step * 2u + 1u);
        else if (pp_band == 2u)
            pp_funk_pos(step * 2u + 1u);
        else
            pp_reggae_pos(step * 2u + 1u);
        return;
    } else if (acc == pn / 2u && pp_fill && !pp_rk_stop && pp_band != 10u && pp_band != 11u && (step == 6u || step == 7u || (pp_build == 2u && (step == 4u || step == 5u))) && pp_beat_on) {   /* the sixteenths of the fill: they get louder up to the downbeat (Level 1: exactly halfway through this eighth, and as late as its other drums) */
        if (pp_band == 0u) {
            pp_lag_hv = (step == 6u ? 0.6f : 0.85f) * 0.9f;
            pp_lag_h = 8u;
            if (step == 7u) {
                pp_lag_last = 5u;
                pp_lag_k = 5u;
            }
            return;
        }
        eo_brush_vel = step == 7u ? 1.0f : step == 6u ? 0.7f : step == 5u ? 0.5f : 0.4f;   /* (Level 2's build starts its sixteenths a half bar sooner, quiet, and climbs) */
        eo_brush_trig++;
        if (step == 7u)
            eo_step_trig++;
        return;
    } else if (acc == pp_beat_per * 2u / 5u && !PP_LONG[pp_band]) {           /* a stab is short; the melody on top is not cut */
        for (j = 0; j < 3u; j++)
            eo_chord_note[j] = eo_xnote[j] = -1;
    }
    if (pp_band == 10u) {                     /* Level 11 (the waltz) plays only its own parts */
        if (fire)
            pp_waltz_pos(step);
        return;
    }
    if (pp_band == 11u) {                     /* Level 12 (gospel) too: every half eighth (the piano's runs, the tambourine) */
        if (fire)
            pp_gospel_pos(step * 2u);
        return;
    }
    if (pp_band == 17u) {                     /* Level 18 (the Ear Olympics theme) plays only its own band */
        if (fire)
            pp_theme_pos(step * 2u);
        return;
    }
    if (!fire || pp_btbar >= 2u * PP_CYC[pp_band] + PP_NBB)
        return;
    {
        static uint32_t stab_age = 99u;
        uint32_t hj, emb = pp_emb, bm = (pp_sec == 2u) || pp_thin_on, held = pp_held, lv = pp_band, gg = (pp_emb >= 2u && pp_phr >= 2u) ? pp_groove : 0u, km = PP_KICK[lv], sm = PP_STABM[lv];
        float bv = (float)PP_BRV[lv] * 0.01f;
        if (bm) {                            /* the bridge: half-time, thinner, one stab */
            km &= 0x11u;
            sm &= ~sm + 1u;
            if (lv == 4u)                    /* (rock's bridge: Jump-style synth stabs, the and of 1, 2, the and of 3) */
                sm = 0x2Au;
            bv *= 0.6f;
        }
        if (lv == 1u && !bm && emb >= 1u)    /* Level 2's piano pulses the chord on every eighth (the ABBA piano) once you are playing along */
            sm = 0xFFu;
        if (lv == 5u && step == 0u) {        /* Level 6: the bridge's Solina holds each chord (it sits out otherwise) */
            uint32_t q;
            if (bm && !pp_thin_on && pp_ch_now < PP_NCH) {
                for (q = 0; q < 3u; q++)
                    eo_dr_sol[q] = PP_OCT + 12 + (int32_t)PP_CH[pp_ch_now][q];
                eo_dr_sol_vol = 1.0f;
                pp_dr_sol_n++;
            } else {
                eo_dr_sol_vol = 0.0f;
            }
        }
        if (lv == 1u && step == 0u) {        /* and the strings hold the chord a bar at a time, once you are playing along or the repeat has come (the bridge keeps them, softer) */
            if (!pp_thin_on && (emb >= 1u || pp_btbar >= 2u * PP_CYC[1]) && pp_ch_now < PP_NCH) {
                uint32_t q;
                for (q = 0; q < 3u; q++)
                    eo_fk_pd[q] = PP_OCT + 12 + (int32_t)PP_CH[pp_ch_now][q];
                eo_fk_pd_vol = bm ? 0.7f : 1.0f;
                pp_pop_str_n++;
            } else {
                eo_fk_pd_vol = 0.0f;
            }
        }
        if (lv == 1u && !bm && pp_btbar >= 2u * PP_CYC[1]) {   /* Level 2's stabs: beats 2 and 4, then from the repeat beat 1 as well (it opens up); a quick pair on the last beat of every four-bar phrase; and in the build's last bar they speed up into the downbeat */
            if (pp_btbar >= 2u * PP_CYC[1] + 8u)
                sm |= 0x01u;
            if (pp_build == 2u)
                sm = 0xE4u;
            else if (pp_phr == 3u)
                sm |= 0x80u;
        }
        if (step == 0u && pp_phr == 0u && pp_btbar == 0u)
            stab_age = 99u;
        if (stab_age < 99u)
            stab_age++;
        if (PP_LONG[lv] && stab_age == PP_LONG[lv])
            for (j = 0; j < 3u; j++)
                eo_chord_note[j] = eo_xnote[j] = -1;
        hj = pp_hash(pp_btbar * 8u + step);
        if (lv == 7u && bm && !pp_thin_on && !(pp_btbar == 2u * PP_CYC[7] + 19u && step >= 4u))   /* (Level 8's breakdown: no kick until the last two beats, where it climbs back in) */
            km = 0u;
        if (lv == 6u && bm && !pp_thin_on)   /* (Level 7's storm: the drums drop out, the rain and the Rhodes carry it) */
            km = 0u;
        pp_rk_stop = (uint8_t)(lv == 4u && step >= 4u && !pp_thin_on && emb >= 2u && pp_btbar == 2u * PP_CYC[4] + 15u);   /* (once: the end of the repeat, into the solo) */
        if (pp_rk_stop) {                    /* (Level 5's stop: the drums, the bass and the stabs hold their breath) */
            km = 0u;
            sm = 0u;
        }
        if (((km >> step) & 1u) || (!bm && emb >= 1u && step == 6u && lv != 2u && lv != 9u && lv != 12u && lv != 13u && lv != 14u && lv != 15u)) {   /* (no extra kick: Levels 10, 13 and 14 have no drums, Level 15 has its own) */
            if (lv == 0u) {
                pp_lag_last = (uint8_t)(4u + hj % 4u);
                pp_lag_k = pp_lag_last;
            } else {
                eo_step_trig++;
            }
        }
        if (!pp_rk_stop && lv != 7u && !(lv == 6u && bm && !pp_thin_on) && !(lv == 6u && pp_btbar < 2u * PP_CYC[6]) && (((bm ? PP_SNR[lv] & 0x10u : PP_SNR[lv]) >> step) & 1u)) {
            if (lv == 0u) {
                pp_lag_sv = (float)PP_SNV[lv] * 0.01f * (0.94f + 0.02f * (float)((hj >> 5) % 4u));
                pp_lag_s = (uint8_t)(12u + (hj >> 3) % 6u);
            } else if (lv == 6u) {               /* (Level 7's brush: sometimes on the beat, sometimes a touch behind, a little different each time, and not always as hard) */
                pp_lag_sv = (float)PP_SNV[lv] * 0.01f * (0.85f + 0.05f * (float)((hj >> 5) % 4u));
                pp_lag_s = (uint8_t)(((hj >> 9) % 5u) < 2u ? 1u : 8u + (hj >> 3) % 9u);   /* (about two hits in five dead on the beat, the rest 8 to 16 ms back: a little flavour) */
            } else {
                eo_snare_vel = (float)PP_SNV[lv] * 0.01f;
                eo_snare_trig++;
            }
        }
        if (lv == 1u && !bm) {               /* Level 2's build into the repeat: the snare ghosts in and climbs, the hat gets louder, and the repeat lands with a big hit */
            if (pp_build == 1u && (step == 3u || step == 7u)) {
                eo_snare_vel = step == 3u ? 0.3f : 0.45f;
                eo_snare_trig++;
            }
            if (pp_build == 2u && (step == 3u || step == 4u || step == 5u || step == 7u)) {
                eo_snare_vel = step == 3u ? 0.4f : step == 4u ? 0.45f : step == 5u ? 0.55f : 0.9f;
                eo_snare_trig++;
            }
            if (step == 0u && pp_btbar == 2u * PP_CYC[1] + 8u) {   /* the arrival */
                eo_snare_vel = 0.9f;
                eo_snare_trig++;
            }
        }
        eo_brush_vel = ((PP_ACC[lv] >> step) & 1u) ? (bm ? 0.55f : 0.9f) : (held ? bv + 0.15f : bv);
        if (lv == 1u && !bm) {
            if (pp_build)
                eo_brush_vel += 0.12f * (float)pp_build + (pp_build == 2u && step >= 4u ? 0.06f * (float)(step - 3u) : 0.0f);
            else if (pp_btbar >= 2u * PP_CYC[1] + 8u)
                eo_brush_vel += 0.08f;
            if (step == 0u && pp_btbar == 2u * PP_CYC[1] + 8u)
                eo_brush_vel = 1.0f;
        }
        if (pp_fill && step == 6u)
            eo_brush_vel = 0.55f;
        if (pp_fill && step == 7u)
            eo_brush_vel = 0.85f;
        if (lv == 0u) {
            pp_lag_hv = eo_brush_vel * (0.88f + 0.02f * (float)((hj >> 9) % 5u));
            pp_lag_h = (uint8_t)(6u + (hj >> 7) % 6u);
        } else if (lv == 7u || lv == 8u) {   /* (Level 8's hats, and Level 9's shaker, are their own voices) */
        } else if (lv == 6u) {               /* Level 7: a ride cymbal, not a hat: ding, ding-a ding, ding-a (quiet in the storm bridge) */
            if (step != 1u && step != 5u) {
                eo_st_ride_v = (step == 2u || step == 6u) ? 1.0f : (step == 3u || step == 7u) ? 0.5f : 0.75f;
                if (bm && !pp_thin_on)
                    eo_st_ride_v *= 0.4f;
                eo_st_ride_trig++;
            }
        } else if (lv != 2u && !pp_rk_stop) {               /* (Level 3's hats are all played by pp_funk_pos) */
            eo_brush_open = (uint8_t)(lv == 3u && step == 7u && !bm);   /* (reggae: an open hat on the and of 4) */
            eo_brush_trig++;
        }
        if (pp_ch_now >= PP_NCH)
            return;
        r = PP_CH[pp_ch_now][0];
        nr = pp_ch_next < PP_NCH ? PP_CH[pp_ch_next][0] : r;
        if (lv == 1u) {                      /* Level 2: the lead doubles an octave up from the repeat on (not in the bridge), and a harp glissando runs up into the big downbeats */
            uint32_t lis1 = 2u * PP_CYC[1], sc1 = pp_btbar >= lis1 ? pp_btbar - lis1 : 0u;
            eo_pop_oct = (uint8_t)(!bm && sc1 >= 8u && pp_btbar >= lis1);
            if ((step & 1u) == 0u && !pp_thin_on && emb >= 1u && pp_btbar >= lis1) {   /* the chant: a quiet background pulse, one "take-a-chance" a beat, once you are playing along, all song long (softer in the bridge) */
                eo_chant_reps = 1u;
                eo_chant_vol = bm ? 0.5f : 1.0f;
                if (pp_ch_now == 2u) {               /* over F: C and F */
                    eo_chant_note = 60;
                    eo_chant_note2 = 65;
                    eo_chant_note3 = -1;
                } else if (pp_ch_now == 3u) {        /* over G: the whole triad, D, G and B */
                    eo_chant_note = 62;
                    eo_chant_note2 = 67;
                    eo_chant_note3 = 71;
                } else {                             /* over C: C and E (any other chord: its root and third) */
                    eo_chant_note = 60 + (int32_t)(PP_CH[pp_ch_now][0] % 12u);
                    eo_chant_note2 = 60 + (int32_t)(PP_CH[pp_ch_now][1] % 12u);
                    eo_chant_note3 = -1;
                }
                eo_chant_s16 = (uint32_t)pp_beat_per * 22u;
                eo_chant_trig++;
                pp_chant_n++;
            }
            if (step == 6u && pp_btbar >= lis1 && !pp_thin_on && emb >= 1u && (sc1 == 7u || sc1 == 15u || sc1 == 19u)) {
                int32_t e = 72 + (int32_t)(nr % 12u), q;
                if (e < 76)
                    e += 12;
                eo_harp_n = 10u;
                for (q = 1; q < 10; q++)
                    e = pp_scale_step(e, -1);
                eo_harp_start = e;
                eo_harp_gap = (uint32_t)(2u * pp_beat_per * 44u / 10u);
                eo_harp_vel = sc1 == 15u ? 0.6f : 1.0f;
                eo_harp_trig++;
                pp_harp_n++;
            }
        }
        if (lv == 2u)
            pp_funk_pos(step * 2u);
        else if (lv == 3u)
            pp_reggae_pos(step * 2u);
        else if (lv == 6u)
            pp_storm_pos(step * 2u);
        else if (lv == 7u)
            pp_disco_pos(step * 2u);
        else if (lv == 8u)
            pp_bossa_pos(step * 2u);
        else if (lv == 9u)
            pp_baroque_pos(step * 2u);
        else if (lv == 12u)
            pp_vivace_pos(step * 2u);
        else if (lv == 13u)
            pp_prelude_pos(step * 2u);
        else if (lv == 14u)
            pp_box_pos(step * 2u);
        else if (lv == 15u)
            pp_wave_pos(step * 2u);
        if (step == 0u && pp_lvl != PP_MED && pp_lvl != 17u) {   /* the key: Level 8 lifts a whole step for its last verse (out of the breakdown); everything else stays in C */
            int32_t ks = pp_basekey + ((lv == 7u && pp_btbar >= 2u * PP_CYC[7] + 20u && pp_btbar < 2u * PP_CYC[7] + PP_NBB) ? 2 : 0);
            if (ks != pp_keysemi) {
                pp_keysemi = ks;
                eo_keymul = ks ? fm_exp2f((float)ks / 12.0f) : 1.0f;
                if (ks != pp_basekey)
                    pp_key_n++;
            }
        }
        else if (lv == 4u) {
            pp_rock_step(step);
            pp_rock_solo(step * 2u);
            if (step == 0u && pp_btbar == 2u * PP_CYC[4] + 20u) {   /* (the solo lets go as the last verse comes in) */
                eo_rk_so_note = -1;
                eo_rk_so_trig++;
            }
        }
        if ((sm >> step) & 1u) {             /* the chord, a stab */
            for (j = 0; j < 3u; j++)
                eo_chord_note[j] = PP_OCT + (int32_t)PP_CH[pp_ch_now][j];
            stab_age = 0u;
            pp_stab_n++;
            if (lv == 0u)
                pp_lofi_ext(emb, bm);
        }
        if (lv == 0u && pp_btbar >= 2u * PP_CYC[0] + 8u) {   /* (the pad goes too when you are struggling: the help ladder thinning a bar, or the arrangement fallen back to the bare vamp) */
            if (emb >= 1u && !pp_thin_on)
                pp_lofi_pad(step);
            else if (step == 0u)
                eo_padnote[0] = eo_padnote[1] = eo_padnote[2] = -1;
        }
        {   /* your held root turning into a bass groove: your note takes this level's bass line, gently (gaps and accents, then jumps) */
            /* the held note itself stays steady and just steps back under the groove (it eases in and out too slowly to be struck on the beat); the groove is played by the level's plucked bass below, on the beat tick like the backing bass */
            pp_off = 0;
            pp_gate = 1.0f;                  /* your note stays one steady level the whole time you hold it: the groove's bass is added on top, never a dip under it (a held note that gets quieter by itself sounds broken) */
            pp_gon = (uint8_t)(gg > 0u && pp_key_note >= 0);
        }
        {   /* the melody (one voice, up top): beat-1 and beat-3 notes only until the music has its lift, then all of it */
            uint32_t d = lv == 0u ? PP_LMEL[(pp_btbar >> 2) & 3u][pp_btbar & 1u][step] : lv == 1u ? PP_PMEL[(pp_btbar >= 2u * PP_CYC[1] + 12u && pp_btbar < 2u * PP_CYC[1] + 16u) ? 1u : 0u][pp_btbar & 3u][step] : lv == 2u ? PP_FMEL[pp_sec >= 1u ? 1u : 0u][pp_btbar & 3u][step] : PP_MEL[lv][pp_btbar & 1u][step], si = pp_sidx(r), nsi = pp_sidx(nr);
            int32_t note = -2;               /* -2 leave it, -1 rest */
            if (pp_sec == 2u) {              /* the bridge: one long note a bar, gliding: third, fifth, the octave, fifth */
                static const uint8_t BT[4] = {3, 5, 8, 5};
                if (lv == 4u || lv == 6u || lv == 8u || lv == 9u || lv == 12u || lv == 13u || lv == 14u || lv == 15u)   /* (Levels 10, 13, 14, 15 and 16: the orchestra's own; Level 5: the bridge is the guitar solo; Level 7: the storm; Level 9: the flute's own; no tune) */
                    note = -1;
                else if (step == 0u)
                    note = PP_OCT + 12 + (int32_t)PP_SCALE[si + BT[(pp_btbar - 2u * PP_CYC[lv] - 16u) & 3u] - 1u];
            } else {
                if (emb == 0u || pp_thin_on)   /* (a bar the help ladder thins has no tune either) the start of a song is stripped down: the chord vamp, the bass and the drums, no tune and no arpeggio, so the ear goes to the roots first; the top line comes in with the lift */
                    d = R_;
                if (step == 0u && (d == 0u || d == R_) && lv != 2u)
                    d = R_;
                if (lv == 4u && pp_rk_stop)   /* (the lead stops for the tapped run) */
                    d = R_;
                if (lv == 6u || lv == 8u || lv == 9u || lv == 12u || lv == 13u || lv == 14u || lv == 15u)    /* (Levels 10, 13, 14, 15 and 16: the orchestra's tune; Level 7's top line is the Rhodes, Level 9's the flute, played by their own functions) */
                    d = R_;
                if (lv == 2u && pp_fill && emb >= 2u && step >= 5u && pp_btbar >= 2u * PP_CYC[2])   /* (the break before the ensemble hits) */
                    d = R_;
                if (lv == 2u && emb >= 2u && !pp_fill && pp_sec >= 1u && (pp_btbar & 3u) == 0u && step >= 5u && pp_btbar >= 2u * PP_CYC[2])   /* (call and response: the lead calls, then the brass answers) */
                    d = R_;
                if (lv == 2u && emb >= 1u && !pp_fill && (pp_btbar & 3u) == 1u && step >= 6u && pp_btbar >= 2u * PP_CYC[2])   /* (the drop-out beat: the lead stops with the rest of the band) */
                    d = R_;
                if (d == R_)
                    note = -1;
                else if (d)
                    note = PP_OCT + 12 + (int32_t)PP_SCALE[si + d - 1u];
                if (emb >= 2u && pp_phr == 3u && step >= 3u && lv != 0u && lv != 2u && (lv != 1u || pp_build == 2u))         /* a lift: a run up the scale at the end of a phrase */
                    note = PP_OCT + 12 + (int32_t)PP_SCALE[si + step - 3u];
                if (emb >= 1u && lv != 0u && lv != 2u && pp_ch_next != pp_ch_now && pp_ch_next < PP_NCH && step == 7u)   /* one step above the next root: the line leads there without playing it */
                    note = PP_OCT + 12 + (int32_t)PP_SCALE[nsi + 1u];
            }
            if (note != -2)
                {
                    if (lv == 1u && pp_sec != 2u && note >= 0) {   /* Level 2: select notes glide in from the one before (the pitch slides, the note is still struck) */
                        uint8_t gl = (uint8_t)(!pp_thin_on && emb >= 1u && ((PP_PGL[pp_btbar & 3u] >> step) & 1u));
                        eo_ppglide = gl ? 2u : 0u;
                        if (gl)
                            pp_glide_n++;
                    }
                    if (lv == 2u && pp_sec != 2u && note >= 0) {   /* Level 3: the lead scoops up into some notes and slides into others */
                        uint32_t vv = pp_sec >= 1u ? 1u : 0u;
                        uint8_t gl = (uint8_t)(pp_thin_on || emb < 1u ? 0u : ((PP_FSC[vv][pp_btbar & 3u] >> step) & 1u) ? 3u : ((PP_FGL[vv][pp_btbar & 3u] >> step) & 1u) ? 2u : 0u);
                        eo_ppglide = gl;
                        if (gl)
                            pp_glide_n++;
                    }
                    eo_chord_note[3] = note;
                    if (lv == 3u) {                  /* Level 4: the horns harmonise the tune in the repeat and the last verse (once you are playing along) */
                        eo_rg_horn = (uint8_t)(pp_sec != 2u && emb >= 1u && !pp_thin_on && pp_btbar >= 2u * PP_CYC[3] + 8u);
                        if (note >= 0) {
                            eo_rg_hn[0] = note;
                            eo_rg_hn[1] = pp_scale_step(pp_scale_step(note, -1), -1);
                            eo_rg_hn[2] = note - 12;
                            if (eo_rg_horn)
                                pp_rg_hn_n++;
                        } else {
                            eo_rg_hn[0] = eo_rg_hn[1] = eo_rg_hn[2] = -1;
                        }
                    }
                    if (note >= 0) {
                        eo_mtrig++;
                        pp_mel_n++;
                    }
                }
        }
        if (lv != 2u && lv != 6u && lv != 7u && lv != 9u && lv != 12u && lv != 13u && lv != 14u && lv != 15u && !pp_rk_stop) {   /* (Level 10's bass is its own: pp_baroque_pos) */   /* (Level 7's bass riff is played by pp_storm_pos) the bass line of the level: the music points where it goes (Level 3's is played by pp_funk_pos) */
            int32_t n = -1;
            float v = 0.8f;
            uint32_t code = (lv == 1u && pp_btbar >= 2u * PP_CYC[1] + 12u && pp_sec != 2u) ? PP_BASSB[step] : PP_BASS[lv][step];
            if (bm && !((0xD1u >> step) & 1u))
                code = 0u;
            if (code == 0u && emb >= 3u && !bm && step == 3u)
                code = 8u;
            switch (code) {
            case 1: n = 36 + (int32_t)r; v = step == 0u ? 0.95f : 0.8f; break;
            case 2: n = 48 + (int32_t)r; v = held ? 0.85f : 0.6f; break;
            case 3: n = 36 + (int32_t)((r + 7u) % 12u); v = 0.75f; break;
            case 4: n = 36 + (int32_t)PP_CH[pp_ch_now][1]; v = 0.55f; break;
            case 5: n = 36 + (int32_t)((nr + 2u) % 12u); v = 0.65f; break;
            case 6: n = 36 + (int32_t)((nr + 1u) % 12u); v = 0.7f; break;
            case 8: n = 36 + (int32_t)((r + 5u) % 12u); v = 0.5f; break;   /* a passing tone */
            default: break;
            }
            if (pp_gon && pp_key_note >= 0 && !bm) {   /* your groove: the level's own bass line played on your note, struck on the beat like a bassist locked in with the drums, with a ghost note or two in the gaps */
                int32_t kn = 36 + ((pp_key_note - pp_keysemi) % 12 + 12) % 12, iv = code == 2u ? 12 : code == 3u ? 7 : code == 4u ? (int32_t)((PP_CH[pp_ch_now][1] + 12u - r) % 12u) : 0;
                if (code >= 1u && code <= 4u) {
                    n = kn + iv;
                    v = v * 1.15f > 1.0f ? 1.0f : v * 1.15f;
                    pp_pluck_n++;
                } else if (n < 0 && ((PP_GHOST[lv] >> step) & 1u)) {
                    n = kn;
                    v = 0.32f;
                    pp_pluck_n++;
                }
                if (n >= 0) {
                    eo_bass_note = n;
                    eo_bass_vel = v;
                    eo_bass_trig++;
                }
            } else if (n >= 0) {
                eo_bass_note = n;
                eo_bass_vel = v;
                eo_bass_trig++;
            }
        }
    }
}
/* ---- the stream's chat: her lines get bolder level by level (shy at first, at home by the end); the Helper only speaks after a long struggle; the Drive-by wanders in and out. All DRAFT copy, kept in the SpeakHer dialogue sheet. ---- */
static const char *const SH_LISTEN[PP_NLVL] = {"ok um. this is a song i guess", "you came back?? ok. song two", "ok this one has a bounce", "this one is kind of reggae. sorta", "ok chat. loud one. be brave", "this one is just vibes. trust me", "ok chat. lights low. this one is moody", "disco. i was told to say disco", "bossa. i put on my smoothest voice", "this one is 300 years old. i am 4", "its a waltz. count to three. then do it again. forever", "gospel. i asked the choir. the choir is me", "ok this one is fast. I would be headbanging, but i have a stiff neck, chat. Sorry!", "listen to the bottom note. it is lying to you", "i found this music box in the drive through. its sad. i love it", "I'm cruising through a neon drenched night-scape. Rad.", "ok so. i made a megamix. nine songs. one stream. please clap", "ok so this is the theme. you know the theme. play along"};
static const char *const SH_BRIDGE[PP_NLVL] = {"um is this the bridge. yes", "uh oh it changes", "hold on to something", "bridge! i planned this", "here comes the good part", "bridge. feel it. or dont", "it gets moodier. stay with me", "mirror ball moment. be ready", "bridge. sip something", "the violins are copying each other. its legal. its a canon", "everybody spin. i will stay here", "everybody now", "its getting stormy in here", "that low G will not leave. ignore it", "chat the music box is winding down. stay with me", "neon. so much neon", "new song. new key. find home again", "hold on. it is climbing. keep going up"};
static const char *const DB_IN[PP_NLVL] = {"wait is this a music thing", "is the stream still going", "just checking this out", "oh its the speaker one", "ok i stayed", "back again", "why is it so dark in here. i like it", "wait is that a disco ball", "is this the jazz cafe", "wait is this a museum", "wait is this a ball", "wait is this church", "who put the violin on fast forward", "is this a lullaby or a test", "why is this so moody. i love it", "is this a driving game. it sounds like a driving game", "is this a mixtape", "wait is this the olympic song"};
static const char *const DB_OUT[PP_NLVL] = {"ok bye", "cya", "gotta run", "same time next week?", "brb", "bye speakher", "too moody for me. bye", "staying alive. bye", "ciao", "my carriage is here. bye", "my feet hurt. bye", "amen. bye", "too many notes. bye", "too pretty. need a nap. bye", "too sad to stay. jk. bye", "gotta drive into the sunset. bye", "too many keys. bye", "that was dramatic. bye"};
static const char *const PC_GOOD[4] = {"ok this is actually nice", "wait the bass is good", "ooh", "who is this player"};
static const char *const PC_MEH[3] = {"hmm", "is it supposed to do that", "i like the drums"};
static const char *const SH_LIFT[3] = {"wait is that a melody", "ok that fill was cool", "who added that bass??"};
static const char *const SH_BASS = "oh the bass is you!";
static const char *const CARD_P[PP_NLVL] = {"i think that went ok? i was nervous. thanks for playing along.", "you came back and it went better. i might do this again.", "chat was kind of into it. i felt that one.", "i wasnt sure about that one. but it worked. huh.", "ok that went pretty well. i cant wait to stream again.", "i think we made something. i cant wait to stream again next week.", "home moved off C and you found it in the dark. smooth.", "we did a disco. i have no feet but i felt it.", "that was so smooth i forgot i was nervous.", "a new root every bar and you found them. very stately.", "you danced the whole thing. i watched. it was beautiful.", "i got chills. speakers dont get chills. i got them.", "the chords kept falling and you caught every one. vivace!", "the bass kept lying and you kept finding home. wow", "home was minor and you found it anyway. thats deep", "the song drove off to E minor and you followed it. wow", "nine songs, eight doors, and you walked through every one. teacher would be proud.", "#1 STREAMER: SPEAKHER!!! we did it!!! every note!!! thank you!!!!!!"};
static const char *const CARD_F[PP_NLVL] = {"that was a lot of notes for a first stream. one more try?", "ok that one got away from us. again? i believe in you.", "the groove ran off without us. once more with feeling?", "reggae is hard. even for a speaker. again?", "loud is hard. we go again. chat is with us.", "i dont know what happened. the vibes were weird. again?", "home is D this time. listen low. again?", "the ball spun without us. again?", "bossa is sneaky. the chords move early. again?", "the chords change every bar in this one. again? the wig stays on.", "we stepped on some toes. one more dance?", "the choir lost its place. one more time?", "those chords fell fast. one more go?", "that bass is a liar. listen past it. again?", "home is A this time, not C. one more go?", "the sun came up and we lost the road. again?", "the doors between songs got us. the chord before each door points the way. again?", "SO CLOSE!!! you can do it!!! one more try!!!"};
/* THE ROSTER. 0 SpeakHer, 1 the Helper, 2 to 4 the Drive-by (by level), then the regulars: 5 a spammer, 6 a pedant, 7 a hype goblin, 8 a supporter, 9 a weirdo, 10 a lurker, 11 to 13 the pranksters (the only ones the mod kicks), 14 the mod. 15 and 16 are the system (the bot, and the mod's actions): drawn as a dim band with a stripe, not as a chatter. */
#define PC_MOD 14u
#define PC_VAN 15u                           /* Van, a viewer: he drops in now and then (a few lines a level), never a channel of his own here */
#define PC_SYS 16u
#define PC_KICKLN 17u
static const struct { const char *nm; uint16_t sq, nc; } PC_WHO[21] = {
    {"speakher", EO_RGB(249, 57, 177), EO_RGB(251, 136, 212)},
    {"synth_sage", EO_RGB(61, 220, 107), EO_RGB(150, 235, 175)},
    {"tone_ninja", EO_RGB(173, 47, 246), EO_RGB(214, 166, 255)},
    {"oldcable", EO_RGB(255, 190, 60), EO_RGB(255, 222, 150)},
    {"new2pitch", EO_RGB(122, 108, 255), EO_RGB(185, 176, 255)},
    {"chordzilla", EO_RGB(255, 120, 60), EO_RGB(255, 175, 130)},
    {"well_actually", EO_RGB(120, 170, 200), EO_RGB(180, 210, 230)},
    {"HYPE_GOBLIN", EO_RGB(255, 225, 40), EO_RGB(255, 240, 140)},
    {"vibes_only", EO_RGB(255, 140, 190), EO_RGB(255, 190, 215)},
    {"moth_dad", EO_RGB(190, 150, 110), EO_RGB(220, 195, 165)},
    {"lurk_lord", EO_RGB(110, 110, 140), EO_RGB(160, 160, 185)},
    {"totally_a_bot", EO_RGB(90, 200, 200), EO_RGB(150, 225, 225)},
    {"freebird_guy", EO_RGB(210, 90, 90), EO_RGB(235, 150, 150)},
    {"first_lol", EO_RGB(150, 200, 90), EO_RGB(190, 225, 150)},
    {"mod_mallow", EO_RGB(30, 170, 90), EO_RGB(110, 230, 160)},
    {"ivan_terval", EO_RGB(150, 215, 60), EO_RGB(205, 240, 120)},
    {"pitchbot", EO_RGB(70, 190, 220), EO_RGB(70, 190, 220)},
    {"mod", EO_RGB(255, 170, 50), EO_RGB(255, 170, 50)},
    {"a_real_human", EO_RGB(90, 200, 200), EO_RGB(150, 225, 225)},     /* 18 to 20: the pranksters back under new names (same colours: you can tell) */
    {"freebird_guy_2", EO_RGB(210, 90, 90), EO_RGB(235, 150, 150)},
    {"second_lol", EO_RGB(150, 200, 90), EO_RGB(190, 225, 150)}};
static uint8_t pc_dn;
static uint8_t pp_won, pp_wk, pp_wprev;        /* the colour wash over her room: on or off, the colour now, the colour before */
static uint32_t pp_wt;
static void pp_wash_bar(uint32_t now, uint32_t lv, uint32_t sc);
static uint32_t pc_fnext, pc_fn;
static uint8_t pc_nfree, pc_nlate, pc_necho, pc_nevt;
static void pc_clear(void)
{
    pc_nfree = pc_nlate = pc_necho = 0u;
    pc_nevt = 0u;
    pp_vpeak = 0u;
    pc_fnext = 0u;
    pc_fn = 0u;
    pc_dn = 0u;
    pp_won = 0u;
    pc_cnt = 0u;
    pc_trl = 0u;
    pc_npr = 0u;
    pc_tout = 0u;
    pc_alt = 0u;
    pc_cv = 0u;
    pc_cvl = 3u;
    pc_ncv = 0u;
    pc_nnudge = 0u;
    pc_nvan = 0u;
    pc_nstory = 0u;
    pp_thin_req = 0u;
    pp_thin_on = 0u;
    pp_thin_n = 0u;
    pc_kicked = 0u;
    pc_nsys = 0u;
    pc_nmsg = 0u;
    pc_nhint = 0u;
    pc_bad = 0u;
    pc_cool = 0u;
    pc_noted = 0u;
    pc_gprev = 0u;
    pc_prev = 50000;
    pc_exc_t = 0u;
    pc_offt = 0u;
    pc_ont = 0u;
    pc_helped = 0u;
    pc_hintn = 0u;
    pc_hint_t = pp_ms() - 5000u;
}
static void pc_put(uint8_t who, const char *t)
{
    uint32_t i;
    if (pc_cnt == PC_N) {
        for (i = 1u; i < PC_N; i++) {
            pc_txt[i - 1u] = pc_txt[i];
            pc_who[i - 1u] = pc_who[i];
        }
        pc_cnt--;
    }
    pc_txt[pc_cnt] = t;
    pc_who[pc_cnt] = who;
    pc_cnt++;
    if (pc_nmsg < 255u)
        pc_nmsg++;
    if (who == 1u && pc_nhint < 255u)
        pc_nhint++;
    if ((who == PC_SYS || who == PC_KICKLN) && pc_nsys < 255u)
        pc_nsys++;
    ui.redraw = 1;
}
static const char *pc_dtxt[8];                /* chat that is on its way: each line is typed a moment after the bar starts, never on the beat, like people in a real room */
static uint8_t pc_dwho[8], pc_dl;
static uint32_t pc_dq[8];                    /* the start of the bar each delayed line belongs to (a line can spill a little into the next bar) */
static uint32_t pc_ddue[8], pc_dlast, pc_dnow, pc_dseed;
static uint32_t pc_hold;                     /* until then (ms) the room holds its breath: a line that matters is being read, and ordinary chat is let go */
static void pc_say(uint8_t who, const char *t)
{
    uint32_t h, due;
    if (pc_hold && (int32_t)(pc_hold - pp_ms()) > 0)
        return;
    pc_hold = 0u;
    if (!pc_dl || pc_dn >= 8u) {
        pc_put(who, t);
        return;
    }
    pc_dseed = pc_dseed * 1664525u + 1013904223u + pc_dnow;
    h = pc_dseed >> 12;
    due = pc_dnow + 200u + h % 1900u;                   /* anywhere in the first two seconds of the bar */
    if (pc_dn && due < pc_ddue[pc_dn - 1u] + 500u)       /* one after another, a person's typing apart */
        due = pc_ddue[pc_dn - 1u] + 500u + (h >> 8) % 700u;
    pc_dtxt[pc_dn] = t;
    pc_dwho[pc_dn] = who;
    pc_ddue[pc_dn] = due;
    pc_dq[pc_dn] = pc_dnow;
    pc_dn++;
}
static uint32_t pc_offmin = 99999u, pc_offmax, pc_offn;   /* how long after the bar started each delayed line came (the tests read these) */
static void pc_flush(uint32_t now)
{
    while (pc_dn && (int32_t)(now - pc_ddue[0]) >= 0) {
        uint32_t i, off = now - pc_dq[0];   /* (measured from its own bar, not the one it lands in) */
        if (off < pc_offmin) pc_offmin = off;
        if (off > pc_offmax) pc_offmax = off;
        pc_offn++;
        pc_put(pc_dwho[0], pc_dtxt[0]);
        for (i = 1u; i < pc_dn; i++) {
            pc_dtxt[i - 1u] = pc_dtxt[i];
            pc_dwho[i - 1u] = pc_dwho[i];
            pc_ddue[i - 1u] = pc_ddue[i];
            pc_dq[i - 1u] = pc_dq[i];
        }
        pc_dn--;
    }
}
static void pc_hint(uint32_t cix)            /* the Helper: which way to go, how far only roughly; the note itself is never named */
{
    const char *t = "hold a key down!";
    if (pp_cur >= 0) {
        uint32_t pc = (uint32_t)(KEY_NOTE0 + pp_cur + 120 - pp_keysemi) % 12u, d = (PP_CH[cix][0] + 12u - pc) % 12u;
        uint32_t up = d <= 6u, n = up ? d : 12u - d;
        if ((pp_score < 25000 && pc_hintn >= 3u) || pc_hintn >= 5u) {            /* really lost: now he says exactly how many half steps */
            char *o = pc_hb[pc_hbi];
            uint32_t m = 0;
            pc_hbi = (uint8_t)((pc_hbi + 1u) % (PC_N + 1u));
            if (!up) { o[m++] = 'd'; o[m++] = 'o'; o[m++] = 'w'; o[m++] = 'n'; }
            else { o[m++] = 'u'; o[m++] = 'p'; }
            o[m++] = ' ';
            o[m++] = (char)('0' + n);
            o[m++] = ' ';
            o[m++] = 'h'; o[m++] = 'a'; o[m++] = 'l'; o[m++] = 'f'; o[m++] = ' ';
            o[m++] = 's'; o[m++] = 't'; o[m++] = 'e'; o[m++] = 'p';
            if (n > 1u)
                o[m++] = 's';
            o[m++] = '!';
            o[m] = 0;
            t = o;
        } else if (n <= 2u)
            t = up ? "just a bit higher!" : "just a bit lower!";
        else if (n <= 4u)
            t = up ? "up a few steps!" : "down a few steps!";
        else
            t = up ? "way higher, go up!" : "way lower, go down!";
    }
    pc_say(1u, t);
    if (pc_hintn < 255u)
        pc_hintn++;
    pc_helped = 1u;
    pc_cool = 2u;
}
static const char *const PC_NUDGE[3] = {"listen for the note the bass keeps coming back to", "try humming it first", "the bass knows where home is"};
static void pp_resc_step(uint32_t bar, uint32_t kind, uint32_t dt)   /* every frame of the scored part: watch each bar, and turn the lit root on or off as a new one begins */
{
    if (bar != pp_resc_bar) {
        if (pp_resc_bar != 255u) {
            uint32_t miss = (uint32_t)(pp_resc_root * 3u < pp_resc_el), k, n = 0;   /* missed: on the root for less than a third of the bar */
            pp_resc_hist = (uint8_t)(((uint32_t)pp_resc_hist << 1 | miss) & 63u);
            for (k = 0; k < 6u; k++)
                n += (uint32_t)pp_resc_hist >> k & 1u;
            if (pp_resc) {
                pp_resc_ok = (uint8_t)(pp_resc_ok + !miss);
                if (pp_resc_ok >= 3u) {
                    pp_resc = 0u;
                    pp_resc_hist = 0u;
                    pc_hintn = 0u;
                    pc_helped = 0u;
                    pc_offt = 0u;
                    pc_put(0u, "you got it! lights off. your turn");
                }
            } else if (pp_resc_soon) {       /* she has said it, a bar ago: now the light */
                pp_resc_soon = 0u;
                pp_resc = 1u;
                pp_resc_ok = 0u;
                pp_resc_n++;
                pc_cool = 2u;
            } else if (n >= 3u) {            /* first she says, plainly, that she is going to help, and has the chat to herself for that bar */
                pp_resc_soon = 1u;
                pc_dn = 0u;
                if (pc_gag_n && pc_gag_b == bar) {   /* (a joke said this very moment: help comes first, the joke is told again after) */
                    pc_gag_n--;
                    pc_gag_nx = (uint8_t)(pc_gag_nx + 1u);
                }
                pc_put(0u, "im going to help you! watch your keys. the right note will light up");
                pc_hold = pp_ms() + 2600u;
                pc_fnext = pp_ms() + 3000u;
                pc_cool = 2u;
            }
        }
        pp_resc_bar = (uint8_t)bar;
        pp_resc_root = pp_resc_el = 0u;
    }
    pp_resc_el += dt;
    if (kind == 1u)
        pp_resc_root += dt;
}
static void pc_help(uint32_t now, uint32_t cix, uint32_t kind, uint32_t gr, uint32_t dt)   /* the guide: the smallest help first, one step at a time, only while you are still lost. 1 the music thins for a bar, 2 a chatter nudges, 3 and on the Helper names the way */
{
    if (kind == 1u) {
        pc_offt = 0u;
        pc_ont += dt;
        if (pc_helped && pc_ont >= 600u) {
            if (pc_hintn >= 2u)
                pc_say(1u, "yes! that's it!");
            pc_helped = 0u;
            pc_hintn = 0u;
        }
    } else if (!gr) {
        pc_ont = 0u;
        pc_offt += dt;
        if (pc_offt >= 1800u && now - pc_hint_t >= (pc_hintn >= 2u ? 4500u : 3000u)) {
            if (pc_hintn == 0u) {                            /* step 1: the music gets simpler for a bar. Nothing is said */
                pp_thin_req = 1u;
                pc_hintn = 1u;
                pc_helped = 1u;
            } else if (pc_hintn == 1u) {                     /* step 2: someone in the room says something useful */
                pc_say((uint8_t)(2u + pp_lvl % 3u), PC_NUDGE[pp_lvl % 3u]);
                pc_nnudge++;
                pc_hintn = 2u;
            } else {
                pc_hint(cix);                                /* step 3: the Helper */
            }
            pc_hint_t = now;
        }
    }                                        /* just after a chord change (the grace): neither counted nor reset */
}
static const char *const PC_SPAM[6] = {"aaaaaaaaaaaaaaa", "kkkkkkkkkkkk", "skibidi skibidi skibidi", "asdfghjkl", "W W W W W W W", "boop boop boop"};
static const char *const PC_PEDANT[4] = {"well actually that was a major third", "technically the root is a pitch class", "ok but is the bass mid or lit", "actually i prefer the other chord"};
static const char *const PC_HYPE[4] = {"LETS GOOOOO", "SKIBIDI FIRMWARE IS LIT", "NO CAP THIS SLAPS", "CLIP IT CLIP IT"};
static const char *const PC_SUP[5] = {"you got this fr", "love this stream", "speakher is so valid", "this is so cozy", "player 1 is cooking"};
static const char *const PC_WEIRD[6] = {"my moth is here", "bro brought a goat", "is the drummer a fish", "rizz level: root note", "my cat is on the keys", "do the notes have feelings"};
static const char *const PC_TROLL[3] = {"this stream is mid", "can you play freebird", "first!! (it is minute 3)"};
static const char *const PC_MODSAY[3] = {"ok no pranks in the room please", "we do not do that here. warning", "friendly mod voice: knock it off"};
static const char *const PC_WELCOME[PP_NLVL] = {"welcome to the stream. be nice. mods are watching", "welcome back. chat rules: be kind, be weird", "new viewers: say hi. no spam waves", "pitchbot is online. no roots were harmed", "chat is busy. mods are awake", "full room. mods on duty. be good", "mood lighting on. be kind, be weird", "dancefloor rules: be kind. mods are the bouncers", "cafe rules: be kind, inside voices", "court rules: be kind. powder your own wig", "ballroom rules: be kind. no stepping on the mods", "church rules: be kind. say amen if you want", "welcome. if it aint baroque dont fix it", "welcome. todays song is in C. mostly. sort of", "welcome. todays stream is in a minor mood", "welcome. it is 1986 in here", "welcome. todays stream is nine songs in a trench coat", "welcome. todays stream is the anthem. no pressure"};
static const char *const PC_GREET[4] = {"hi chat", "hello hello", "o/", "just got here. what did i miss"};
static const char *const PC_LURK[2] = {"first message ever. hi", "i have been here for 3 streams. hi"};
static const char *const PC_SPONSOR[PP_NLVL] = {"", "todays song is brought to you by espresso bpm. 3 extra bars free", "espresso bpm. a tempo you can trust. 30 day money back groove", "espresso bpm: 90 beats a minute. zero questions asked", "this bar brought to you by espresso bpm. tap to stay in time", "espresso bpm. trusted by 1 million metronomes", "espresso bpm. now with 12 percent more beats", "espresso bpm. hot beats. cold brew tempo", "espresso bpm. now available as an actual espresso", "This song is brought to you by our sponsor, snooty wigs.", "espresso bpm. now served in threes", "espresso bpm. a tempo with faith in you", "espresso bpm. now in allegro", "espresso bpm. well tempered, never bitter", "espresso bpm. for when your mood is minor", "espresso bpm. now with a neon grid", "espresso bpm. nine shots, nine songs", "espresso bpm. a pre-climb shot, free"};
static const char *const PC_AFF[PP_NLVL] = {"", "", "", "you guys keep asking about my lighting. link in bio", "not sponsored. affiliate link below. code SPEAKHER15", "you NEED this lighting kit. 6500K. always 6500K", "link in bio for the mood lighting kit. its mostly off", "glowforge pro disco edition. affiliate link below", "code SPEAKHER15 also works on the mug", "", "streamaura 9000 chandelier edition. link in bio", "streamaura 9000 sunday edition. link in bio", "", "", "", "", "", ""};
static const char *const PC_AFF2[PP_NLVL] = {"", "", "", "", "tonights stream is brought to you by glowforge pro", "this grille is lit by streamaura 9000. 16 million colors", "this mood is lit by streamaura 9000", "streamaura 9000. 16 million colors. one personality", "this cafe is lit by streamaura 9000", "ambientx: 16 million colors. one personality", "creatorglow studio kit. tell them speakher sent you", "tonights choir is lit by streamaura 9000", "", "", "", "", "", ""};
typedef struct { uint8_t w[3]; const char *t[3]; } pc_conv_t;
static const pc_conv_t *pc_cvp;                /* the exchange being said (a chatter conversation or a story beat) */
static const pc_conv_t PC_CONV[14] = {
    {{6, 3, 6}, {"well actually the bass is the root", "in my day we had one note. it was enough", "which note"}},
    {{9, 8, 9}, {"my moth likes this one", "aw whats its name", "gerald. he does the sound"}},
    {{5, 7, 5}, {"ASDFASDF", "LETS GOOO", "that was a word i promise"}},
    {{4, 3, 4}, {"wait whats a root", "the note the song goes home to", "oh. i was home the whole time"}},
    {{8, 2, 8}, {"speakher looks so nice tonight", "is that rim lighting", "its called a good mood"}},
    {{10, 6, 10}, {"lurking. still lurking", "you could just type hi", "this is hi"}},
    {{7, 9, 7}, {"CLIP IT", "clip what", "i dont know. CLIP IT"}},
    {{2, 6, 2}, {"the bass is mid", "mid is a place not a quality", "ok the bass is lit then"}},
    {{9, 15, 9}, {"my moth is named gerald", "solid name. very moth", "he says thanks"}},
    {{6, 15, 6}, {"actually that was a tritone", "cool. is that a snack", "no"}},
    {{8, 15, 8}, {"player 1 is doing great", "agreed. ten out of ten roots", "thanks van"}},
    /* arguments, from level 6: two chatters who will never agree (11 to 13) */
    {{6, 5, 6}, {"the dominant is not a root", "ITS A ROOT IF YOU BELIEVE", "belief is not harmony"}},
    {{3, 2, 3}, {"this would sound better on a tube preamp", "it is a speaker with a face", "tube preamp. face. speaker"}},
    {{7, 6, 7}, {"LOUDER", "it is already at the correct loudness", "LOUDER BUT CORRECT"}}};
#define PC_NCONV 14u
static const pc_conv_t PC_CB = {{8, 14, 15}, {"moment of silence for the one who got kicked", "he is in the lobby. he is fine", "the lobby has snacks. i checked"}};   /* a callback, once a session, after someone has been kicked */
/* surprise events, once on levels 2, 5, 8 and 11 (first play only): small things that break the pattern */
static const pc_conv_t PC_EVT[4] = {
    {{16, 0, 8}, {"pitch live: you have 3 new notifications", "they are all from pitch live", "mine too"}},
    {{9, 14, 9}, {"hello. i am also moth_dad. different moth", "there can only be one moth_dad", "we are a moth family now"}},
    {{8, 0, 8}, {"this stream got me through a hard week", "oh. thank you. that means a lot", "thats all. back to the bass"}},
    {{0, 15, 0}, {"a cashier recognized my voice today. he said root note", "he was right", "i still paid for the groceries"}}};
static uint8_t pc_last;                        /* how the last round went (0 none, 1 missed, 2 passed, 3 great), and surprise events said this level */
static const char *const PC_RETRY[3] = {"second try. we got this", "round two. i have a feeling", "again again again"};
static const char *const PC_GREAT[3] = {"that last round was CLEAN", "back to back. i will allow it", "chat remembers that last round"};
static const char *const PC_LATE[4] = {"just got here. whats happening", "is this the pitch thing", "did i miss it", "wait is she live"};
static uint8_t pc_ses_kick, pc_cb_done;        /* how many have been kicked since the game was switched on, and whether the callback has been said */

static const char *const PC_VAN_LV[PP_NLVL] = {"", "oh its the speaker one. any snacks in here", "the bass ends on the same note every time. just saying", "offbeat. the chord is late on purpose. i respect it", "loud one. my planet has no volume knob", "this one is just a chord i could live in", "this song wears sunglasses at night", "the ball keeps spinning and nobody stops it. respect", "bossa. the chords show up early. like me to snacks", "harpsichord. sounds like a drawer of forks. love it", "waltz. one two three. where does four go", "gospel. the iv chord is just home with a hat on", "why do the chords keep falling. is it gravity", "the low note says one thing and the chord says another. relatable", "this song is sad but the beat is chill. like me", "the song moved to a new key. no forwarding address", "nine songs. is this a buffet", "the song goes up and then it goes up again. i like that"};
static const char *const PC_VAN_SP[PP_NLVL] = {"", "espresso bpm. is that a drink or a speed", "i would try the espresso. i dont have a pulse. hm", "link in bio. what is a bio", "affiliate. like a cousin but for money", "6500K is just a number. i like it", "streamaura. 16 million colors. i know 4", "glowforge pro. sounds like a pokemon", "a mug. nice. what goes in it", "snooty wigs. do they come in antenna", "three espressos. bold", "faith in a tempo. i have faith in naps", "allegro. is that a snack", "well tempered. like a snack at room temperature", "a minor. is that a small snack", "a neon grid. can i eat it", "nine shots. i will take the snack size", "going up. is that a snack size mountain"};
static const char *const PC_VAN_MOD[3] = {"that guy was fine honestly", "mod is chill. i like her", "bye freebird guy. nice try"};
static const char *const PC_VAN_BACK = "still here. chat got bigger. nice";
static const char *const PC_WAVE[3] = {"W", "WWWWWWW", "ate. no crumbs"};
/* SPEAKHER'S JOURNEY. One story beat a level, said in chat during the listening bars, only the first time you play that level (a replay gets a small callback instead). The player is never named: they are the first viewer, and the last beat remembers it. 0 speakher, 7 HYPE_GOBLIN, 8 vibes_only, 9 moth_dad, 6 well_actually, 14 mod_mallow, 15 Van, 16 pitchbot (a system line) */
static const pc_conv_t PC_STORY[PP_NLVL] = {
    {{8, 0, 8}, {"hi. is this a music stream", "yes! um. hi! welcome!", "ok. staying"}},
    {{0, 8, 16}, {"wait. vibes_only. you came back", "i said i was staying", "vibes_only is speakher's first follower"}},
    {{9, 6, 14}, {"gerald is back", "a moth is not a viewer", "gerald has watched more streams than you"}},
    {{0, 7, 0}, {"i tried a new intro today. did anyone notice", "NOTICED. LOVED IT. WHAT WAS IT", "i said hi a little louder"}},
    {{16, 0, 15}, {"tone_ninja raided with 40 viewers", "a raid?? hi! there are snacks. no there arent", "there are never snacks here. its fine"}},
    {{0, 8, 0}, {"chat is so big. i dont know everyones name anymore", "you know mine", "i know yours"}},
    {{16, 0, 15}, {"stream health: poor. speakher is buffering", "sorry chat. my wifi is a drive through", "honestly she sounds the same"}},
    {{8, 14, 0}, {"remember when this stream had like 3 people", "two of them were bots", "and the third one is still here"}},
    {{16, 0, 7}, {"espresso bpm sent speakher a mug", "it says worlds okayest streamer", "WORLDS OKAYEST. CROWNED. HISTORIC"}},
    {{0, 15, 0}, {"i got invited to a collab with a lamp", "the lamp has more followers. respect", "the lamp did not show up"}},
    {{16, 8, 0}, {"pitch live award: most improved speaker (category of 1)", "you earned it", "i didnt know there were awards. im holding it now"}},
    {{0, 10, 0}, {"quiet stream today. just the regulars", "i like it like this", "me too"}},
    {{0, 14, 0}, {"someone requested four seasons. i only have one season", "which one", "stream season"}},   /* (Level 13: DRAFT) */
    {{0, 8, 0}, {"my bass note has been lying to me this whole time", "the bass is not the boss", "putting that on a mug"}},   /* (Level 14: DRAFT) */
    {{0, 9, 0}, {"todays home is A minor. its a little sad in here", "sad is a home too", "ok that was beautiful gerald"}},   /* (Level 15: DRAFT) */
    {{0, 7, 0}, {"my song moved to E minor. i didnt even pack", "how far is E minor from here", "four half steps and a whole vibe"}},   /* (Level 16: DRAFT) */
    {{0, 8, 0}, {"every song has a door. the door is a chord", "knock knock", "who is there. the new key"}}, {{0, 8, 14}, {"this is the song i wanted to play on my very first stream", "the theme?? you had a theme?", "i had a theme. i didnt have a stream"}}};   /* (Level 17: DRAFT) */
static const char *const PC_REPLAY[3] = {"rewatching the classics", "this is the one where it got good", "i was here for this one"};
static uint32_t pc_h(uint32_t a, uint32_t b)       /* a small scramble so the same round always chats the same way (the tests rely on it) */
{
    uint32_t h = a * 2654435761u + b * 40503u + 12345u;
    return (h >> 11) & 0xffffu;
}
static void pc_kick_line(const char *verb, const char *name)   /* "mod_mallow kicked NAME" or "mod_mallow timed out NAME", built into one of two buffers */
{
    const char *p = verb;
    char *o = pc_sb[pc_sbi & 1u];
    uint32_t n = 0u;
    while (*p && n < 22u)
        o[n++] = *p++;
    while (*name && n < 38u)
        o[n++] = *name++;
    p = "";
    while (*p && n < 38u)
        o[n++] = *p++;
    o[n] = 0;
    pc_say((uint8_t)PC_KICKLN, o);
    pc_sbi++;
}
static const char *const PC_CHEER[14] = {"YOU CAN DO IT!!!", "You're on FIRE SPEAKHER!!!!!!", "KEEP GOING YOU'RE SO CLOSE", "THIS IS YOUR MOMENT", "NOBODY CAN STOP YOU NOW", "BELIEVE!!!", "LEGEND IN THE MAKING", "YOU WERE BORN FOR THIS", "THE BOSS IS YOU", "ONE MORE BAR!!! ONE MORE BAR!!!", "SPEAKHER TO THE MOON", "i am crying in the best way", "WE BELIEVE IN YOU", "NUMBER ONE STREAMER!!!"};   /* the finale's chat: nothing but cheering (DRAFT copy) */
/* the medley's switches: the bar before a join she says something is coming; on the join she says, plainly, where home goes. DRAFT copy */
static const char *const PC_MSW[PP_MN - 1u] = {"ok switching things up!", "new song incoming!", "ok plot twist!", "switching again! hold on", "ok new vibe. ready?", "change of plans, chat!", "next one is LOUD. get ready", "last switch! lets go"};
static const char *const PC_MGO[PP_MN - 1u] = {"next bar, home is C. down a fourth from F", "next bar, home is D. up a whole step from C", "home is B now. down 3 half steps from D", "next bar, home is A. down a whole step from B", "home is F sharp now. down 3 half steps from A", "next bar, home is A. up 3 half steps from F sharp", "next bar, home is F. down 4 half steps from A", "next bar, home is D. down 3 half steps from F"};
/* the running gags: a few lines in order, each left up long enough to read. On the classical songs, the wig's sponsor; on synthwave, how to make it */
static const char *const PC_WIGAD[4] = {"This song is brought to you by our sponsor, snooty wigs.", "Support my channel, link is in the bio, www. snootywigs.com /speakher", "for a 3% discount on all purchases.", "snooty wigs. do they come in antenna"};
static const char *const PC_NEON[5] = {"The World is yours", "First you get the account", "Then you get the followers", "Then you get the power", "Then you get the affiliate links"};
static void pc_gag_reset(void)
{
    pc_gag_n = pc_gag_nx = 0u;
    pc_gag_b = 255u;
    pc_hold = 0u;
}
static volatile uint32_t pp_msw_n;   /* (the tests count them) */
static volatile uint32_t pp_dude_ln;          /* Level 4: how many times Van has cheered the siren */
static volatile uint32_t pp_solo_ln;          /* Level 5: how many times she has announced her solo (the tests count them) */
static void pc_bar(uint32_t bar, uint32_t lis, uint32_t cix)   /* a new bar: the chat. Quiet at the start, busier and weirder as the levels go on. One thing a bar, a few more at the biggest moments */
{
    uint32_t sc, h, lv = pp_lvl;
    uint8_t db = (uint8_t)(2u + lv % 3u);
    (void)cix;
    if (bar == 0u) {
        pc_say(0u, SH_LISTEN[lv]);
        return;
    }
    if (lv == 17u) {                                     /* the finale: the whole chat is cheering her on, a line every bar, and she answers now and then */
        uint32_t hh = pc_h(bar, 17u + 3u);
        if (bar % 5u == 0u)
            pc_say(0u, bar % 10u == 0u ? "I CAN FEEL IT. LETS GOOOOO" : "ok chat. THIS IS THE ONE");
        else
            pc_say((uint8_t)(hh & 1u ? 7u : 8u), PC_CHEER[hh % 14u]);
        return;
    }
    if (bar == 5u && lv == 10u) {                        /* Level 11: a second thing about the song while you listen */
        pc_put(0u, "waltz. i asked someone to dance. i am bolted down");
        return;
    }
    if (bar < lis) {
        if (bar == 1u)
            pc_say((uint8_t)PC_SYS, PC_WELCOME[lv]);
        else if (bar == 2u && pp_lvl >= PP_TOP) {    /* the first time on this level: her story moves on */
            pc_cvp = &PC_STORY[lv];
            pc_say(pc_cvp->w[0], pc_cvp->t[0]);
            pc_cvl = 1u;
            pc_nstory++;
        } else if (bar >= 3u && pc_cvl < 3u) {
            pc_say(pc_cvp->w[pc_cvl], pc_cvp->t[pc_cvl]);
            pc_cvl++;
            if (pc_cvp >= PC_STORY && pc_cvp < PC_STORY + PP_NLVL)
                pc_nstory++;
        } else if (bar == 2u)
            pc_say(db, DB_IN[lv]);
        else if (bar == 3u && (pc_last == 1u || pc_last == 3u)) {   /* the last round shapes what they say: a miss gets a second try, a great one a mention */
            pc_say(pc_last == 1u ? 8u : 7u, pc_last == 1u ? PC_RETRY[lv % 3u] : PC_GREAT[lv % 3u]);
            pc_last = 0u;
        } else if (bar == 3u && pp_lvl < PP_TOP)        /* a replay: someone has seen this one before */
            pc_say(lv & 1u ? 10u : 8u, PC_REPLAY[lv % 3u]);
        else if (bar == 3u && lv >= 1u)
            pc_say((uint8_t)(lv >= 3u ? 8u : 10u), lv >= 3u ? PC_GREET[lv & 3u] : PC_LURK[lv & 1u]);
        else if (bar >= 4u && lv >= 4u)
            pc_say((uint8_t)(bar == 4u ? 9u : 7u), bar == 4u ? PC_WEIRD[lv % 6u] : PC_HYPE[lv & 3u]);
        return;
    }
    sc = bar - lis;
    if (sc == 0u) {                                      /* the first beat you play on: the wig or the sunglasses land on her, right now */
        if (lv == 9u)
            pc_put(0u, "baroque. i put a wig on the speaker. i am the speaker");
        if (lv == 15u)
            pc_put((uint8_t)PC_SYS, "sunglasses on.");
        pc_prev = pp_score;
        return;
    }
    pc_prev = pp_score;
    if (pc_cool)
        pc_cool--;
    h = pc_h(sc, lv);
    if (lv == 9u && sc == 2u) {                          /* Level 10: and a third thing, about the harpsichord */
        pc_say(0u, "harpsichord. it's like a piano, but snootier");
        return;
    }
    {
        uint32_t wig = lv == 9u || lv == 10u || lv == 12u || lv == 13u, n = wig ? 4u : lv == 15u ? 5u : 0u, first = lv == 9u ? 4u : wig ? 8u : 7u;
        if (n && sc >= first && (pc_gag_n < n || sc < pc_gag_nx)) {
            if (pc_gag_n < n && sc >= pc_gag_nx && !pp_resc_soon) {   /* (if she is about to help, the joke waits) */
                pc_hold = 0u;
                pc_dn = 0u;
                pc_put((uint8_t)(wig && pc_gag_n == 3u ? PC_VAN : 0u), wig ? PC_WIGAD[pc_gag_n] : PC_NEON[pc_gag_n]);
                pc_gag_n++;
                pc_gag_b = (uint8_t)bar;
                pc_gag_nx = (uint8_t)(sc + (wig ? 2u : 1u));
                pc_hold = pc_dnow + (wig ? 4400u : 2200u);
                pc_fnext = pc_hold + 400u;
            }
            return;
        }
    }
    if (lv == PP_MED && sc < 8u * (PP_MN - 1u) && (sc & 7u) >= 6u) {   /* the medley: on the bar line, a warning, then where home goes */
        pc_put(0u, (sc & 7u) == 6u ? PC_MSW[sc >> 3] : PC_MGO[sc >> 3]);
        pc_fnext = pc_dnow + 2600u;                      /* (the room holds its breath, so the help stays on the screen) */
        pc_hold = pc_dnow + 1800u;
        pp_msw_n++;
        return;
    }
    if (lv == 3u && sc == 17u) {                         /* Level 4 (reggae): the bridge's lead wails like a siren; Van loves it, right as it climbs */
        pc_put((uint8_t)PC_VAN, "YEEEAAAAA DUUUUDE");
        pp_dude_ln++;
    }
    if (lv == 4u && sc == 15u) {                         /* Level 5 (rock): the bar before her solo she calls it, right on the bar line (not a moment later, like the rest of the chat) */
        pc_put(0u, "check out my solo!");
        pp_solo_ln++;
    }
    if (pc_trl == 1u) {                                  /* the mod answers a prank, in her own voice */
        pc_say((uint8_t)PC_MOD, pc_alt ? "nice try. same energy, new name" : PC_MODSAY[(pc_trw + lv) % 3u]);
        pc_trl = 2u;
    } else if (pc_trl == 2u) {                           /* and then the system line, by a rule: a first prank gets a timeout, a second a kick, a comeback under a new name a kick. Only ever about the prankster, never about the player */
        if (pc_npr == 1u) {
            pc_kick_line("mod_mallow timed out ", PC_WHO[11u + pc_trw].nm);
            pc_tout++;
        } else {
            pc_kick_line("mod_mallow kicked ", PC_WHO[(pc_alt ? 18u : 11u) + pc_trw].nm);
            pc_kicked++;
            if (pc_ses_kick < 255u)
                pc_ses_kick++;
        }
        pc_trl = 0u;
    } else if (lv >= 3u && sc == 7u && PC_AFF[lv][0]) {                   /* more sponsor each level: first the one read, then an affiliate link, then a second sponsor */
        pc_say(0u, PC_AFF[lv]);
    } else if ((lv == 2u || lv == 4u || lv == 7u) && sc == 2u && eo_ppbvol <= 1.05f) {   /* busy songs: she points at the bass knob (DRAFT copy) */
        pc_say(0u, "cant hear your bass? knob 2 turns you up");
    } else if (lv >= 8u && sc == 12u && pp_keymode == 0u) {   /* later: the surprise key (DRAFT copy) */
        pc_say(0u, "want a challenge? knob 3. every song in a surprise key");
    } else if (lv == 7u && (sc == 18u || sc == 19u || sc == 20u)) {   /* Level 8: she gets you ready for the key change, then calls it (DRAFT copy) */
        static const char *const KC[3] = {"ok chat. after this the whole song goes UP", "a whole step. new home. listen for it", "new key! find home again"};
        pc_say(0u, KC[sc - 18u]);
    } else if (lv >= 4u && sc == 18u && PC_AFF2[lv][0]) {
        pc_say(0u, PC_AFF2[lv]);
    } else if (lv >= 1u && sc == 5u) {                   /* the sponsor read: she is a creator now */
        pc_say(0u, PC_SPONSOR[lv]);
    } else if (sc == 16u) {
        pc_say(0u, SH_BRIDGE[lv]);
    } else if (sc == (lv == PP_MED ? 66u : 22u)) {
        pc_say(db, DB_OUT[lv]);
    } else if (lv >= 1u && (sc == 9u || (sc == 13u && lv >= 3u && lv != PP_MED) || (sc == 19u && lv >= 5u))) {
        static const char *const ALT[3] = {"beep. i mean hi. i am new here", "new account. can you play freebird", "second!!"};
        pc_npr++;
        if (pc_npr == 3u) {                              /* the one kicked last comes back under a new name */
            pc_alt = 1u;
            pc_say((uint8_t)(18u + pc_trw), ALT[pc_trw]);
        } else {
            pc_alt = 0u;
            pc_trw = (uint8_t)((sc + lv) % 3u);          /* a prankster: harmless, about the stream, never about you */
            pc_say((uint8_t)(11u + pc_trw), PC_TROLL[pc_trw]);
        }
        pc_trl = 1u;
    } else if (lv >= 2u && sc % 6u == 3u && pp_score >= 62000) {   /* a wave: when it is going well the room piles on */
        pc_say(7u, PC_WAVE[0]);
        pc_say(8u, PC_WAVE[1]);
        pc_say(9u, PC_WAVE[2]);
    } else if ((lv == 1u || lv == 4u || lv == 7u || lv == 10u) && sc == 17u && pp_lvl >= PP_TOP) {   /* a surprise: the first time on this level, something small and unexpected */
        pc_cvp = &PC_EVT[lv / 3u];
        pc_say(pc_cvp->w[0], pc_cvp->t[0]);
        pc_cvl = 1u;
        pc_nevt++;
    } else if (lv >= 1u && sc == 14u && pc_ses_kick && !pc_cb_done && !pc_kicked) {   /* a callback: someone remembers the one who was kicked, on a later level */
        pc_cb_done = 1u;
        pc_cvp = &PC_CB;
        pc_say(PC_CB.w[0], PC_CB.t[0]);
        pc_cvl = 1u;
        pc_ncv++;
    } else if (lv >= 1u && sc == 3u) {                   /* Van drops in: a treat, a few times a level, at set bars that nothing else uses */
        pc_say((uint8_t)PC_VAN, PC_VAN_LV[lv]);
        pc_nvan++;
    } else if (lv >= 1u && sc == (lv == PP_MED ? 8u : 6u)) {
        pc_say((uint8_t)PC_VAN, PC_VAN_SP[lv]);
        pc_nvan++;
    } else if (lv >= 1u && sc == 12u && pc_kicked) {
        pc_say((uint8_t)PC_VAN, PC_VAN_MOD[lv % 3u]);
        pc_nvan++;
    } else if (lv >= 4u && sc == 20u) {
        pc_say((uint8_t)PC_VAN, PC_VAN_BACK);
        pc_nvan++;
    } else if (pc_cvl < 3u) {                            /* a conversation going on between chatters: one line a bar, and it waits if something bigger happens */
        if (pc_cvp >= PC_STORY && pc_cvp < PC_STORY + PP_NLVL)
            pc_nstory++;
        pc_say(pc_cvp->w[pc_cvl], pc_cvp->t[pc_cvl]);
        pc_cvl++;
        pc_ncv++;
    } else if (lv >= 1u && (sc % 7u == 1u || (lv >= 4u && sc % 7u == 4u))) {
        pc_cv = (uint8_t)(lv >= 5u && (sc / 7u + lv) % 4u == 0u ? 11u + (sc / 7u + lv / 4u) % 3u : (sc / 7u * 3u + lv * 5u + (lv >= 4u && sc % 7u == 4u)) % 11u);   /* from level 6 now and then it is an argument */
        pc_cvl = 0u;
        pc_cvp = &PC_CONV[pc_cv];
        pc_say(PC_CONV[pc_cv].w[0], PC_CONV[pc_cv].t[0]);
        pc_cvl = 1u;
        pc_ncv++;
    } else if (sc % 3u == 1u && pp_score >= 62000) {
        if (h % 3u == 0u)
            pc_say(8u, PC_SUP[h % 5u]);
        else if (h % 3u == 1u && lv >= 2u)
            pc_say(7u, PC_HYPE[h % 4u]);
        else
            pc_say(db, PC_GOOD[(sc / 3u + lv) & 3u]);
    } else if (sc % 5u == 4u && pp_score >= 40000 && pp_score < 55000) {
        pc_say(h & 1u ? 8u : db, h & 1u ? PC_SUP[h % 5u] : PC_MEH[(sc / 5u + lv) % 3u]);
    }
}
static void pc_free(uint32_t now, uint32_t lv, uint32_t bar, uint32_t lis)   /* the room being the room: lines that come on their own clock, not the bar's. Late arrivals, someone repeating someone, spam, the odd weird one; the later the level the sooner the next */
{
    uint32_t h, k, gap;
    if (bar < 2u)
        return;
    if (!pc_fnext) {
        pc_fnext = now + 2600u;
        return;
    }
    if ((int32_t)(now - pc_fnext) < 0)
        return;
    h = pc_h(pc_fn++, lv + 31u);
    gap = 5200u - lv * 260u + h % 4200u;                  /* about every 5 to 9 s at the start, every 2 to 6 s on the busiest level */
    pc_fnext = now + gap;
    if (lv == 17u) {                                     /* the finale: cheers all the time */
        pc_put((uint8_t)(h & 1u ? 7u : 5u), PC_CHEER[(h >> 3) % 14u]);
        pc_fnext = now + 1400u + h % 1400u;
        return;
    }
    if (bar < lis)
        k = h % 3u == 0u ? 4u : 99u;                     /* while she is still listening only the odd late arrival */
    else
        k = h % 7u;
    if (k == 99u)
        return;
    pc_nfree++;
    if (k == 0u)
        pc_put(5u, PC_SPAM[h % 6u]);
    else if (k == 1u && lv >= 2u)
        pc_put(6u, PC_PEDANT[h % 4u]);
    else if (k == 2u)
        pc_put(9u, PC_WEIRD[h % 6u]);
    else if (k == 4u) {
        pc_put(4u, PC_LATE[h % 4u]);
        pc_nlate++;
    } else if (k == 5u && lv >= 2u && pc_cnt && pc_who[pc_cnt - 1u] >= 2u && pc_who[pc_cnt - 1u] <= 13u) {   /* someone repeats what was just said */
        const char *t = pc_txt[pc_cnt - 1u];
        pc_put((uint8_t)(pc_who[pc_cnt - 1u] == 8u ? 7u : 8u), t);
        pc_necho++;
    } else if (k == 6u && lv >= 3u)
        pc_put(7u, PC_HYPE[h % 4u]);
    else
        pc_put(8u, PC_SUP[h % 5u]);
}
static void pp_counts(uint32_t dt)           /* the viewers follow how you are doing (up and down, a few at a time); the sound check has its three */
{
    static const uint16_t BASE[PP_NLVL] = {12, 30, 80, 200, 500, 1200, 3000, 8000, 15000, 25000, 40000, 60000, 65000, 65500, 65535, 65535, 65535, 65535};
    int32_t tv = 1, d, s;
    pp_vacc += dt;
    while (pp_vacc >= 200u) {
        pp_vacc -= 200u;
        if (pp_ph >= PP_PLAY) {
            tv = (int32_t)BASE[pp_lvl] * (50 + pp_score / 1000) / 100;
            if (tv < 1)
                tv = 1;
        }
        d = tv - (int32_t)pp_view;
        s = d / 6;
        if (s == 0)
            s = d > 0 ? 1 : d < 0 ? -1 : 0;
        pp_view = (uint32_t)((int32_t)pp_view + s);
        if (pp_view > pp_vpeak)
            pp_vpeak = pp_view;
    }
}
/* THE OPENING. You are her first and only viewer: she says hello, says what she is doing, and asks you to play along; then the sound check begins (the count of four). DRAFT copy. */
#define PP_INTRO_N 5u
static const uint16_t PP_INTRO_T[PP_INTRO_N] = {1400u, 5000u, 7700u, 10300u, 12700u};
static const char *const PP_INTRO_S[PP_INTRO_N] = {"oh! hi! you're my first viewer. like, ever", "i'm not live live yet. just testing my sound", "can you help me check it?", "i'll count to four, then play a note", "you play the same note with me. ok?"};
#define PP_INTRO_MS 16000u
/* after the chord step: why the root matters, and why that is her whole plan. DRAFT copy. */
#define PP_HOME_N 4u
static const uint16_t PP_HOME_T[PP_HOME_N] = {0u, 2400u, 4800u, 7200u};
static const char *const PP_HOME_S[PP_HOME_N] = {"hear that? the chord sits right on your note", "that's the root. it sounds like home", "if chat feels like home, people stay", "and if they stay... my channel grows!"};
#define PP_HOME_MS 9600u
static uint8_t pp_home_n;
#define PP_AD_CARD_MS 4500u                  /* an ad is two cards: the thumbnail, then a call to action */
#define PP_AD_BRK_MS 1500u                   /* before every ad, the platform's flashing notice */
#define PP_AD_PREM_MS 2800u                  /* the Premium card after it */
#define PP_AD_MS 9000u                       /* the whole ad; PLAY skips it after the first two seconds */
static volatile uint32_t pp_vox_n, pp_jam_n;   /* the ad's voice syllables and music steps so far (the tests count them) */
static void pp_ad_snd(uint32_t el, uint32_t k)   /* an ad's sound: a loud, pushy jingle and a hype patter in Van's voice that goes up at the end of every phrase, like a grifter asking you to believe it */
{
    static const int8_t MEL[2][16] = {{0, 4, 7, 4, 12, 7, 4, 7, 5, 9, 12, 9, 17, 12, 9, 12}, {0, 7, 12, 7, 4, 7, 12, 16, 7, 11, 14, 11, 5, 9, 12, 17}};
    static const uint8_t PENT[5] = {0, 2, 4, 7, 9};
    static uint32_t lstep = 0xFFFFu, vnext, vn, vph;
    uint32_t per = k ? 165u : 190u, st = el / per, ce = el % PP_AD_CARD_MS;
    if (el < 40u) {
        lstep = 0xFFFFu;
        vnext = 300u;
        vn = 0u;
        vph = 0u;
    }
    if (st != lstep) {                       /* the jingle: kick on the beat, a hat on every step, stabs on the off-beats, a bouncy bass and a bright riff on top */
        uint32_t s16 = st & 15u, bar = s16 >> 3, j;
        int32_t root = bar ? 5 : 0, third = bar ? 9 : 4, fifth = bar ? 12 : 7;
        lstep = st;
        eo_pplvl = 1u;                       /* the pop level's bright saws */
        eo_ppchk = 0u;
        if (!(s16 & 1u)) {
            eo_step_trig++;
            for (j = 0; j < 3u; j++)
                eo_chord_note[j] = -1;
        } else {
            eo_chord_note[0] = PP_OCT + root;
            eo_chord_note[1] = PP_OCT + third;
            eo_chord_note[2] = PP_OCT + fifth;
        }
        eo_brush_vel = (s16 & 1u) ? 1.0f : 0.75f;
        eo_brush_trig++;
        eo_chord_note[3] = PP_OCT + 12 + MEL[k & 1u][s16];
        eo_mtrig++;
        eo_bass_note = 36 + root + ((s16 & 1u) ? 12 : 0);
        eo_bass_vel = 1.0f;
        eo_bass_trig++;
        pp_jam_n++;
    }
    if (ce >= 250u && ce < PP_AD_CARD_MS - 500u && el >= vnext) {   /* the patter: a phrase of 5 to 8 "wah"s that speeds up, stresses every third, then a big rising one */
        uint32_t len = 5u + (vph & 3u);
        int32_t n = 60 + PENT[(vn * 2u + vph) % 5u] + ((vn % 3u) == 0u ? 7 : 0);
        float gl = (vn & 1u) ? -0.3f : 0.4f;
        if (vn + 1u == len) {
            n += 9;
            gl = 1.1f;
        }
        eo_blub_soft = 1;
        eo_blub_note = n;
        eo_blub_glide = gl;
        eo_blub_trig++;
        pp_vox_n++;
        if (vn + 1u == len) {
            vn = 0u;
            vph++;
            vnext = el + 420u;
        } else {
            vnext = el + 140u - vn * 6u;
            vn++;
        }
    }
}
static void pp_ad_hush(void)                 /* the ad is over: the music and the voice stop */
{
    uint32_t j;
    eo_ad_gain = 1.0f;
    for (j = 0; j < CHORD_VOICES; j++)
        eo_chord_note[j] = -1;
}
#define PP_ADX_N 12u                           /* the pool's ads (a table row each, further down) */
#define PP_AD_POOL (2u + PP_ADX_N)
#define PP_COS(x) fm_sinf((x) + 1.5708f)
static uint8_t pp_ad_seq, pp_ad_init;         /* the ads come round in turn (all seven before any comes back), starting somewhere different each time the game is switched on */
static uint32_t pp_ad_pick(void)
{
    uint32_t k;
    if (!pp_ad_init) {
        pp_ad_init = 1u;
        pp_ad_seq = (uint8_t)((plat_ms() / 7u) % PP_AD_POOL);   /* where in the round to start: set by when you got there, so not the same two every time */
    }
    k = pp_ad_seq;
    pp_ad_seq = (uint8_t)((pp_ad_seq + 3u) % PP_AD_POOL);   /* three along each time: the next ad is never one like the last, and 3 and 14 share no factor, so all fourteen come round */
    return k;
}
static void pp_ad_begin(uint32_t now, uint32_t k, uint32_t next)   /* the stream breaks for an ad: the music stops, the keys do nothing */
{
    pp_ph = PP_AD;
    pp_ad_k = (uint8_t)k;
    pp_ad_next = (uint8_t)next;
    pp_ad_t0 = now;
    pp_ad_bt = now;
    pp_ad_pf = 0u;
    eo_ad_gain = 0.7f;
    pp_ad_el = 0u;
    eo_ppglide = 0;                      /* (the ad's jingle starts plain: no slide left over from the level's lead) */
    pp_beat_on = 0;
    pp_lit = 0u;
    pp_chord(9u);
    voice_note = -1;
    look_glow = 0u;
    ui.redraw = 1;
}
static void pp_check_begin(uint32_t now, uint32_t step);
static void pp_intro_begin(uint32_t now)     /* the opening: the chat, her words, no music yet */
{
    eo_pplvl = PP_NLVL;                  /* (the sound check has its own plain instruments, not the level's) */
    eo_ppchk = 1u;
    pp_ph = PP_CHECK;
    pp_t0 = now;
    pp_match = 0u;
    pp_pro_done = 0;
    pp_pro_step = 0u;
    pp_pro_on = 0;
    voice_note = -1;
    look_face = 0u;
    look_glow = 0u;
    pp_intro = 1u;
    pp_intro_n = 0u;
    pp_intro_t = now;
    pp_first = 1u;
}
static void pp_check_begin(uint32_t now, uint32_t step)   /* the sound check starts: a count of four, then she plays and you play with her */
{
    eo_pplvl = PP_NLVL;
    eo_ppchk = 1u;
    pp_ph = PP_CHECK;
    pp_t0 = now;
    pp_match = 0u;
    pp_pro_done = 0;
    pp_pro_step = (uint8_t)step;
    pp_beat_per = 333u;
    pp_pro_sig++;
    pp_pro_on = 1;
    voice_note = -1;
    look_face = 1u;
    look_glow = 0u;
}
static void pp_found_begin(uint32_t now)
{
    {                                        /* the surprise key for this song (knob 3), never the same as the last one */
        static const int8_t K1[4] = {2, -2, 5, -5}, K2[9] = {2, -2, 5, -5, 3, -3, 4, -4, 6};   /* D, Bb, F, G; very hard adds Eb, A, E, Ab, F# */
        static uint32_t ks_s = 0x2BEEFu;
        int32_t nk = 0, tries = 0;
        if (pp_keymode) {
            do {
                ks_s = ks_s * 1664525u + 1013904223u + now;
                nk = pp_keymode == 1u ? K1[(ks_s >> 16) % 4u] : K2[(ks_s >> 16) % 9u];
            } while (nk == pp_basekey && ++tries < 8);
        }
        pp_basekey = nk;
    }
    pp_mel_n = 0u;
    eo_pplvl = pp_lvl;
    eo_ppchk = 0u;
    pc_clear();
    pc_h0 = pp_hearts;
    pp_hacc = 0u;
    pp_ph = PP_PLAY;
    pp_t0 = now;
    pp_bar = 0xFFu;
    pp_score = 50000;
    pp_resc_reset();
    pp_sec = 0;
    pp_emb = 0;
    pp_final = 0;
    pp_held = 0;
    eo_pppad = 0;
    pp_hold = 0u;
    pp_groove = 0u;
    pp_gon = 0u;
    pp_off = 0;
    pp_gate = 1.0f;
    eo_ad_gain = 1.0f;
    pp_grace_end = 0u;
    pp_ok_t = 0u;
    pp_pro_on = 0;
    pp_beat_per = pp_legacy ? 333u : PP_PER[pp_lvl];
    pp_tbar = 0u;
    pp_band = pp_lvl;
    pp_btbar = 0u;
    pp_beat_sig++;
    pp_beat_on = 1;
    voice_note = -1;
    look_glow = 0u;
    look_face = 0u;
}
static void pp_enter(void)
{
    uint32_t top = PP_TOP > PP_NLVL ? 0u : PP_TOP;     /* the levels you have passed (saved): you come back to the next one */
    pp_on = 1;
    pp_pz = 0u;
    pp_poff = 0u;
    eo_ppmode = 1;
    pp_lvl = (uint8_t)(top >= PP_NLVL ? PP_NLVL - 1u : top);
    pp_last = plat_ms();
    pp_cur = -1;
    pp_score = 50000;
    pp_resc_reset();
    pp_hearts = 0u;
    pp_view = 3u;
    pp_vacc = 0u;
    pc_clear();
    pp_view = 1u;                            /* the opening is always played, for now (the saved level is where you go on afterwards): you are her only viewer */
    pp_ph = PP_CHECK;                        /* the splash, then the list of creators, then her opening */
    pp_pro_on = 0;
    pp_intro = 0u;
    pp_pre = 3u;                             /* 3 the dark room (waits for PLAY), then 1 the zoom and the splash, then 2 the list */
    pp_crk_n = 0u;
    pp_cine_t = plat_ms();
    pp_cur_x = -99;
    pp_cur_dn = 0u;
    pp_cur_auto = 1u;
    pp_csel = 0u;
    pp_nope_t = 0u;
    ui.redraw = 1;
}
static void pp_exit(void)
{
    pp_on = 0;
    pp_pz = 0u;
    pp_poff = 0u;
    pp_pre = 0u;
    eo_ppmode = 0;
    pp_keysemi = 0;
    eo_keymul = 1.0f;
    eo_pppad = 0;
    pp_groove = 0u;
    pp_gon = 0u;
    pp_off = 0;
    pp_gate = 1.0f;
    eo_ad_gain = 1.0f;
    pp_key_note = -1;
    pp_lit = 0u;
    pp_beat_on = 0;
    pp_pro_on = 0;
    pp_sec = 0;
    pp_emb = 0;
    pp_final = 0;
    pp_held = 0;
    voice_note = -1;
    voice_fx = 0xFFu;
    voice_vel = 0.8f;
    pp_chord(9u);
    look_glow = 0u;
    look_face = 0u;
}
static void pp_knob(int32_t e)               /* knob 1: browsing the new creators; later, any level you have passed, and the next one (the level starts at once, not in the sound check) */
{
    int32_t top, mx, n;
    if (pp_pre == 3u) {                      /* the waiting room (the computer, before you lean in): pick any level you have passed, or the next one */
        int32_t tp = (int32_t)(PP_TOP > PP_NLVL ? 0u : PP_TOP), m2 = tp >= (int32_t)PP_NLVL ? (int32_t)PP_NLVL - 1 : tp;
        pp_lvl = (uint8_t)clamp((int32_t)pp_lvl + (e > 0 ? 1 : -1), 0, m2);
        ui.redraw = 1;
        return;
    }
    if (pp_pre) {
        if (pp_pre == 2u) {
            pp_csel = (uint8_t)clamp((int32_t)pp_csel + (e > 0 ? 1 : -1), 0, 2);
            pp_cur_auto = 0u;                /* turning the knob takes over from the mouse */
            pp_cur_x = -99;
            ui.redraw = 1;
        }
        return;
    }
    top = (int32_t)(PP_TOP > PP_NLVL ? 0u : PP_TOP);
    mx = top >= (int32_t)PP_NLVL ? (int32_t)PP_NLVL - 1 : top;
    n = clamp((int32_t)pp_lvl + (e > 0 ? 1 : -1), 0, mx);
    if (pp_ph <= PP_RES || n == (int32_t)pp_lvl)
        return;
    pp_lvl = (uint8_t)n;
    pp_cur = -1;
    pp_found_begin(pp_ms());
}
static const char *const PP_ROOTM[3] = {"KNOB 3: ROOT IS C", "KNOB 3: NEW ROOT", "KNOB 3: ANY ROOT"};   /* the root mode (the surprise key), as the waiting room and the end cards show it */
static volatile uint8_t pp_kn2, pp_kn3;      /* the knob step of the sound check: that knob has been turned since it began */
static float pp_kn_v;                        /* your bass volume when last looked at */
static uint8_t pp_kn_said, pp_noknob;        /* she has mentioned knob 3; the tests can leave the step out */
static uint32_t pp_kn_t;                     /* when the last thing happened in it */
static void pp_knob_bass(int32_t e)          /* knob 2: your bass, louder or softer (the chat bot says where it is) */
{
    static char t[24];
    float v = eo_ppbvol + (e > 0 ? 0.1f : -0.1f);
    int32_t n;
    v = v < 0.3f ? 0.3f : v > 2.5f ? 2.5f : v;
    eo_ppbvol = v;
    pp_kn2 = 1u;
    n = (int32_t)(v * 10.0f + 0.5f);
    {
        const char *a = "your bass: ";
        uint32_t i = 0, j = 0;
        while (a[j])
            t[i++] = a[j++];
        if (n >= 10)
            t[i++] = (char)('0' + n / 10);
        t[i++] = (char)('0' + n % 10);
        t[i++] = '/';
        t[i++] = '1';
        t[i++] = '0';
        t[i] = 0;
    }
    if (!pp_pre && (pc_cnt == 0u || pc_txt[pc_cnt - 1u] != t))   /* (while it is the newest line it just counts up or down in place, instead of a line for every click) */
        pc_put((uint8_t)PC_SYS, t);
    ui.redraw = 1;
}
static void pp_knob_key(int32_t e)           /* knob 3: the surprise key, off, on, very hard (from the next song) */
{
    static const char *const T[3] = {"surprise key: off. every song in C", "surprise key: on. next song, a new key", "surprise key: VERY HARD. any key at all"};
    int32_t m = (int32_t)pp_keymode + (e > 0 ? 1 : -1);
    pp_kn3 = 1u;
    m = m < 0 ? 0 : m > 2 ? 2 : m;
    if (m == (int32_t)pp_keymode)
        return;
    pp_keymode = (uint8_t)m;
    if (!pp_pre && pp_ph != PP_END)          /* (the waiting room and the end card show it themselves; her chat has not started, or is over) */
        pc_say((uint8_t)PC_SYS, T[m]);
    ui.redraw = 1;
}
static void pp_frame(uint32_t now, uint32_t new_keys, uint32_t keys, uint32_t new_btn)
{
    uint32_t dt = now - pp_last, k;
    pp_last = now;
    if (dt > 100u)
        dt = 100u;
    pp_counts(dt);
    if (new_btn & (1u << B_REC))
        pp_perf ^= 1u;
    pp_perf_dt16 = (pp_perf_dt16 * 7u + dt * 16u) / 8u;
    if (new_btn & (1u << B_HOME)) {
        pp_exit();
        sel_enter();
        return;
    }
    if (pp_pre) {                            /* the Pitch Live splash and the list of creators: no music, the keys do nothing */
        voice_note = -1;
        pp_cur = -1;
        pp_lit = 0u;
        if (pp_pre == 3u) {                  /* the dark room waits: crickets outside, until PLAY */
            uint32_t p = (now - pp_cine_t) % 1300u;
            int32_t on = (p < 200u && (p % 50u) < 22u) || (p >= 560u && p < 710u && ((p - 560u) % 50u) < 22u) ? (p < 200u ? 98 : 101) : -1;
            if (on >= 0 && eo_chord_note[3] < 0) {   /* a chirp: a high note, retriggered in a fast trill (two crickets, one higher) */
                eo_chord_note[3] = on;
                eo_mtrig++;
                pp_crk_n++;
            } else if (on < 0)
                eo_chord_note[3] = -1;
            if (new_btn & (1u << B_PLAY)) {
                eo_chord_note[3] = -1;
                pp_pre = 1u;
                pp_cine_t = now - 2200u;     /* the screen is already on: lean in straight away */
            }
            ui.redraw = 1;
            return;
        }
        if (pp_cur_auto) {                   /* the mouse does it by itself: to START, click; then from the edge to SpeakHer, click */
            uint32_t t = now - pp_cine_t;
            int32_t x0, y0, x1, y1, t0, t1;
            float u;
            if (pp_pre == 1u) {
                x0 = 236; y0 = -34; x1 = 126; y1 = 212; t0 = 3900; t1 = 5300;   /* from off the top right */
            } else {
                x0 = 246; y0 = 150; x1 = 112; y1 = 96; t0 = 200; t1 = 1600;
            }
            if ((int32_t)t < t0) {
                pp_cur_x = -99;
            } else {
                u = (int32_t)t >= t1 ? 1.0f : (float)((int32_t)t - t0) / (float)(t1 - t0);
                u = u * u * (3.0f - 2.0f * u);
                pp_cur_x = x0 + (int32_t)((float)(x1 - x0) * u);
                pp_cur_y = y0 + (int32_t)((float)(y1 - y0) * u);
            }
            if (pp_pre == 2u && (int32_t)t >= t1)
                pp_csel = 0u;                /* the pointer is on her channel */
            if ((int32_t)t >= t1 + 150 && !pp_cur_dn && (int32_t)t < t1 + 400) {
                pp_cur_dn = 1u;              /* click */
                eo_brush_vel = 0.55f;
                eo_brush_trig++;
            }
            if ((int32_t)t >= t1 + 400)
                pp_cur_dn = 0u;
            if ((int32_t)t >= t1 + 650) {
                pp_cur_dn = 0u;
                if (pp_pre == 1u) {
                    pp_pre = 2u;
                    pp_cine_t = now;
                    pp_cur_x = -99;
                } else {
                    pp_pre = 0u;
                    pp_cur_x = -99;
                    pp_intro_begin(now);
                    return;
                }
            }
        }
        if (new_btn & (1u << B_PLAY)) {
            pp_cur_x = -99;
            pp_cur_dn = 0u;
            pp_cine_t = now;
            if (pp_pre == 1u) {
                pp_pre = 2u;
            } else if (pp_csel == 0u) {      /* her channel: the opening begins */
                pp_pre = 0u;
                pp_intro_begin(now);
            } else {
                pp_nope_t = now;             /* the others are not live right now */
            }
        }
        ui.redraw = 1;
        return;
    }
    if (new_keys) {                          /* the newest key you press is the note you are playing */
        for (k = 0; k < 32u; k++)
            if (new_keys & (1u << k)) {
                pp_cur = (int8_t)k;
                break;
            }
    } else if (pp_cur >= 0 && !(keys & (1u << (uint32_t)pp_cur))) {
        pp_cur = -1;
        for (k = 0; k < 32u; k++)
            if (keys & (1u << k)) {
                pp_cur = (int8_t)k;
                break;
            }
    }
    if (pp_auto && pp_ph == PP_PLAY && pp_tbar >= 2u * PP_CYC[pp_lvl] && pp_tbar < 2u * PP_CYC[pp_lvl] + PP_NB)
        pp_cur = (int8_t)(7 + (int32_t)PP_CH[pp_chord_for(pp_lvl, pp_tbar)][0] + pp_keysemi);   /* a test player that holds every bar's root perfectly (the host renders each level's full arrangement from it) */
    pp_key_note = pp_cur >= 0 ? KEY_NOTE0 + pp_cur - 24 : -1;
    voice_note = pp_cur >= 0 ? pp_key_note + pp_off : -1;   /* every note you play sounds two octaves down: C4 sounds as C2, a bass under the music (the notes under the lowest C of the keyboard sit best), and the keys stay in order all the way up */
    voice_vel = 0.18f * pp_gate;             /* quiet enough to sit inside her music (the groove shapes it, once it is going); 44% under the old 0.32 (0.224 before 0.55.206) */
    voice_fx = V_WARM;                       /* a warm sustained tone: your part is always the pad under her music, a different sound from hers */
    if (pp_ph == PP_CHECK && pp_intro) {     /* her opening words, one by one */
        static uint32_t tnext, poff;
        uint32_t el = now - pp_intro_t;
        if (el < 40u) {
            tnext = 0u;
            poff = 0u;
        }
        look_face = el < 900u ? 0u : el < 1300u ? 2u : 4u;   /* bored and passive until she sees you came in; a start; then happy */
        look_glow = el >= 900u && el < 1300u ? 1u : 0u;
        if (pp_intro_n < PP_INTRO_N && el + 650u >= PP_INTRO_T[pp_intro_n] && el >= tnext) {   /* she types: soft keyboard clicks before each line */
            eo_brush_vel = 0.16f + 0.08f * (float)((el / 7u) & 1u);
            eo_brush_trig++;
            pp_type_n++;
            tnext = el + 60u + (el * 13u) % 55u;
        }
        while (pp_intro_n < PP_INTRO_N && el >= PP_INTRO_T[pp_intro_n]) {
            pc_say(0u, PP_INTRO_S[pp_intro_n]);
            pp_intro_n++;
            eo_chord_note[3] = 88;           /* and the chat's ping when it posts: two quick high notes */
            eo_mtrig++;
            pp_ping_n++;
            poff = el + 90u;
        }
        if (poff && el >= poff) {
            if (eo_chord_note[3] == 88) {
                eo_chord_note[3] = 93;
                eo_mtrig++;
                poff = el + 240u;
            } else {
                eo_chord_note[3] = -1;
                poff = 0u;
            }
        }
        if (el >= PP_INTRO_MS || (new_btn & (1u << B_PLAY))) {   /* PLAY skips ahead to the count of four */
            eo_chord_note[3] = -1;
            pp_intro = 0u;
            pp_check_begin(now, 0u);
        }
    } else if (pp_ph == PP_CHECK && pp_pro_step == 2u) {   /* the knobs: the band goes round on C, nothing is judged. First your bass, then the surprise key; she moves on when you have turned each, or after a while if you do not. PLAY skips it */
        uint32_t el = now - pp_kn_t;
        look_face = pp_cur >= 0 ? 3u : 4u;
        look_glow = pp_cur >= 0 && (KEY_NOTE0 + pp_cur) % 12 == 0 ? 1u : 0u;
        if (!pp_kn_said) {
            if (pp_kn2) {                    /* (the wait starts again at each turn, so she lets you finish) */
                pp_kn2 = 2u;
                if (eo_ppbvol != pp_kn_v) {
                    pp_kn_v = eo_ppbvol;
                    pp_kn_t = now;
                    el = 0u;
                }
            }
            if (el >= (pp_kn2 ? 2000u : 9000u)) {
                pc_say(0u, "want a challenge? turn knob 3. songs wont always be in C");
                pp_kn_said = 1u;
                pp_kn3 = 0u;
                pp_kn_t = now;
            }
        } else if (pp_kn3) {
            pp_kn3 = 0u;
            pp_kn_said = 2u;
            pp_kn_t = now;
            el = 0u;
        }
        if ((new_btn & (1u << B_PLAY)) || pp_pro_done || (pp_kn_said && now - pp_kn_t >= (pp_kn_said == 2u ? 3000u : 7000u))) {
            pp_pro_on = 0u;
            pp_pro_deg = -1;
            for (k = 0; k < CHORD_VOICES; k++)
                eo_chord_note[k] = -1;
            pp_found_begin(now);
        }
    } else if (pp_ph == PP_CHECK) {
        int32_t d = pp_pro_deg;
        if (d >= 0 && pp_cur >= 0 && (KEY_NOTE0 + pp_cur) % 12 == d) {
            pp_match += dt;
            look_glow = 1u;
            look_face = 4u;
        } else if (d >= 0 && pp_cur >= 0) {
            look_glow = 3u;
            look_face = 5u;
        } else {
            look_glow = 0u;
            look_face = 1u;
        }
        if (!pc_noted && pp_pro_beat >= 4u && pp_pro_step == 0u && pp_first) {   /* her notes begin: one line, once */
            pc_noted = 1u;
            pp_first = 0u;
            pc_say(0u, "go! play my note with me");
        }
        if (pp_pro_done) {                   /* her notes are over: were you with her for about half of them? */
            pp_pro_on = 0;
            pp_ok = (uint8_t)(pp_match >= 1300u * PP_SCN[pp_pro_step]);
            pc_say(0u, !pp_ok ? "hm. one more time?" : pp_pro_step == 0u ? "oh! it works! you can hear me!" : PP_HOME_S[0]);
            pp_home_n = 1u;
            look_glow = pp_ok ? 1u : 2u;
            look_face = pp_ok ? 4u : 0u;
            pp_ph = PP_RES;
            pp_t0 = now;
        }
    } else if (pp_ph == PP_RES) {
        if (pp_ok && pp_pro_step == 1u) {    /* she explains home: the root under the chord, and chat as a home people stay in (PLAY skips her) */
            while (pp_home_n < PP_HOME_N && now - pp_t0 >= PP_HOME_T[pp_home_n]) {
                pc_say(0u, PP_HOME_S[pp_home_n]);
                pp_home_n++;
            }
            if ((new_btn & (1u << B_PLAY)) || (now - pp_t0 >= PP_HOME_MS && pp_noknob))
                pp_found_begin(now);
            else if (now - pp_t0 >= PP_HOME_MS) {
                pp_check_begin(now, 2u);
                pc_say(0u, "hold that C and turn knob 2. thats your bass, up or down");
                pp_kn2 = pp_kn3 = pp_kn_said = 0u;
                pp_kn_v = eo_ppbvol;
                pp_kn_t = now;
            }
        } else if (now - pp_t0 >= 1400u) {
            if (pp_ok && pp_pro_step == 0u) {
                pp_check_begin(now, 1u);
                pc_say(0u, "same note again. now i'll put a chord on it");
            }
            else
                pp_check_begin(now, pp_pro_step);
        }
    } else if (pp_ph == PP_PLAY) {
        uint32_t bar = pp_tbar, root, j, lis = 2u * PP_CYC[pp_lvl];
        int32_t rate;
        uint8_t kind = 0;                    /* 0 nothing held, 1 root, 2 chord tone, 3 wrong */
        if (bar >= lis + PP_NB) {
            pp_ph = PP_END;
            pp_t0 = now;
            pp_beat_on = 0;
            pp_sec = 0;
            pp_emb = 0;
            pp_final = 0;
            pp_held = 0;
            pp_chord(9u);
            voice_note = -1;
            pp_pass = (uint8_t)(pp_score >= PP_PASS);
            pc_last = (uint8_t)(!pp_pass ? 1u : pp_score >= 85000 ? 3u : 2u);
            if (pp_pass && PP_TOP < pp_lvl + 1u) {       /* a level passed is kept, now, in the quiet: a retry never takes it back */
                PP_TOP = (uint8_t)(pp_lvl + 1u);
                set_dirty = 1;
                store_now();
            }
            look_glow = pp_pass ? 1u : 3u;
            look_face = pp_pass ? 4u : 5u;
            if (pp_pass)                     /* a pass gets an ad before SpeakHer's card; a miss goes straight to the card */
                pp_ad_begin(now, pp_ad_pick(), 1u);
        } else {
            uint32_t cix = pp_chord_for(pp_lvl, bar), sc = bar >= lis ? bar - lis : 0u;
            pc_flush(now);
            pc_free(now, pp_lvl, bar, lis);
                if (bar != pp_bar) {
                uint32_t target;
                pp_bar_len = now - pp_bar_t;
                pp_bar = (uint8_t)bar;
                pp_bar_t = now;
                pc_dl = bar > 0u;                    /* (her first line, as the music starts, is on the dot: that is her reacting, not the room)  */
                pc_dnow = now;
                pp_grace_end = now + PP_GRACE;
                /* the lift follows how you are doing, one step a bar, and only falls gently when you are far off: it is never taken away at once */
                target = pp_score >= 78000 ? 3u : pp_score >= 66000 ? 2u : pp_score >= 54000 ? 1u : 0u;
                if (bar < lis)
                    pp_emb = pp_lvl == PP_MED ? 2u : 0u;   /* (the medley is a megamix: the band is full from the start, and the lift only adds its top) */
                else if (target > pp_emb) {
                    pp_emb++;
                    pc_say(0u, SH_LIFT[pp_emb - 1]);          /* the music grows: she notices, and lights up for a moment */
                    pc_exc_t = now + 1200u;
                } else if (pp_score < 40000 && pp_emb > (pp_lvl == PP_MED ? 2u : 0u))
                    pp_emb--;
                pc_bar(bar, lis, cix);
                if (bar >= lis)
                    pp_wash_bar(now, pp_lvl, bar - lis);
                pc_dl = 0u;
                (void)sc;
            }
            root = PP_CH[cix][0];
            if (pp_cur >= 0) {
                uint32_t pc = (uint32_t)(KEY_NOTE0 + pp_cur + 120 - pp_keysemi) % 12u;   /* (in the key the band is in: after a key change the root moves with it) */
                kind = 3;
                for (j = 0; j < 3u; j++)
                    if (PP_CH[cix][j] == pc)
                        kind = j == 0u ? 1 : 2;
                if (pp_d7 && cix == 4u && (pc == 5u || pc == 6u))   /* (Level 9's D7: F sharp is in the chord, F is not) */
                    kind = pc == 6u ? 2 : 3;
                (void)root;
            }
            if (kind == 1u) {                /* a held root turns, in a few seconds, into a bass groove; letting go for a moment does not undo it, a long gap does */
                pp_hold += dt;
                if (bar >= lis) {            /* hearts come in while you hold the root, faster in the later levels */
                    pp_hacc += dt * (pp_lvl + 1u);
                    while (pp_hacc >= 800u) {
                        pp_hacc -= 800u;
                        pp_hearts++;
                    }
                }
            } else if (now - pp_ok_t >= 450u) {
                pp_hold = pp_hold > 2u * dt ? pp_hold - 2u * dt : 0u;
            }
            pp_groove = (uint8_t)(pp_hold <= 3000u ? 0u : pp_hold >= 4500u ? 255u : (pp_hold - 3000u) * 255u / 1500u);
            pp_listen = (uint8_t)(bar < lis);
            pp_held = (uint8_t)(!pp_listen && kind == 1);
            if (pp_listen) {                 /* hear the pattern twice first: no score, no judging, play along if you like */
                look_glow = 0u;
                look_face = 1u;
            } else {
                int32_t gr = (now < pp_grace_end && kind != 1) || (kind == 0 && now - pp_ok_t < 450u);   /* just after a change, or a short gap: no punishing */
                pp_resc_step(bar, kind, dt);
                rate = kind == 1 ? (pp_resc ? 4 : 9) : gr ? 0 : kind == 2 ? -3 : kind == 0 ? -5 : -10;
                pp_score += rate * (int32_t)dt;
                pp_score = clamp(pp_score, 0, 100000);
                if (!pp_resc && !pp_resc_soon)
                    pc_help(now, cix, kind, (uint32_t)gr, dt);   /* (while the root is lit, the light is the help) */
                look_glow = kind == 1 ? 1u : gr ? 0u : kind == 2 ? 2u : kind == 3 ? 3u : 0u;
                look_face = now < pc_exc_t ? 4u : pp_gon ? 3u : pp_score >= 70000 ? 3u : pp_score < 30000 ? 5u : 0u;
                if (pp_gon && !pc_gprev && !pc_cool)
                    pc_say(0u, SH_BASS);       /* the groove has just started: she notices it is you */
                pc_gprev = (uint8_t)pp_gon;
            }
            if (kind == 1u)
                pp_ok_t = now;
        }
    } else if (pp_ph == PP_AD) {
        voice_note = -1;
        if (pp_ad_pf) {                      /* the Premium card: not skippable either */
            if (now - pp_ad_pt >= PP_AD_PREM_MS) {
                pp_ad_pf = 0u;
                if (pp_ad_next) {
                    pp_ph = PP_END;
                    pp_t0 = now;
                } else {
                    pp_found_begin(now);
                }
            }
        } else {
            if (now - pp_ad_bt < PP_AD_BRK_MS)
                pp_ad_t0 = now;              /* the notice is up: the ad itself has not started */
            pp_ad_el = now - pp_ad_t0;
            if (now - pp_ad_bt >= PP_AD_BRK_MS)
                pp_ad_snd(pp_ad_el, pp_ad_k);
            if (now - pp_ad_bt >= PP_AD_BRK_MS && (pp_ad_el >= PP_AD_MS || (pp_ad_el >= 2000u && (new_btn & (1u << B_PLAY))))) {
                pp_ad_hush();
                pp_ad_pf = 1u;
                pp_ad_pt = now;
            }
        }
    } else if (pp_ph == PP_END) {
        if (new_btn & (1u << B_PLAY)) {
            uint8_t moved = (uint8_t)(pp_pass && pp_lvl + 1u < PP_NLVL);
            if (moved)
                pp_lvl++;
            if (moved)                       /* on to the next level: an ad interrupts first */
                pp_ad_begin(now, pp_ad_pick(), 0u);
            else
                pp_found_begin(now);
        }
    }
    pp_lit = (pp_cur >= 0 && look_glow == 1u && (pp_ph == PP_CHECK || pp_ph == PP_PLAY)) ? 1u << (uint32_t)pp_cur : 0u;
    if (pp_ph == PP_CHECK && !pp_intro)      /* the sound check: the lowest C is lit the whole time, so it is plain which note to play, and that any C will do (the check hears the note, not the octave) */
        pp_lit |= 1u << (12u - (uint32_t)KEY_NOTE0 % 12u) % 12u;
    if (pp_ph == PP_PLAY && pp_resc && pp_tbar < 2u * PP_CYC[pp_lvl] + PP_NB) {   /* the rescue: this chord's root, in every octave the keys have */
        uint32_t k, rt = (uint32_t)((int32_t)PP_CH[pp_chord_for(pp_lvl, pp_tbar)][0] + pp_keysemi + 24) % 12u;
        for (k = 0; k < NKEYS; k++)
            if ((KEY_NOTE0 + k) % 12u == rt)
                pp_lit |= 1u << k;
    }
    ui.redraw = 1;
}
static uint32_t pp_count(void)               /* 4, 3, 2, 1 on the four beats of the last listening bar (your cue to join in); 0 at any other time */
{
    uint32_t b;
    if (pp_ph != PP_PLAY || !pp_listen || pp_bar != 2u * PP_CYC[pp_lvl] - 1u)
        return 0u;
    b = (pp_ms() - pp_bar_t) / (2u * pp_beat_per);
    return b < 4u ? 4u - b : 1u;
}
static uint32_t pp_pz_t0, pp_pz_cin, pp_pz_n, pp_pz_clicks;   /* when the pause began (real ms); when the count-in began; the count-in's clicks so far, and in all (the tests count them) */
static int32_t pp_pz_key;                    /* the key the band was in when it stopped (stopping the band puts it back in C) */
static float pp_pz_mul;
static uint32_t pp_pz_n_total;               /* pauses so far (the tests count them) */
static uint32_t pp_pz_bar;                   /* the bar the beat was in when the pause began (a test checks it is the same after) */
static void pp_pause_draw(void)              /* the stream has buffered: a box in the middle with the word BUFFERING and a wheel that goes round; on the way back, the count in its place */
{
    int32_t k, lead = (int32_t)((plat_ms() / 90u) & 7u);
    const char *t = pp_pz == 1u ? "BUFFERING" : "BACK IN";
    mrect(24, 74, 192, 98, EO_RGB(125, 82, 200));
    mrect(26, 76, 188, 94, EO_RGB(24, 14, 38));
    mtext(120 - text_w(&FONT_L, t) / 2, 82, &FONT_L, t, C_WHITE);
    if (pp_pz == 1u) {
        for (k = 0; k < 8; k++) {            /* eight dots in a ring: the one in front is bright, the ones behind it fade */
            int32_t back = (lead - k + 8) & 7;
            float a = (float)k * 0.785398f;
            mdisc(120 + (int32_t)(15.0f * fm_sinf(a)), 130 - (int32_t)(15.0f * fm_sinf(a + 1.570796f)), 3, mv_scale(EO_RGB(249, 57, 177), (uint32_t)(8 - back)));
        }
        mtext(120 - text_w(&FONT_S, "PLAY TO RESUME") / 2, 154, &FONT_S, "PLAY TO RESUME", EO_RGB(176, 166, 205));
    } else {
        uint32_t beat = 2u * pp_beat_per, n = (plat_ms() - pp_pz_cin) / beat;
        char b[2];
        b[0] = (char)('0' + (n < 4u ? 4u - n : 1u));
        b[1] = 0;
        mtext(120 - text_w(&FONT_L, b) / 2, 118, &FONT_L, b, EO_RGB(249, 57, 177));
    }
}
static void pp_run(uint32_t real, uint32_t new_keys, uint32_t keys, uint32_t new_btn)   /* every frame of Pitch Please: PLAY in a round pauses the stream (everything stands still, the band stops); PLAY again counts four and the band comes back on the first beat of the bar it stopped in. HOME still leaves. */
{
    uint32_t j;
    if (!pp_pz) {
        if (pp_on && (new_btn & (1u << B_PLAY)) && !(new_btn & (1u << B_HOME)) && pp_ph == PP_PLAY && !pp_pre) {
            pp_pz = 1u;
            pp_pz_t0 = real;
            pp_pz_n_total++;
            pp_pz_bar = pp_tbar;
            pp_pz_key = pp_keysemi;
            pp_pz_mul = eo_keymul;
            pp_beat_on = 0;                  /* the band stops the way it does at an ad: every player lets go, and the bar it is in is kept */
            pp_held = 0;
            pp_chord(9u);
            for (j = 0; j < CHORD_VOICES; j++)
                eo_chord_note[j] = -1;
            pp_cur = -1;
            pp_lit = 0u;
            voice_note = -1;
            ui.redraw = 1;
            return;
        }
        pp_frame(real - pp_poff, new_keys, keys, new_btn);
        return;
    }
    if (new_btn & (1u << B_HOME)) {
        pp_exit();
        sel_enter();
        return;
    }
    pp_cur = -1;                             /* paused: the keys do nothing */
    pp_lit = 0u;
    voice_note = -1;
    ui.redraw = 1;
    if (pp_pz == 1u) {
        if (new_btn & (1u << B_PLAY)) {
            pp_pz = 2u;
            pp_pz_cin = real;
            pp_pz_n = 0u;
        }
    } else {
        uint32_t beat = 2u * pp_beat_per, el = real - pp_pz_cin;
        if (pp_pz_n < 4u && el >= pp_pz_n * beat) {   /* a click on each of the four beats: a brush and a snare (the brush alone is too quiet to count to), the last one harder */
            eo_brush_vel = pp_pz_n == 0u ? 0.95f : 0.65f;
            eo_brush_trig++;
            eo_snare_vel = pp_pz_n == 3u ? 1.0f : 0.8f;
            eo_snare_trig++;
            pp_pz_n++;
            pp_pz_clicks++;
        }
        if (el >= 4u * beat) {               /* back: the stream's clock carries on from the moment it stopped, and the bar starts again */
            uint32_t v;
            pp_poff += real - pp_pz_t0;
            v = real - pp_poff;
            pp_last = v;
            pp_bar_t = v;
            pp_grace_end = v + PP_GRACE;     /* no punishing for the first moments back */
            pp_ok_t = v;
            pp_keysemi = pp_pz_key;
            eo_keymul = pp_pz_mul;
            pp_pz = 0u;
            pp_rew = 1;
            pp_beat_on = 1;
        }
    }
}
static int32_t look_chat_x(int32_t y, const char *who, uint16_t sq, uint16_t nc, const char *msg, int32_t gap, int32_t draw);
static int32_t look_wrap(int32_t x, int32_t y, int32_t wpx, const char *msg, uint16_t col, int32_t draw);
static int32_t pp_sys_x(int32_t y, uint32_t w, const char *msg, int32_t draw)   /* a system line (the bot, a kick): no name, a dim band with a coloured stripe, small grey-lilac text. It reads as the room talking, not a person */
{
    int32_t e = look_wrap(10, y + 3, 90, msg, EO_RGB(176, 166, 205), 0);
    if (draw) {
        mrect(3, y, 100, e - y, EO_RGB(38, 30, 60));
        mrect(3, y, 3, e - y, PC_WHO[w].sq);
        (void)look_wrap(10, y + 3, 90, msg, EO_RGB(176, 166, 205), 1);
    }
    return e - y + 6;
}
static void pp_panel(void)                   /* the left panel: only the chat. No score, no meter, no instructions: she and the chat say it all */
{
    char b[4];
    int32_t y = 210, i;
    uint32_t cd = pp_ph == PP_PLAY ? pp_count() : 0u;
    if (pp_ph == PP_END) {                   /* the end of a level: LEVEL UP or TRY AGAIN, and what she says in a text box, beside her */
        uint16_t hc = pp_pass ? EO_RGB(61, 220, 107) : EO_RGB(255, 59, 74);
        mtext(8, 46, &FONT_M, pp_pass ? (pp_lvl + 1u >= PP_NLVL ? "#1!!!" : "LEVEL UP") : "NOT YET", pp_pass && pp_lvl + 1u >= PP_NLVL ? EO_RGB(255, 210, 63) : hc);
        mrect(3, 74, 101, 134, EO_RGB(125, 82, 200));
        mrect(4, 75, 99, 132, EO_RGB(36, 20, 52));
        if (!(((pp_ms() - pp_t0) / 4500u) & 1u))
            (void)look_chat_x(80, PC_WHO[0].nm, PC_WHO[0].sq, PC_WHO[0].nc, pp_pass ? CARD_P[pp_lvl] : CARD_F[pp_lvl], 0, 1);
        else {   /* the stream recap, on the card's second page: what the stream was, in numbers (the viewers, the hearts, and what the mod had to do) */
            uint32_t v[3], k, n;
            static const char *const LB[3] = {"PEAK VIEWERS", "HEARTS", "MOD ACTIONS"};
            v[0] = pp_vpeak;
            v[1] = pp_hearts > pc_h0 ? pp_hearts - pc_h0 : 0u;
            v[2] = (uint32_t)pc_tout + pc_kicked;
            mtext(10, 78, &FONT_S, "STREAM RECAP", EO_RGB(176, 138, 230));
            mrect(8, 95, 91, 1, EO_RGB(125, 82, 200));
            for (k = 0; k < 3u; k++) {
                char t[8];
                uint32_t x = v[k], d[4], c = 0;
                n = 0;
                if (x >= 1000u)
                    x /= 1000u;
                do {
                    d[c++] = x % 10u;
                    x /= 10u;
                } while (x && c < 4u);
                while (c)
                    t[n++] = (char)('0' + d[--c]);
                if (v[k] >= 1000u)
                    t[n++] = 'K';
                t[n] = 0;
                mtext(10, 99 + (int32_t)k * 37, &FONT_S, LB[k], EO_RGB(214, 166, 255));
                mtext(10, 114 + (int32_t)k * 37, &FONT_M, t, C_WHITE);
            }
        }
        return;
    }
    if (cd) {                                /* the one thing said in words: join in (it replaces the chat for a bar) */
        b[0] = (char)('0' + cd); b[1] = 0;
        mtext(40, 78, &FONT_M, b, C_WHITE);
        mtext(8, 140, &FONT_S, "JOIN THE", EO_RGB(249, 57, 177));
        mtext(8, 158, &FONT_S, "STREAM NOW", EO_RGB(249, 57, 177));
        return;
    }
    for (i = (int32_t)pc_cnt - 1; i >= 0; i--) {         /* newest at the bottom; older ones scroll up and off */
        uint32_t w = pc_who[i];
        int32_t h = (w == PC_SYS || w == PC_KICKLN) ? pp_sys_x(0, w, pc_txt[i], 0) : look_chat_x(0, PC_WHO[w].nm, PC_WHO[w].sq, PC_WHO[w].nc, pc_txt[i], 6, 0);
        if (y - h < 44)
            break;
        y -= h;
        if (w == PC_SYS || w == PC_KICKLN)
            (void)pp_sys_x(y, w, pc_txt[i], 1);
        else {
            (void)look_chat_x(y, PC_WHO[w].nm, PC_WHO[w].sq, PC_WHO[w].nc, pc_txt[i], 6, 1);
            if (w == PC_MOD) {                           /* the mod's badge: a white diamond on her green square */
                mrect(7, y + 5, 2, 6, C_WHITE);
                mrect(5, y + 7, 6, 2, C_WHITE);
            }
        }
    }
    if (pp_ph == PP_CHECK && !pp_intro && pp_pro_step == 0u && pp_pro_beat < 6u) {   /* the sound check's count in: 4 3 2 1, then GO! on her first note, big, on a plate over the top of the chat */
        uint16_t cc = pp_pro_beat < 4u ? C_WHITE : EO_RGB(61, 220, 107);
        if (pp_pro_beat < 4u) {
            b[0] = (char)('4' - pp_pro_beat); b[1] = 0;
        } else {
            b[0] = 'G'; b[1] = 'O'; b[2] = '!'; b[3] = 0;
        }
        mrect(4, 46, 98, 52, EO_RGB(36, 20, 52));
        mrect(4, 46, 98, 2, cc);
        mrect(4, 96, 98, 2, cc);
        mtext(53 - text_w(&FONT_L, b) / 2, 50, &FONT_L, b, cc);
    }
}
static void look_icon(int32_t x, int32_t y, const uint8_t *m, uint16_t c)       /* 7 x 7, one bit a pixel (bit 6 = left), drawn at 2x */
{
    int32_t r, b;
    for (r = 0; r < 7; r++)
        for (b = 0; b < 7; b++)
            if (m[r] & (0x40u >> b))
                mrect(x + 2 * b, y + 2 * r, 2, 2, c);
}
static int32_t look_wrap(int32_t x, int32_t y, int32_t wpx, const char *msg, uint16_t col, int32_t draw)   /* wrapped text at spaces; -> the y after the last line (draw 0: only measure) */
{
    char line[40];
    uint32_t n = 0, i = 0, last = 0;
    while (msg[i]) {
        uint32_t j = i, k;
        n = 0;
        last = 0;
        while (msg[j] && n < 38u) {
            line[n++] = msg[j];
            line[n] = 0;
            if (text_w(&FONT_S, line) > wpx) {
                n--;
                break;
            }
            if (msg[j] == ' ')
                last = n;
            j++;
        }
        if (msg[j] && last)
            n = last;
        line[n] = 0;
        for (k = 0; k < n && line[n - 1 - k] == ' '; k++)
            line[n - 1 - k] = 0;
        if (draw)
            mtext(x, y, &FONT_S, line, col);
        y += 19;
        i += n;
        while (msg[i] == ' ')
            i++;
    }
    return y;
}
static int32_t look_chat_x(int32_t y, const char *who, uint16_t sq, uint16_t nc, const char *msg, int32_t gap, int32_t draw)   /* one chat message; -> the y after it */
{
    if (draw) {
        mrect(4, y + 4, 8, 8, sq);
        mtext(16, y, &FONT_S, who, nc);
    }
    return look_wrap(6, y + 21, 96, msg, EO_RGB(243, 239, 237), draw) + gap;
}
static int32_t look_chat(int32_t y, const char *who, uint16_t sq, uint16_t nc, const char *msg)
{
    return look_chat_x(y, who, sq, nc, msg, 13, 1);
}
static const uint32_t LOOK_V[5] = {87u, 412u, 999u, 12400u, 99000u}, LOOK_H[5] = {412u, 999u, 9999u, 99000u, 87u};   /* placeholders: the real counts come from the game */
static void look_num(char *o, uint32_t n)        /* a count that always fits: 87, 999, 9K, 12K, 99K */
{
    uint32_t i = 0, d[5], c = 0, k = n >= 1000u;
    if (k) {
        n /= 1000u;
        if (n > 99u)
            n = 99u;
    }
    do {
        d[c++] = n % 10u;
        n /= 10u;
    } while (n);
    while (c)
        o[i++] = (char)('0' + d[--c]);
    if (k)
        o[i++] = 'K';
    o[i] = 0;
}
static void look_lit(int32_t cx, int32_t cy, int32_t R, int32_t pct, uint16_t g, int32_t ox, int32_t oy, int32_t num, int32_t den)   /* a light at (cx, cy) shining on what is under it: every pixel of her body within R is lit with g, more the closer it is (pct = strength at the light); the wall and anything outside her are left alone */
{
    int32_t gr = (g >> 11) << 3, gg = ((g >> 5) & 63) << 2, gb = (g & 31) << 3, y, x;
    for (y = cy - R; y <= cy + R; y++) {
        int32_t yy = y - mv_oy;
        if (yy < 0 || yy >= mv_h)
            continue;
        for (x = cx - R; x <= cx + R; x++) {
            int32_t rx = spr_rx_of(x, y), ry = y - spr_ry, lx = spr_rx + (rx * spr_rc + ry * spr_rs) / 256 - ox, ly = spr_ry + (ry * spr_rc - rx * spr_rs) / 256 - oy;
            int32_t d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy), c, cr, cg, cb, w;
            if (d2 >= R * R || lx < 0 || ly < 0 || lx >= EO_LOOK_BODY_W * num / den || ly >= EO_LOOK_BODY_H * num / den)
                continue;
            c = look_px_body(EO_LOOK_BODY, lx * den / num, ly * den / num);
            if (c < 0)
                continue;
            cr = (c >> 11) << 3;
            cg = ((c >> 5) & 63) << 2;
            cb = (c & 31) << 3;
            if (cr + cg + cb < 80)                 /* the black outline stays black */
                continue;
            w = pct * (R * R - d2) / (R * R);     /* percent, strongest at the light */
            w = w * w / pct;
            {   /* light over what is there: pale pixels take the colour, dark ones (outline, display) are lit by it */
                int32_t mr = (cr * (100 - w) + gr * w) / 100, mg = (cg * (100 - w) + gg * w) / 100, mb = (cb * (100 - w) + gb * w) / 100;
                int32_t ar = cr + gr * w * 7 / 1000, ag = cg + gg * w * 7 / 1000, ab = cb + gb * w * 7 / 1000;
                mr = mr > ar ? mr : ar;
                mg = mg > ag ? mg : ag;
                mb = mb > ab ? mb : ab;
                cv_rect(x, yy, 1, 1, EO_RGB(mr > 255 ? 255 : mr, mg > 255 ? 255 : mg, mb > 255 ? 255 : mb));
            }
        }
    }
}
static void mell(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)   /* a filled ellipse */
{
    int32_t dy;
    for (dy = -ry; dy <= ry; dy++) {
        int32_t y = cy + dy - mv_oy, dx;
        if (y < 0 || y >= mv_h)
            continue;
        dx = (int32_t)fm_sqrtf((float)(rx * rx) * (1.0f - (float)(dy * dy) / (float)(ry * ry)));
        cv_rect(cx - dx, y, 2 * dx + 1, 1, c);
    }
}
static void pp_ad_text(int32_t y, const felucca_font_t *f, const char *s, uint16_t c, uint16_t sh)   /* centred, with a hard drop shadow */
{
    int32_t x = (240 - text_w(f, s)) / 2;
    mtext(x + 2, y + 2, f, s, sh);
    mtext(x, y, f, s, c);
}
static void pp_ad_tag(uint32_t el)          /* the "ad" tag, and how long until you can skip it */
{
    const uint16_t DARK = EO_RGB(25, 10, 15);
    char b[10];
    mrect(4, 74, 30, 18, DARK);
    mtext(9, 75, &FONT_S, "AD", C_WHITE);
    if (el < 2000u) {
        b[0] = 'S'; b[1] = 'K'; b[2] = 'I'; b[3] = 'P'; b[4] = ' '; b[5] = 'I'; b[6] = 'N'; b[7] = ' ';
        b[8] = (char)('1' + (2000u - el) / 1000u); b[9] = 0;
        mrect(140, 74, 96, 18, DARK);
        mtext(146, 75, &FONT_S, b, EO_RGB(185, 176, 255));
    } else {
        mrect(124, 74, 112, 18, DARK);
        mtext(130, 75, &FONT_S, "PLAY: SKIP AD", C_WHITE);
    }
}
static void pp_ad_cta(int32_t k)             /* the second card of an ad: a call to action */
{
    static const char *const T1[2] = {"6-WEEK", "FINISH"}, *const T2[2] = {"PROGRAM", "THAT SONG"}, *const L1[2] = {"SIGN UP AND ONCE", "THE AI WILL DO IT"}, *const L2[2] = {"AND FOR ALL", "FOR YOU"}, *const L3[2] = {"FINISH THAT SONG", "(WE WROTE 0% OF IT)"}, *const BTN[2] = {"SIGN UP NOW", "TRY IT FREE"}, *const FINE[2] = {"NO REFUNDS. THE SONG WAS FINE.", "TERMS APPLY. SO DO WE."};
    const uint16_t DARK = EO_RGB(25, 10, 15), RED = EO_RGB(230, 30, 60);
    int32_t i;
    for (i = 0; i < 12; i++)
        mrect(i * 20, 0, 20, 240, (i & 1) ? EO_RGB(40, 24, 120) : EO_RGB(55, 34, 150));
    mrect(0, 0, 240, 66, DARK);
    pp_ad_text(2, &FONT_L, T1[k], EO_RGB(255, 230, 0), RED);
    pp_ad_text(32, &FONT_L, T2[k], C_WHITE, RED);
    mrect(0, 66, 240, 3, RED);
    mctext(104, &FONT_M, L1[k], C_WHITE);
    mctext(130, &FONT_M, L2[k], C_WHITE);
    mctext(160, &FONT_M, L3[k], EO_RGB(255, 230, 0));
    mrect(40, 190, 160, 30, DARK);           /* the button */
    mrect(43, 193, 154, 24, EO_RGB(61, 220, 107));
    mctext(194, &FONT_M, BTN[k], DARK);
    mrect(0, 222, 240, 18, RED);
    mctext(223, &FONT_S, FINE[k], C_WHITE);
}
static void pp_adx_draw(uint32_t n, uint32_t el);
static void pp_ad_draw(void)                 /* a fake ad on Pitch Live: a satire of a loud video thumbnail. A made-up face, mouth wide open, one finger pointing up at the headline; all drawn in code */
{
    static const char *const H1[2] = {"5 PIECES", "NOW"}, *const H2[2] = {"OF GEAR", "WITH AI"}, *const BAND[2] = {"THAT CHANGED MY LIFE", "(IT DID NOT NEED IT)"};
    const uint16_t SKIN = EO_RGB(255, 205, 160), DARK = EO_RGB(25, 10, 15), WHITE = C_WHITE;
    int32_t k = pp_ad_k & 1u, i;
    uint32_t el = pp_ad_el;
    if (pp_ad_k >= 2u) {
        pp_adx_draw((uint32_t)pp_ad_k - 2u, el);
        return;
    }
    if (el >= PP_AD_CARD_MS) {                /* the second card */
        pp_ad_cta(k);
        pp_ad_tag(el);
        return;
    }
    for (i = 0; i < 12; i++)                 /* a loud background */
        mrect(i * 20, 0, 20, 240, (i & 1) ? EO_RGB(255, 214, 10) : EO_RGB(255, 140, 0));
    mell(150, 262, 96, 48, DARK);            /* shoulders */
    mell(150, 262, 92, 44, k ? EO_RGB(150, 60, 220) : EO_RGB(30, 110, 230));
    mell(140, 118, 68, 44, DARK);            /* hair, outlined */
    mell(140, 118, 64, 40, EO_RGB(70, 40, 20));
    mell(140, 176, 68, 72, DARK);            /* the face, outlined */
    mell(76, 176, 12, 17, DARK);
    mell(204, 176, 12, 17, DARK);
    mell(76, 176, 9, 14, SKIN);
    mell(204, 176, 9, 14, SKIN);
    mell(140, 176, 64, 68, SKIN);
    mell(140, 124, 64, 24, EO_RGB(70, 40, 20));   /* the hairline */
    mell(140, 142, 60, 14, SKIN);
    mell(114, 146, 15, 19, DARK);            /* huge round eyes, looking up at the headline */
    mell(166, 146, 15, 19, DARK);
    mell(114, 146, 13, 17, WHITE);
    mell(166, 146, 13, 17, WHITE);
    mdisc(114, 140, 6, DARK);
    mdisc(166, 140, 6, DARK);
    mrect(96, 118, 36, 8, DARK);             /* eyebrows, as high as they go */
    mrect(148, 118, 36, 8, DARK);
    mrect(136, 158, 8, 18, EO_RGB(230, 160, 120));   /* nose */
    mell(140, 206, 31, 27, DARK);            /* the mouth, wide open */
    mell(140, 207, 28, 24, EO_RGB(90, 15, 30));
    mell(140, 222, 18, 9, EO_RGB(235, 80, 100));     /* tongue */
    mrect(116, 185, 48, 10, WHITE);          /* teeth */
    mrect(160, 185, 1, 10, DARK);
    mrect(139, 185, 2, 10, DARK);
    mrect(119, 185, 1, 10, DARK);
    mdisc(46, 206, 26, DARK);                /* the hand: a fist, a thumb and one finger straight up */
    mrect(34, 96, 24, 112, DARK);
    mdisc(46, 96, 12, DARK);
    mdisc(46, 206, 23, SKIN);
    mrect(37, 96, 18, 112, SKIN);
    mdisc(46, 97, 9, SKIN);
    mrect(41, 90, 10, 7, EO_RGB(255, 175, 175));     /* the nail */
    mdisc(70, 200, 10, DARK);
    mdisc(70, 200, 8, SKIN);
    mrect(0, 0, 240, 66, DARK);              /* the headline */
    pp_ad_text(2, &FONT_L, H1[k], EO_RGB(255, 230, 0), EO_RGB(230, 30, 60));
    pp_ad_text(32, &FONT_L, H2[k], WHITE, EO_RGB(230, 30, 60));
    mrect(0, 66, 240, 3, EO_RGB(230, 30, 60));
    mrect(0, 222, 240, 18, EO_RGB(230, 30, 60));
    mctext(223, &FONT_S, BAND[k], WHITE);
    pp_ad_tag(el);
}
static uint32_t pp_fx_mode(void)             /* her body's mode-7 effect: 1 she grooves with the music (you are doing really well), 2 she trembles (really badly), 0 none */
{
    if (!pp_on || pp_ph != PP_PLAY || pp_listen)
        return 0u;
    return look_face == 3u ? 1u : look_face == 5u ? 2u : 0u;
}
static void spr_warp_build(uint32_t now, uint32_t mode, int32_t cy)   /* fill the row tables for this frame */
{
    int32_t y;
    float ph, amp;
    spr_warp_on = (uint8_t)(mode != 0u);
    if (!mode)
        return;
    if (mode == 1u) {                        /* grooving: she dances. Her whole body leans one way then the other every two beats, the head going further than the feet (the shear), and she is a touch wider when she lands; the bounce itself is in pp_fx_bob */
        uint32_t beat = 2u * pp_beat_per, t2 = (now - pp_bar_t) % (2u * beat), t = t2 % beat;
        float lean = 4.0f + (float)(pp_score - 70000) / 10000.0f, sw = fm_sinf(6.2832f * (float)t2 / (float)(2u * beat)), land = 1.0f - (float)t / (float)beat;
        if (lean > 8.0f)
            lean = 8.0f;
        for (y = 0; y < 240; y++) {
            float up = (float)(240 - y) / 150.0f;
            if (up > 1.2f)
                up = 1.2f;
            if (up < 0.0f)
                up = 0.0f;
            spr_wsh[y] = (int16_t)(lean * sw * up * up);
            spr_wsc[y] = (int16_t)(256.0f + 7.0f * land * land);
        }
    } else {                                 /* trembling: a shiver. The whole body shakes together by a pixel or two, in short bursts with a rest between, and hunches in a little while it does */
        float tm = (float)(now % 100000u), env = 0.5f + 0.5f * fm_sinf(tm * 0.0042f), sh;
        amp = 1.2f + (float)(30000 - pp_score) / 20000.0f;
        if (amp > 2.2f)
            amp = 2.2f;
        env = env * env;
        sh = amp * env * (fm_sinf(tm * 0.055f) > 0.0f ? 1.0f : -1.0f);
        for (y = 0; y < 240; y++) {
            spr_wsh[y] = (int16_t)sh;
            spr_wsc[y] = (int16_t)(256.0f - 7.0f * env);
        }
    }
}
static int32_t pp_fx_bob(uint32_t now)       /* how many pixels she is lifted when she dances: she bounces on every beat, down on the beat, up between */
{
    uint32_t beat = 2u * pp_beat_per, t = (now - pp_bar_t) % beat;
    float x = (float)t / (float)beat, b = fm_sinf(3.1416f * x);
    if (pp_fx_mode() != 1u)
        return 0;
    return (int32_t)(5.0f * b * b);
}
static void pp_logo(int32_t x, int32_t y, int32_t sc)   /* the Pitch logo: a chat bubble with a tail, and a chunky P whose hole is a pink dot, at sc times the header's size */
{
    static const uint8_t P6[7] = {0x3E, 0x33, 0x33, 0x3E, 0x30, 0x30, 0x30};
    const uint16_t PUR = EO_RGB(174, 51, 251);
    int32_t r, b;
    mrect(x + 6 * sc, y + 3 * sc, 26 * sc, 1 * sc, PUR);
    mrect(x + 4 * sc, y + 5 * sc, 30 * sc, 22 * sc, PUR);
    mrect(x + 5 * sc, y + 4 * sc, 28 * sc, 24 * sc, PUR);
    mrect(x + 7 * sc, y + 28 * sc, 12 * sc, 2 * sc, PUR);
    mrect(x + 7 * sc, y + 30 * sc, 7 * sc, 2 * sc, PUR);
    mrect(x + 7 * sc, y + 32 * sc, 3 * sc, 2 * sc, PUR);
    for (r = 0; r < 7; r++)
        for (b = 0; b < 6; b++)
            if (P6[r] & (0x20u >> b))
                mrect(x + (8 + 3 * b) * sc, y + (5 + 3 * r) * sc, 3 * sc, 3 * sc, C_WHITE);
    mrect(x + 14 * sc, y + 8 * sc, 6 * sc, 6 * sc, EO_RGB(250, 50, 99));
}
static void pp_rd(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* a round disc without the stub at its top and bottom */
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t dx = (int32_t)fm_sqrtf((float)(r * r + r - dy * dy));
        mrect(cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}
static void pp_cham(int32_t x, int32_t y, int32_t w, int32_t h, int32_t k, uint32_t f, uint16_t c)   /* a rectangle with 45-degree corners cut off (f: 1 top left, 2 top right, 4 bottom left, 8 bottom right) */
{
    int32_t r;
    for (r = 0; r < h; r++) {
        int32_t li = 0, ri = 0;
        if (r < k) {
            if (f & 1u)
                li = k - r;
            if (f & 2u)
                ri = k - r;
        }
        if (r >= h - k) {
            if (f & 4u)
                li = r - (h - k) + 1;
            if (f & 8u)
                ri = r - (h - k) + 1;
        }
        if (w - li - ri > 0)
            mrect(x + li, y + r, w - li - ri, 1, c);
    }
}
#define PL_TL 1u
#define PL_TR 2u
#define PL_BL 4u
#define PL_BR 8u
typedef struct { int8_t l; int8_t x; int8_t y; uint8_t w, h, f; } pp_wop_t;
static int32_t pp_wsc = 256;                 /* pp_word's scale in 256ths (the opening zooms in on it) */
#define PW(v) ((int32_t)(v) * pp_wsc / 256)
static void pp_word(int32_t x0, int32_t bl)   /* "Pitch" in the blocky Twitch style: fat white letters with cut corners on a dark plate that joins them, drawn from rectangles. A capital P, then i, t, c, h (the "tw" of the real word is gone) */
{
    static const int16_t LX[5] = {0, 45, 63, 95, 140};
    static const pp_wop_t OPS[] = {
        {0, 0, -54, 13, 54, PL_TL}, {0, 13, -54, 24, 13, 0}, {0, 27, -54, 13, 33, PL_TR | PL_BR}, {0, 13, -34, 14, 13, 0},   /* P: the stem, the bowl's top, its right side and its bottom */
        {1, 0, -54, 13, 13, 0}, {1, 0, -36, 13, 36, 0},                                                                       /* i: a square dot and a stem */
        {2, 0, -54, 13, 54, PL_TL | PL_BL}, {2, 13, -36, 14, 13, 0}, {2, 13, -13, 14, 13, PL_BR},                             /* t: a tall stem, a crossbar and a foot */
        {3, 0, -36, 13, 36, PL_TL | PL_BL}, {3, 13, -36, 27, 13, PL_TR}, {3, 13, -13, 27, 13, PL_BR},                          /* c: open on the right */
        {4, 0, -54, 13, 54, PL_TL}, {4, 13, -36, 23, 13, 0}, {4, 36, -36, 13, 36, PL_TR}};                                    /* h: a tall stem and an arch */
    const uint16_t PL = EO_RGB(54, 30, 100);
    const int32_t E = PW(3), N = (int32_t)(sizeof OPS / sizeof OPS[0]), K = PW(7) < 1 ? 1 : PW(7);
    int32_t i;
    for (i = 0; i < N; i++) {                          /* the plate: every piece, a little bigger, in dark purple */
        const pp_wop_t *o = &OPS[i];
        pp_cham(x0 + PW(LX[o->l] + o->x) - E, bl + PW(o->y) - E, PW(o->w) + 2 * E, PW(o->h) + 2 * E, K + E, o->f, PL);
    }
    mrect(x0 - E, bl - PW(4), PW(189) + 2 * E, PW(14), PL);       /* the plate runs under the whole word, with a ragged edge like the real one */
    for (i = 0; i < 8; i++)
        mrect(x0 + PW(6 + i * 24), bl + PW(10), PW(12), PW(4), PL);
    for (i = 0; i < N; i++) {                          /* the letters, white */
        const pp_wop_t *o = &OPS[i];
        pp_cham(x0 + PW(LX[o->l] + o->x), bl + PW(o->y), PW(o->w), PW(o->h), K, o->f, C_WHITE);
    }
}
static void pp_bubble(int32_t x, int32_t y)             /* the chat-box mark: a dark frame, white inside, and for its eyes two eighth notes tied by a beam */
{
    const uint16_t PL = EO_RGB(54, 30, 100);
    pp_cham(x, y, 46, 42, 10, PL_TL | PL_BR, PL);
    mrect(x + 8, y + 42, 10, 8, PL);
    pp_cham(x + 4, y + 4, 38, 26, 6, PL_BR, C_WHITE);
    mell(x + 14, y + 25, 4, 3, PL);
    mell(x + 31, y + 25, 4, 3, PL);
    mrect(x + 16, y + 9, 2, 16, PL);
    mrect(x + 33, y + 9, 2, 16, PL);
    mrect(x + 16, y + 8, 19, 4, PL);
}
static void pp_live_pill(int32_t cx, int32_t y)         /* a small red "LIVE" tag, its letters drawn from a 5 by 7 grid */
{
    static const uint8_t G[4][7] = {{0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},
                                    {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}};
    int32_t g, r, b, x = cx - 31;
    mrect(cx - 33, y, 66, 20, EO_RGB(235, 4, 4));
    mdisc(x + 4, y + 10, 3, C_WHITE);
    x += 13;
    for (g = 0; g < 4; g++) {
        for (r = 0; r < 7; r++)
            for (b = 0; b < 5; b++)
                if (G[g][r] & (0x10u >> b))
                    mrect(x + b * 2, y + 3 + r * 2, 2, 2, C_WHITE);
        x += 13;
    }
}
/* ---- the ad pool: five more fake ads from the creator economy. Each is two cards (the hook, then the offer) drawn from this table by a few reusable layouts; a new ad is a new row. ---- */
typedef struct { uint8_t art; const char *brand, *h1, *h2, *h3, *sub, *b1, *b2, *b3, *b4, *price, *price2, *tag, *foot; } pp_adx_t;
enum { ART_GEAR, ART_GURU, ART_KNOB, ART_GRID, ART_FUNNEL, ART_SEAL, ART_GRAPH, ART_VU, ART_METER, ART_STUDIO, ART_AI, ART_STAMP };
static const pp_adx_t PP_ADX[PP_ADX_N] = {
    {ART_GEAR, "GEAR TUBE", "DO YOU REALLY", "NEED THIS?", "", "A 38-minute review of a $29 cable.",
     "PROS: premium copper.", "PROS: excellent packaging.", "PROS: comes in black.", "CONS: doesn't come in white.", "9.8 / 10", "", "SUBSCRIBE FOR MORE OBJECTIVE REVIEWS.", "Affiliate links below. Obviously."},
    {ART_GURU, "THE EXPERT METHOD", "I'VE BEEN MAKING", "MUSIC FOR", "3 MONTHS.", "",
     "Sound like you know what you're talking about.", "The art of saying \"it depends.\"", "Advanced Gear Acquisition Syndrome.", "", "ONLY $799", "Everything i know, in 90 minutes.", "WHY SPEND YEARS DEVELOPING A SKILL WHEN YOU CAN MONETIZE IT IMMEDIATELY?", "Lifetime access. Updates need annual renewal."},
    {ART_KNOB, "NEW PLUGIN!", "SOUNDBETTERIZER", "MAKE YOUR MIX SOUND", "MORE BETTER.", "",
     "Professionalizer Engine.", "Loudness Confidence.", "Analog-ish Mode.", "Overprocessing Protection: not included.", "ONLY $199", "STACK 4 INSTANCES FOR PRO RESULTS", "STACK 4. TRUST THE PROCESS.", "Your mix may peak. Your confidence will not."},
    {ART_GRID, "PLUG-INFINITY", "YOU HAVE", "1,247 PLUGINS.", "", "Why aren't you making better music?",
     "400 compressors.", "89 vintage EQs.", "12,000 presets.", "One limiter you'll actually use.", "$39.99 / MONTH", "", "YOU NEED MORE PLUGINS.", "CANCEL ANYTIME. YOUR PROJECTS WILL NO LONGER OPEN."},
    {ART_FUNNEL, "GURUCEPTION ACADEMY", "HOW TO SELL A COURSE", "ABOUT SELLING A COURSE", "ABOUT SELLING A MUSIC COURSE.", "",
     "Module 1: find your niche.", "Module 2: become an authority.", "Module 3: teach others to be authorities.", "Modules 5-17: funnel optimization.", "$1,997", "12 x $199.99. Math is premium.", "STOP MAKING MUSIC. START TEACHING OTHERS TO SELL MUSIC COURSES.", "No musical experience. No teaching experience. No course content."},
    {ART_SEAL, "THEORY (TM)", "UNLOCK", "YOUR EARS.", "", "Professor Chordington, PhD (YouTube)",
     "Week 1: what is a note?", "Week 2: what is a different note?", "Weeks 3 to 14: premium content.", "Plus 3 months of our note-naming community.", "ONLY $499", "All 12 notes in just 14 weeks.", "YOU'RE NOT UNTALENTED. YOU'RE UNDER-MONETIZED.", "Certificate sold separately."},
    {ART_GRAPH, "BEDROOM>BILLBOARD", "MAKE $10,000/MONTH", "MAKING BEATS.", "", "Stop making music. Start making content about making music.",
     "The 7-step thumbnail formula.", "How to look busy in your DAW.", "The secret to getting sponsored.", "300 quotes from dead producers.", "$997 TODAY", "", "YOUR FIRST BEAT IS FREE. YOUR FIRST PAYMENT IS NOT.", "Results not typical. Thumbnails are."},
    {ART_VU, "ANALOG (TM)", "YOUR DIGITAL MUSIC", "SOUNDS COLD.", "WarmthBox Pro", "",
     "Vintage dust simulation.", "Authentic electrical instability.", "Randomized capacitor behavior.", "14 flavors of tape hiss.", "$299", "It emulates a machine that was designed to sound worse.", "WARMTH IS A LIFESTYLE.", "Sold separately from the plugin that makes it sound like a plugin."},
    {ART_METER, "PERFECT PITCH 30", "STOP GUESSING.", "START KNOWING.", "", "",
     "Identify every note instantly.", "9 proprietary exercises.", "4 proprietary colors.", "1 proprietary frequency.", "$349", "Absolute pitch not included.", "WHY LEARN MUSIC WHEN YOU CAN BUY THE ABILITY?", "Results may vary. Pitch may not."},
    {ART_STUDIO, "STUDIO LEVEL UP", "YOUR STUDIO IS", "HOLDING YOU BACK.", "", "",
     "Your monitors are too small.", "Your desk is too low.", "Your acoustic panels are the wrong shade of gray.", "It's time to invest in yourself.", "72 PAYMENTS", "Gear not included.", "MAKE YOUR ROOM LOOK LIKE YOU MAKE MUSIC.", "Financing available. Music not."},
    {ART_AI, "HUMANLESS MUSIC", "WHY PRACTICE WHEN", "AI CAN PRACTICE", "FOR YOU?", "",
     "100,000 pre-written prompts.", "The secret genre formula.", "Describing emotions to machines.", "Certificate of artificial skill.", "$599", "", "NO MUSICAL EXPERIENCE REQUIRED. NONE GAINED.", "Certified by the people who certified it."},
    {ART_STAMP, "A CREATOR", "\"THIS ISN'T", "SPONSORED.\"", "", "",
     "The interface is sponsored.", "The cables are sponsored.", "The chair is sponsored.", "This sentence is sponsored.", "CODE SPEAKER20", "20% off absolutely anything you don't need.", "THE WATER BOTTLE IS SPONSORED TOO.", "Link in bio. The bio is sponsored."}};
static const uint16_t PP_ADX_C[7][2] = {{EO_RGB(24, 60, 70), EO_RGB(255, 200, 60)}, {EO_RGB(12, 70, 46), EO_RGB(130, 255, 170)}, {EO_RGB(62, 38, 20), EO_RGB(255, 170, 60)}, {EO_RGB(16, 30, 76), EO_RGB(80, 220, 255)}, {EO_RGB(54, 54, 66), EO_RGB(255, 120, 80)}, {EO_RGB(10, 16, 32), EO_RGB(70, 240, 200)}, {EO_RGB(96, 22, 62), EO_RGB(255, 230, 100)}};
static const uint16_t PP_ADX_C0[5][2] = {{EO_RGB(190, 25, 35), EO_RGB(255, 214, 10)}, {EO_RGB(20, 40, 90), EO_RGB(240, 190, 40)}, {EO_RGB(28, 28, 36), EO_RGB(255, 190, 40)}, {EO_RGB(24, 20, 78), EO_RGB(90, 220, 255)}, {EO_RGB(66, 22, 98), EO_RGB(255, 215, 40)}};
static int32_t pp_wrap(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, const char *s, uint16_t c, int32_t lh, int32_t centre)   /* words onto lines of at most w pixels, drawn with the scene's offset; returns the y below the last line */
{
    char line[80];
    while (*s == ' ')
        s++;
    while (*s) {
        uint32_t len = 0;
        for (;;) {
            char cand[80];
            uint32_t m = 0, k;
            const char *e = s, *start = s;
            while (*e && *e != ' ')
                e++;
            for (k = 0; k < len; k++)
                cand[m++] = line[k];
            if (len)
                cand[m++] = ' ';
            for (; s < e && m < 78u; s++)
                cand[m++] = *s;
            cand[m] = 0;
            if (len && text_w(f, cand) > w) {
                s = start;
                break;
            }
            for (k = 0; k <= m; k++)
                line[k] = cand[k];
            len = m;
            while (*s == ' ')
                s++;
            if (!*s)
                break;
        }
        mtext(centre ? x + (w - text_w(f, line)) / 2 : x, y, f, line, c);
        y += lh;
    }
    return y;
}
static int32_t pp_adx_fit(int32_t y, const char *s, uint16_t c, uint16_t sh, int32_t lmax)   /* one centred line in the biggest font that fits (L, M, S); returns the y below it */
{
    const felucca_font_t *f = lmax && text_w(&FONT_L, s) <= 228 ? &FONT_L : text_w(&FONT_M, s) <= 228 ? &FONT_M : &FONT_S;
    pp_ad_text(y, f, s, c, sh);
    return y + (f == &FONT_L ? 30 : f == &FONT_M ? 22 : 17);
}
static void pp_adx_bar(const pp_adx_t *a, uint32_t el, uint32_t flash)   /* the top bar: who is paying, "sponsored" (or a flashing offer), and how long until you can skip */
{
    const uint16_t DARK = EO_RGB(25, 10, 15);
    char b[10];
    mrect(0, 0, 240, 18, DARK);
    mtext(4, 2, &FONT_S, a->brand, EO_RGB(185, 176, 255));
    if (el < 2000u) {
        b[0] = 's'; b[1] = 'k'; b[2] = 'i'; b[3] = 'p'; b[4] = ' '; b[5] = 'i'; b[6] = 'n'; b[7] = ' ';
        b[8] = (char)('1' + (2000u - el) / 1000u); b[9] = 0;
        mtext(236 - text_w(&FONT_S, b), 2, &FONT_S, b, EO_RGB(150, 140, 190));
    } else {
        const char *t = flash && ((el / 400u) & 1u) ? "ONLY 3 SEATS LEFT!" : "PLAY: SKIP AD";
        mtext(236 - text_w(&FONT_S, t), 2, &FONT_S, t, flash && ((el / 400u) & 1u) ? EO_RGB(255, 80, 80) : C_WHITE);
    }
}
static void pp_adx_art(const pp_adx_t *a, uint32_t el, uint16_t bg, uint16_t ac)   /* the hook card: the headline and a drawing, per layout */
{
    const uint16_t DARK = EO_RGB(25, 10, 15), SKIN = EO_RGB(255, 205, 160), RED = EO_RGB(230, 30, 60);
    int32_t y, i, j, cx, cy;
    uint32_t pulse = (el / 300u) & 1u;
    if (a->art == ART_GEAR) {
        y = pp_adx_fit(22, a->h1, ac, DARK, 1);
        y = pp_adx_fit(y, a->h2, C_WHITE, DARK, 1);
        pp_wrap(6, y + 2, 228, &FONT_S, a->sub, C_WHITE, 15, 1);
        pp_rd(62, 150, 38, DARK);            /* the cable: a fat loop with two plugs */
        pp_rd(62, 150, 26, bg);
        mrect(46, 184, 12, 18, DARK);
        mrect(66, 184, 12, 18, DARK);
        mrect(49, 200, 6, 6, ac);
        mrect(69, 200, 6, 6, ac);
        for (i = 0; i < 13; i++)             /* an arrow pointing at it */
            mrect(112 + i, 150 - i, 1, 2 * i + 1, ac);
        mrect(125, 145, 34, 10, ac);
        pp_rd(200, 128, 27, DARK);           /* a shocked face */
        pp_rd(200, 128, 25, SKIN);
        pp_rd(190, 120, 7, C_WHITE);
        pp_rd(210, 120, 7, C_WHITE);
        pp_rd(190, 121, 3, DARK);
        pp_rd(210, 121, 3, DARK);
        mrect(180, 106, 16, 4, DARK);
        mrect(206, 106, 16, 4, DARK);
        mell(200, 144, 7, 10, DARK);
        pp_rd(200, 190, 25 + (int32_t)pulse, ac);   /* the score badge */
        mctext(0, &FONT_S, "", bg);
        mtext(200 - text_w(&FONT_M, "9.8") / 2, 174, &FONT_M, "9.8", DARK);
        mtext(200 - text_w(&FONT_S, "/ 10") / 2, 194, &FONT_S, "/ 10", DARK);
        mrect(88, 206, 84, 16, DARK);        /* a small affiliate stamp */
        mtext(94, 207, &FONT_S, "AFFILIATE", RED);
    } else if (a->art == ART_GURU) {
        y = pp_adx_fit(22, a->h1, C_WHITE, DARK, 1);
        y = pp_adx_fit(y, a->h2, C_WHITE, DARK, 1);
        y = pp_adx_fit(y, a->h3, ac, DARK, 1);
        for (i = 0; i < 3; i++)              /* a serious silhouette with a halo */
            pp_rd(62, 150, 34 - i * 5, i & 1 ? bg : EO_RGB(60, 80, 150));
        pp_rd(62, 140, 15, DARK);
        mell(62, 186, 24, 20, DARK);
        mrect(108, 120, 124, 64, ac);        /* a gold certificate */
        mrect(111, 123, 118, 58, EO_RGB(255, 240, 190));
        mtext(170 - text_w(&FONT_S, "CERTIFIED EXPERT") / 2, 128, &FONT_S, "CERTIFIED EXPERT", DARK);
        mtext(170 - text_w(&FONT_S, "(3 months)") / 2, 150, &FONT_S, "(3 months)", RED);
        pp_rd(170, 172, 6 + (int32_t)pulse, RED);
        mrect(10, 198, 220, 20, RED);
        mctext(200, &FONT_S, "3 MONTHS EXPERIENCE", C_WHITE);
    } else if (a->art == ART_KNOB) {
        pp_adx_fit(22, a->h1, ac, DARK, 1);
        cx = 120;
        cy = 106;
        pp_rd(cx, cy, 40, ac);               /* one giant knob that turns past its maximum */
        pp_rd(cx, cy, 34, EO_RGB(60, 60, 74));
        for (j = 0; j < 9; j++) {
            float an = 2.4f + (float)j * 0.55f - 3.1416f;
            pp_rd(cx + (int32_t)(46.0f * fm_sinf(an + 1.5708f)), cy + (int32_t)(-46.0f * fm_sinf(an)), 2, EO_RGB(180, 180, 190));
        }
        {
            float an = 2.4f + (float)(el % 3000u) / 3000.0f * 5.2f - 3.1416f;
            for (i = 8; i < 32; i += 3)
                pp_rd(cx + (int32_t)((float)i * fm_sinf(an + 1.5708f)), cy + (int32_t)((float)(-i) * fm_sinf(an)), 3, C_WHITE);
        }
        for (i = 0; i < 4; i++) {            /* four plugin windows stacked up on the left */
            mrect(8 + i * 6, 84 + i * 8, 40, 30, DARK);
            mrect(10 + i * 6, 86 + i * 8, 36, 5, ac);
        }
        {
            char t[8];
            uint32_t pc = 100u + (el / 12u) % 301u;
            t[0] = (char)('0' + pc / 100u);
            t[1] = (char)('0' + pc / 10u % 10u);
            t[2] = (char)('0' + pc % 10u);
            t[3] = '%';
            t[4] = 0;
            mrect(172, 84, 62, 40, DARK);
            mtext(203 - text_w(&FONT_M, t) / 2, 86, &FONT_M, t, pc > 280u ? RED : ac);
            mtext(203 - text_w(&FONT_S, "BETTER") / 2, 106, &FONT_S, "BETTER", C_WHITE);
        }
        mrect(8, 154, 224, 10, DARK);        /* a meter in the red, labelled PRO */
        mrect(10, 156, 150, 6, EO_RGB(61, 220, 107));
        mrect(160, 156, 30, 6, ac);
        mrect(190, 156, 40, 6, RED);
        mtext(212 - text_w(&FONT_S, "PRO") / 2, 164, &FONT_S, "PRO", RED);
        pp_adx_fit(172, a->h2, C_WHITE, DARK, 0);
        pp_adx_fit(192, a->h3, ac, DARK, 1);
    } else if (a->art == ART_GRID) {
        y = pp_adx_fit(22, a->h1, C_WHITE, DARK, 1);
        y = pp_adx_fit(y, a->h2, ac, DARK, 1);
        pp_wrap(6, y + 2, 228, &FONT_S, a->sub, C_WHITE, 15, 1);
        for (j = 0; j < 5; j++)              /* a wall of plugin tiles */
            for (i = 0; i < 8; i++)
                mrect(6 + i * 29, 112 + j * 17, 26, 14, (uint16_t)(((i * 5 + j * 3) % 4u) == 0u ? EO_RGB(120, 70, 200) : ((i + j) & 1) ? EO_RGB(50, 50, 130) : EO_RGB(70, 60, 160)));
        mrect(20, 143, 200, 24, pulse ? RED : EO_RGB(190, 20, 50));
        mctext(147, &FONT_S, "NEW PLUGINS ADDED DAILY", C_WHITE);
        mrect(6, 200, 228, 14, DARK);        /* a loading bar that never quite gets there */
        {
            int32_t fw = (int32_t)(el / 20u);
            mrect(8, 202, fw > 220 ? 220 : fw, 10, ac);
        }
    } else if (a->art == ART_SEAL) {          /* a prestigious seal and twelve little notes */
        y = pp_adx_fit(22, a->h1, ac, DARK, 1);
        y = pp_adx_fit(y, a->h2, C_WHITE, DARK, 1);
        pp_wrap(6, y + 2, 228, &FONT_S, a->sub, C_WHITE, 15, 1);
        for (i = 0; i < 12; i++)
            pp_rd(20 + i * 18, 128, 7, (uint32_t)i == (el / 250u) % 12u ? ac : EO_RGB(250, 250, 250));
        mrect(8, 160, 104, 22, RED);
        mtext(14, 163, &FONT_S, "MASTERCLASS", C_WHITE);
        pp_rd(176, 178, 30, ac);
        pp_rd(176, 178, 25, DARK);
        pp_rd(176, 178, 22 + (int32_t)pulse, ac);
        mtext(176 - text_w(&FONT_M, "PhD") / 2, 166, &FONT_M, "PhD", DARK);
        mrect(116, 200, 120, 18, ac);
        mtext(176 - text_w(&FONT_S, "(YouTube)") / 2, 202, &FONT_S, "(YouTube)", DARK);
    } else if (a->art == ART_GRAPH) {         /* a graph that only goes up, and a laptop */
        y = pp_adx_fit(22, a->h1, ac, DARK, 1);
        y = pp_adx_fit(y, a->h2, C_WHITE, DARK, 1);
        pp_wrap(6, y + 2, 228, &FONT_S, a->sub, C_WHITE, 15, 1);
        mrect(18, 118, 4, 80, C_WHITE);
        mrect(18, 196, 130, 4, C_WHITE);
        for (i = 0; i < 6; i++) {
            int32_t hh = 14 + i * 12, g = (int32_t)(el / 90u) - i * 4;
            hh = g < 0 ? 0 : g > hh ? hh : g;
            mrect(28 + i * 20, 196 - hh, 14, hh, ac);
        }
        for (i = 0; i < 14; i++)
            mrect(26 + i * 9, 188 - i * 4, 6, 3, RED);
        mrect(160, 150, 70, 46, DARK);        /* the laptop */
        mrect(163, 153, 64, 38, EO_RGB(60, 90, 140));
        mrect(150, 196, 90, 6, EO_RGB(120, 120, 130));
        mrect(8, 208, 224, 16, ac);
        mtext(120 - text_w(&FONT_S, "SUCCESS SYSTEM") / 2, 210, &FONT_S, "SUCCESS SYSTEM", DARK);
    } else if (a->art == ART_VU) {            /* a hardware panel: one enormous warmth knob, a meter that means nothing, a glowing tube */
        y = pp_adx_fit(22, a->h1, ac, DARK, 0);
        y = pp_adx_fit(y, a->h2, C_WHITE, DARK, 1);
        mrect(8, 82, 224, 100, DARK);
        mrect(10, 84, 220, 96, EO_RGB(74, 56, 40));
        pp_rd(64, 134, 34, DARK);
        pp_rd(64, 134, 29, EO_RGB(190, 150, 100));
        for (i = 6; i < 28; i += 3)
            pp_rd(64 + (int32_t)((float)i * fm_sinf(-0.9f + (float)(el % 4000u) / 4000.0f * 1.8f)), 134 - (int32_t)((float)i * PP_COS(-0.9f + (float)(el % 4000u) / 4000.0f * 1.8f)), 3, DARK);
        mtext(64 - text_w(&FONT_S, "WARMTH") / 2, 168, &FONT_S, "WARMTH", C_WHITE);
        mrect(112, 92, 112, 52, EO_RGB(240, 230, 190));        /* the meter */
        for (i = 0; i < 8; i++)
            mrect(120 + i * 13, 128, 2, 10, DARK);
        {
            float an = 0.9f + 0.5f * fm_sinf((float)el * 0.004f);
            for (i = 4; i < 44; i += 2)
                pp_rd(168 + (int32_t)((float)i * fm_sinf(an - 1.2f)), 140 - (int32_t)((float)i * PP_COS(an - 1.2f)), 1, RED);
        }
        pp_rd(190, 166, 10 + (int32_t)pulse, ac);              /* the tube badge, glowing */
        mtext(150 - text_w(&FONT_S, "TUBE") / 2, 158, &FONT_S, "TUBE", C_WHITE);
        pp_adx_fit(190, a->sub, ac, DARK, 1);
    } else if (a->art == ART_METER) {         /* a scientific dashboard that has decided it is 100 percent */
        y = pp_adx_fit(22, a->h1, C_WHITE, DARK, 1);
        y = pp_adx_fit(y, a->h2, ac, DARK, 1);
        for (j = 0; j < 13; j++) {
            float an = -1.3f + (float)j * 0.2167f;
            pp_rd(110 + (int32_t)(62.0f * fm_sinf(an)), 168 - (int32_t)(62.0f * PP_COS(an)), 3, j > 9 ? RED : ac);
        }
        {
            float an = -1.0f + (float)(el % 1800u) / 1800.0f * 2.0f;
            for (i = 6; i < 50; i += 3)
                pp_rd(110 + (int32_t)((float)i * fm_sinf(an)), 168 - (int32_t)((float)i * PP_COS(an)), 2, C_WHITE);
        }
        pp_rd(110, 168, 7, C_WHITE);
        pp_rd(194, 128, 32 + (int32_t)pulse, ac);               /* the seal, with its ribbon */
        pp_rd(194, 128, 27, bg);
        mtext(194 - text_w(&FONT_M, "100%") / 2, 116, &FONT_M, "100%", C_WHITE);
        mrect(146, 150, 90, 18, ac);
        mtext(191 - text_w(&FONT_S, "ACCURATE") / 2, 152, &FONT_S, "ACCURATE", DARK);
        mrect(8, 200, 224, 20, ac);
        mtext(120 - text_w(&FONT_S, "NO MORE GUESSING") / 2, 203, &FONT_S, "NO MORE GUESSING", DARK);
    } else if (a->art == ART_STUDIO) {        /* a tiny room with arrows pointing at everything wrong with it, and a financing badge */
        y = pp_adx_fit(22, a->h1, C_WHITE, DARK, 1);
        y = pp_adx_fit(y, a->h2, ac, DARK, 1);
        mrect(10, 104, 220, 100, EO_RGB(72, 72, 84));
        mrect(10, 176, 220, 28, EO_RGB(96, 80, 66));
        mrect(60, 158, 120, 8, EO_RGB(150, 120, 90));               /* the desk, too low */
        mrect(70, 166, 6, 24, EO_RGB(150, 120, 90));
        mrect(164, 166, 6, 24, EO_RGB(150, 120, 90));
        mrect(40, 124, 16, 30, DARK);                                /* monitors, too small */
        pp_rd(48, 144, 5, EO_RGB(90, 90, 100));
        mrect(184, 124, 16, 30, DARK);
        pp_rd(192, 144, 5, EO_RGB(90, 90, 100));
        mrect(108, 112, 24, 18, EO_RGB(120, 140, 120));              /* a panel, the wrong shade */
        mrect(14, 110, 12, 40, EO_RGB(110, 114, 112));
        for (i = 0; i < 3; i++) {                                    /* arrows */
            int32_t ax = i == 0 ? 52 : i == 1 ? 120 : 190, ay = i == 1 ? 152 : 112;
            mrect(ax, ay + (int32_t)pulse * 3, 3, 10, ac);
            mrect(ax - 3, ay + 10 + (int32_t)pulse * 3, 9, 3, ac);
        }
        mrect(46, 184, 148, 28, pulse ? RED : EO_RGB(190, 20, 50));
        mtext(120 - text_w(&FONT_M, "FINANCING!") / 2, 187, &FONT_M, "FINANCING!", C_WHITE);
    } else if (a->art == ART_AI) {            /* a sterile panel: a waveform, a progress bar stuck at 99, a certificate */
        y = pp_adx_fit(22, a->h1, C_WHITE, DARK, 1);
        y = pp_adx_fit(y, a->h2, C_WHITE, DARK, 1);
        pp_adx_fit(y, a->h3, ac, DARK, 1);
        mrect(8, 100, 224, 56, EO_RGB(22, 32, 52));
        for (i = 0; i < 26; i++) {
            float w = fm_sinf((float)i * 0.7f + (float)el * 0.006f) * fm_sinf((float)i * 0.23f);
            int32_t hh = (int32_t)(20.0f * (w < 0.0f ? -w : w)) + 2;
            mrect(14 + i * 8, 128 - hh, 5, 2 * hh, ac);
        }
        mrect(8, 164, 224, 14, DARK);
        mrect(10, 166, 200, 10, ac);                                  /* 99 percent and staying there */
        mtext(120 - text_w(&FONT_S, "COMPOSING... 99%") / 2, 180, &FONT_S, "COMPOSING... 99%", C_WHITE);
        pp_rd(200, 206, 17 + (int32_t)pulse, ac);
        pp_rd(200, 206, 13, DARK);
        mtext(200 - text_w(&FONT_S, "OK") / 2, 198, &FONT_S, "OK", ac);
        mtext(8, 200, &FONT_S, "CERTIFIED", C_WHITE);
    } else if (a->art == ART_STAMP) {         /* a creator who says this is not sponsored, and the stamps that pile up on everything */
        static const int8_t SX[6] = {14, 120, 30, 130, 72, 22}, SY[6] = {90, 106, 140, 156, 180, 204};
        y = pp_adx_fit(22, a->h1, ac, DARK, 1);
        pp_adx_fit(y, a->h2, C_WHITE, DARK, 1);
        pp_rd(120, 128, 22, EO_RGB(60, 40, 70));
        mell(120, 176, 36, 26, EO_RGB(60, 40, 70));
        mrect(96, 192, 48, 16, EO_RGB(80, 60, 90));
        for (i = 0; i < 6; i++)
            if ((uint32_t)i < el / 260u + 1u) {
                mrect(SX[i] + 0, SY[i] + 0, 104, 18, RED);
                mrect(SX[i] + 2, SY[i] + 2, 100, 14, bg);
                mtext(SX[i] + 52 - text_w(&FONT_S, "SPONSORED") / 2, SY[i] + 1, &FONT_S, "SPONSORED", RED);
            }
    } else {
        pp_wrap(6, 22, 228, &FONT_S, a->h1, C_WHITE, 15, 1);
        pp_wrap(6, 37, 228, &FONT_S, a->h2, ac, 15, 1);
        pp_wrap(6, 52, 228, &FONT_S, a->h3, C_WHITE, 15, 1);
        {
            static const char *const L[4] = {"YOU", "YOUR COURSE", "THEIR COURSE", "THEIR COURSE ABOUT COURSES"};
            for (i = 0; i < 4; i++) {        /* a sales funnel that feeds itself */
                int32_t w = 218 - i * 8;
                mrect(6, 72 + i * 22, w, 20, i == (int32_t)((el / 500u) & 3u) ? ac : EO_RGB(150, 70, 210));
                mtext(10, 74 + i * 22, &FONT_S, L[i], i == (int32_t)((el / 500u) & 3u) ? DARK : C_WHITE);
            }
        }
        pp_rd(120, 180, 22, ac);             /* the dollar sign at the bottom */
        mctext(166, &FONT_L, "$", DARK);
        mrect(226, 82, 5, 100, ac);          /* and back up to the top: infinite recursion */
        mrect(144, 180, 82, 5, ac);
        for (i = 0; i < 9; i++)
            mrect(216 + i, 76 + i, 1, 18 - 2 * i < 1 ? 1 : 1 + 2 * (8 - i), ac);
        {
            int32_t bw = text_w(&FONT_S, "CERTIFIED COURSEPRENEUR") + 12;
            mrect(8, 205, bw, 18, ac);
            mtext(14, 206, &FONT_S, "CERTIFIED COURSEPRENEUR", DARK);
        }
    }
}
static void pp_adx_offer(const pp_adx_t *a, uint32_t el, uint16_t bg, uint16_t ac)   /* the offer card: what you get, the price, the punchline */
{
    const uint16_t DARK = EO_RGB(25, 10, 15);
    const char *const B[4] = {a->b1, a->b2, a->b3, a->b4};
    int32_t y = 24, i, ty;
    (void)el;
    for (i = 0; i < 4; i++) {
        if (!*B[i])
            continue;
        mrect(8, y + 5, 5, 5, ac);
        y = pp_wrap(18, y, 216, &FONT_S, B[i], C_WHITE, 14, 0) + 2;
    }
    mrect(20, 114, 200, 32, DARK);           /* the price */
    mrect(23, 117, 194, 26, EO_RGB(61, 220, 107));
    if (text_w(&FONT_L, a->price) <= 186)
        mctext(116, &FONT_L, a->price, DARK);
    else
        mctext(121, &FONT_M, a->price, DARK);
    ty = 148;
    if (*a->price2)
        ty = pp_wrap(6, ty, 228, &FONT_S, a->price2, EO_RGB(255, 255, 255), 14, 1) + 2;
    pp_wrap(6, ty, 228, &FONT_S, a->tag, ac, 14, 1);
    mrect(0, 208, 240, 32, DARK);
    pp_wrap(6, 211, 228, &FONT_S, a->foot, EO_RGB(190, 180, 230), 14, 1);
    (void)bg;
}
static void pp_adx_draw(uint32_t n, uint32_t el)   /* one of the pool's ads: the hook card, then the offer card */
{
    const pp_adx_t *a = &PP_ADX[n % PP_ADX_N];
    uint16_t bg = n % PP_ADX_N < 5u ? PP_ADX_C0[n % PP_ADX_N][0] : PP_ADX_C[n % PP_ADX_N - 5u][0], ac = n % PP_ADX_N < 5u ? PP_ADX_C0[n % PP_ADX_N][1] : PP_ADX_C[n % PP_ADX_N - 5u][1];
    mrect(0, 0, 240, 240, bg);
    if (el >= PP_AD_CARD_MS)
        pp_adx_offer(a, el, bg, ac);
    else
        pp_adx_art(a, el, bg, ac);
    pp_adx_bar(a, el, a->art == ART_FUNNEL && el < PP_AD_CARD_MS);
}
static void pp_cursor_draw(int32_t x, int32_t y) /* an arrow pointer, black edge, white inside, 11 x 17 drawn at 2x (22 x 34) so it reads on the small screen */
{
    static const char *const A[17] = {"X", "XX", "XOX", "XOOX", "XOOOX", "XOOOOX", "XOOOOOX", "XOOOOOOX", "XOOOOOOOX", "XOOOOOOOOX", "XOOOOOXXXXX", "XOOXOOX", "XOX XOOX", "XX  XOOX", "X    XOOX", "     XOOX", "      XX"};
    int32_t r, c;
    for (r = 0; r < 17; r++)
        for (c = 0; A[r][c]; c++)
            if (A[r][c] != ' ')
                mrect(x + c * 2, y + r * 2, 2, 2, A[r][c] == 'X' ? EO_RGB(10, 8, 16) : C_WHITE);
}
static uint8_t pp_wsh_armed = 1u;
static void pp_room_draw(uint32_t t)         /* the opening, first person: a dark room, a computer; the screen comes on and lights the room, then we lean in until Pitch Live fills the view */
{
    float u = t < 2200u ? 0.0f : t >= PP_ROOM_MS ? 1.0f : (float)(t - 2200u) / (float)(PP_ROOM_MS - 2200u), z, cy;
    int32_t on = t >= 600u, fl = t >= 600u && t < 690u, i;
    if (t < 2200u) {
        pp_wsh_armed = 1u;
    } else if (t > 2200u && pp_wsh_armed) {   /* the camera starts to lean in (while she waits for PLAY the time is held at 2200): a whoosh, once */
        pp_wsh_armed = 0u;
        eo_wsh_trig++;
    }
    u = u * u * (3.0f - 2.0f * u);
    z = 1.0f + 2.0f * u;                     /* the screen is 80 x 80 in the room: 3x fills the display */
    cy = 120.0f - 20.0f * u;
#define RX(x) ((int32_t)(120.0f + ((float)(x) - 120.0f) * z))
#define RY(y) ((int32_t)(120.0f + ((float)(y) - cy) * z))
#define RR(x, y, w, h, c) mrect(RX(x), RY(y), RX((x) + (w)) - RX(x), RY((y) + (h)) - RY(y), c)
    mrect(0, 0, 240, 240, EO_RGB(7, 5, 12));
    if (on) {                                /* the glow of the screen on the wall */
        RR(40, 20, 160, 150, EO_RGB(16, 10, 26));
        RR(58, 36, 124, 120, EO_RGB(24, 14, 40));
    }
    RR(0, 166, 240, 80, on ? EO_RGB(22, 15, 30) : EO_RGB(12, 9, 16));        /* the desk */
    RR(0, 166, 240, 2, on ? EO_RGB(70, 46, 104) : EO_RGB(20, 16, 26));       /* its front edge catches the light */
    if (on)
        for (i = 0; i < 4; i++)              /* the light spilling onto the desk, wider as it falls */
            RR(84 - i * 10, 168 + i * 8, 72 + i * 20, 8, EO_RGB(34 - i * 3, 22 - i * 2, 50 - i * 5));
    RR(112, 146, 16, 14, EO_RGB(26, 24, 34));                                /* the stand */
    RR(94, 160, 52, 6, EO_RGB(30, 28, 40));
    RR(74, 54, 92, 92, EO_RGB(28, 26, 38));                                  /* the monitor */
    RR(78, 192, 84, 16, on ? EO_RGB(40, 32, 56) : EO_RGB(18, 15, 24));      /* the keyboard */
    if (on)
        for (i = 0; i < 3; i++)
            RR(82, 195 + i * 4, 76, 2, EO_RGB(62, 48, 88));
    RR(182, 190, 14, 22, on ? EO_RGB(44, 36, 60) : EO_RGB(18, 15, 24));     /* the mouse */
    RR(188, 190, 2, 7, EO_RGB(14, 10, 20));
    RR(30, 172, 20, 24, on ? EO_RGB(60, 40, 70) : EO_RGB(20, 16, 26));      /* a mug */
    RR(50, 178, 6, 10, on ? EO_RGB(60, 40, 70) : EO_RGB(20, 16, 26));
    if (!on) {
        RR(80, 60, 80, 80, EO_RGB(5, 5, 9));
        RR(156, 142, 2, 2, EO_RGB(40, 200, 90));                             /* the standby light */
    } else if (fl) {
        RR(80, 60, 80, 80, EO_RGB(210, 200, 240));                           /* the screen flicks on */
    } else {                                 /* the Pitch Live splash, small on the screen, then growing as we lean in */
        int32_t ox = RX(80), oy = RY(60), sz = RX(160) - RX(80);
#define SX(v) (ox + (int32_t)(v) * sz / 240)
#define SY(v) (oy + (int32_t)(v) * sz / 240)
        mrect(ox, oy, sz, sz, EO_RGB(100, 65, 165));
        pp_wsc = sz * 256 / 240;
        pp_word(SX(25), SY(128));
        pp_wsc = 256;
        mrect(SX(168), SY(14), sz * 46 / 240, sz * 42 / 240, EO_RGB(54, 30, 100));
        mrect(SX(172), SY(18), sz * 38 / 240, sz * 26 / 240, C_WHITE);
        mrect(SX(87), SY(148), sz * 66 / 240, sz * 20 / 240, EO_RGB(235, 4, 4));
        mrect(SX(40), SY(176), sz * 160 / 240, sz * 4 / 240 + 1, EO_RGB(235, 215, 255));
        mrect(SX(50), SY(196), sz * 140 / 240, sz * 28 / 240, EO_RGB(250, 50, 99));
#undef SX
#undef SY
    }
#undef RR
#undef RX
#undef RY
}
static void pp_pre_draw0(uint32_t now);
static void pp_pre_draw(uint32_t now)        /* the opening before her channel: the room, the splash, the list; and the mouse pointer on top */
{
    if (pp_pre == 3u) {                      /* the waiting room: the screen comes on and stays; the level you will play at the top (knob 1 picks it); PLAY to start */
        uint32_t lv = (uint32_t)pp_lvl + 1u;
        char b[24];
        uint32_t n = 0;
        const char *p = "LEVEL ";
        pp_room_draw(now - pp_cine_t < 2200u ? now - pp_cine_t : 2200u);
        while (*p)
            b[n++] = *p++;
        if (lv >= 10u)
            b[n++] = (char)('0' + lv / 10u);
        b[n++] = (char)('0' + lv % 10u);
        p = " OF ";
        while (*p)
            b[n++] = *p++;
        b[n++] = (char)('0' + PP_NLVL / 10u);
        b[n++] = (char)('0' + PP_NLVL % 10u);
        b[n] = 0;
        mctext(12, &FONT_S, b, EO_RGB(150, 130, 190));
        mctext(30, &FONT_S, PP_LVNAME[pp_lvl < PP_NLVL ? pp_lvl : PP_NLVL - 1u], EO_RGB(214, 166, 255));
        mctext(178, &FONT_S, PP_ROOTM[pp_keymode % 3u], pp_keymode ? EO_RGB(255, 210, 63) : EO_RGB(150, 130, 190));
        if (PP_TOP > 0u)
            mctext(196, &FONT_S, "KNOB 1: PICK A LEVEL", EO_RGB(150, 130, 190));
        if (now - pp_cine_t >= 900u && ((now - pp_cine_t) / 600u) & 1u)
            mctext(214, &FONT_S, "PRESS PLAY TO START", EO_RGB(214, 166, 255));
    } else if (pp_pre == 1u && now - pp_cine_t < PP_ROOM_MS)
        pp_room_draw(now - pp_cine_t);
    else
        pp_pre_draw0(now);
    if (pp_cur_x > -99)
        pp_cursor_draw(pp_cur_x, pp_cur_y);
}
static void pp_pre_draw0(uint32_t now)        /* before the opening: the Pitch Live splash (START), then the list of new creators with SpeakHer among them */
{
    static const uint8_t I_HEART[7] = {0x36, 0x7F, 0x7F, 0x7F, 0x3E, 0x1C, 0x08}, I_VIEW[7] = {0x1C, 0x3E, 0x3E, 0x1C, 0x00, 0x3E, 0x7F};
    static const char *const NM[3] = {"SpeakHer", "Van", "Copycat"}, *const TT[3] = {"Testing things out...", "Weekend intervals...", "Lo-fi, probably..."};
    static const uint8_t VW[3] = {0, 127, 84};
    int32_t i;
    if (pp_pre == 1u) {
        mrect(0, 0, 240, 240, EO_RGB(100, 65, 165));
        for (i = 0; i < 5; i++) {            /* a few hearts float up, like a stream's reactions */
            int32_t hy = 236 - (int32_t)((now / 14u + (uint32_t)i * 61u) % 250u);
            look_icon(14 + i * 48 + (i & 1) * 10, hy, I_HEART, EO_RGB(214, 130, 220));
        }
        pp_word(25, 128);
        pp_bubble(168, 14);
        pp_live_pill(120, 148);
        mctext(172, &FONT_S, "the place to be heard. sort of.", EO_RGB(235, 215, 255));
        if (pp_cur_dn) {                     /* clicked */
            mrect(50, 196, 140, 28, EO_RGB(150, 20, 60));
            mctext(201, &FONT_M, "PLAY: START", EO_RGB(240, 200, 215));
        } else if ((now / 500u) & 1u) {
            mrect(50, 196, 140, 28, EO_RGB(250, 50, 99));
            mctext(200, &FONT_M, "PLAY: START", C_WHITE);
        } else {
            mrect(50, 196, 140, 28, EO_RGB(190, 30, 76));
            mctext(200, &FONT_M, "PLAY: START", EO_RGB(240, 200, 215));
        }
        return;
    }
    mrect(0, 0, 240, 240, EO_RGB(22, 11, 34));
    mrect(0, 0, 240, 38, EO_RGB(30, 15, 44));
    mrect(0, 38, 240, 2, EO_RGB(101, 58, 136));
    pp_logo(0, 0, 1);
    mtext(42, 10, &FONT_S, "Discover", C_WHITE);
    mrect(42, 29, text_w(&FONT_S, "Discover"), 2, EO_RGB(250, 50, 99));
    mtext(104, 10, &FONT_S, "Following", EO_RGB(176, 138, 230));
    mtext(172, 10, &FONT_S, "Browse", EO_RGB(176, 138, 230));
    mdisc(228, 19, 9, EO_RGB(125, 82, 200));
    mdisc(228, 16, 3, EO_RGB(214, 166, 255));
    mell(228, 25, 5, 3, EO_RGB(214, 166, 255));
    mtext(8, 46, &FONT_S, "NEW CREATORS", EO_RGB(185, 176, 255));
    for (i = 0; i < 3; i++) {
        int32_t y0 = 66 + i * 50, tx = 12, ty = y0 + 3;
        char b[8];
        uint32_t v = VW[i], n = 0;
        mrect(6, y0, 228, 46, i == (int32_t)pp_csel ? (pp_cur_dn ? C_WHITE : EO_RGB(249, 57, 177)) : EO_RGB(93, 58, 126));
        mrect(8, y0 + 2, 224, 42, EO_RGB(36, 20, 52));
        mrect(tx, ty, 40, 40, i == 0 ? EO_RGB(97, 39, 151) : i == 1 ? EO_RGB(20, 60, 70) : EO_RGB(120, 60, 20));
        if (eo_res_ok()) {                   /* the thumbnails are the sprites the game already has, but only the head, zoomed in like a profile picture, and clipped to the square: no new pictures in flash */
            spr_clip_on = 1;
            spr_clip_x0 = tx;
            spr_clip_y0 = ty;
            spr_clip_x1 = tx + 40;
            spr_clip_y1 = ty + 40;
            if (i == 0) {                    /* SpeakHer: her painted speaker box and idle face */
                look_pal = EO_LOOK_BODY_PAL;
                spr_paint(look_px_body, EO_LOOK_BODY, EO_LOOK_BODY_W, EO_LOOK_BODY_H, tx - 4, ty + 2, 1, 2);
                spr_paint(look_px_face, EO_LOOK_FACE + EO_LOOK_FACE_OFF0, EO_LOOK_FACE_W, EO_LOOK_FACE_H, tx - 4 + EO_LOOK_FACE_X / 2, ty + 2 + EO_LOOK_FACE_Y / 2, 1, 2);
            } else {                         /* Van (the alien) and Copycat: their cast sprites */
                if (i == 1)
                    cast_paint(2u, 0u, tx - 47, ty - 11, 7, 5);
                else
                    cast_paint((uint32_t)EO_CAST_CAT, 0u, tx - 47, ty - 11, 7, 5);
            }
            spr_clip_on = 0;
        }
        mtext(60, y0 + 4, &FONT_S, NM[i], C_WHITE);
        mtext(60, y0 + 24, &FONT_S, TT[i], EO_RGB(214, 166, 255));
        look_icon(184, y0 + 8, I_VIEW, EO_RGB(233, 220, 247));
        {
            uint32_t d[3], c = 0;
            do {
                d[c++] = v % 10u;
                v /= 10u;
            } while (v);
            while (c)
                b[n++] = (char)('0' + d[--c]);
            b[n] = 0;
        }
        mtext(202, y0 + 4, &FONT_S, b, C_WHITE);
    }
    if (pp_nope_t && now - pp_nope_t < 1600u)
        mctext(218, &FONT_S, "that channel is offline", EO_RGB(255, 120, 130));
    else
        mctext(218, &FONT_S, "PLAY: WATCH     K1: BROWSE", EO_RGB(176, 138, 230));
}
static uint8_t pp_light_n;                   /* how many lighting zones are on (the tests read it) */
static void pp_lights(uint32_t now)          /* SpeakHer's lighting, in code: early on only the room; then a key light behind her; then RGB strips on the wall that change with the music; then a rim and a top zone too, all changing. Behind her only: nothing covers her or the chat */
{
    static const uint16_t RGB[6] = {EO_RGB(150, 60, 230), EO_RGB(60, 110, 240), EO_RGB(240, 70, 170), EO_RGB(40, 200, 200), EO_RGB(250, 140, 40), EO_RGB(120, 230, 90)};
    uint32_t lv = pp_lvl, k = (pp_tbar / (lv >= 8u ? 1u : 4u) + lv) % 6u;
    (void)now;
    pp_light_n = 0u;
    if (lv < 2u)
        return;
    mrect(146, 52, 56, 64, EO_RGB(118, 58, 170));       /* the key light: a soft brighter patch behind her head */
    mrect(152, 58, 44, 52, EO_RGB(132, 72, 182));
    pp_light_n = 1u;
    if (lv < 4u)
        return;
    mrect(108, 40, 5, 144, RGB[k]);                      /* RGB strips at the wall's edges: her personal brand */
    mrect(235, 40, 5, 144, RGB[(k + 3u) % 6u]);
    pp_light_n = 2u;
    if (lv < 6u)
        return;
    mrect(108, 180, 132, 4, RGB[(k + 1u) % 6u]);         /* a strip along the table: the rim light */
    pp_light_n = 3u;
    if (lv < 8u)
        return;
    mrect(108, 40, 132, 4, RGB[(k + 2u) % 6u]);          /* and the top: an unnecessarily elaborate rig */
    mrect(113, 44, 3, 136, RGB[(k + 4u) % 6u]);
    mrect(232, 44, 3, 136, RGB[(k + 5u) % 6u]);
    pp_light_n = 4u;
}
static const char *const PP_WASH_LN[6] = {"ok chat. mood lighting. night mode", "sunset mode. very golden. very me", "pink. no notes. ok maybe one", "teal. calming. i am calm", "purple hour. deep. like me", "cyan. it is a vibe. it is cyan"};
static void pp_wash_bar(uint32_t now, uint32_t lv, uint32_t sc)   /* a new bar: the lighting may turn on, or change colour. Like a film that is blue for night, the whole room takes it, her too */
{
    if (lv < 4u || sc < 3u || (sc - 3u) % 6u)
        return;
    pp_wprev = pp_won ? pp_wk : 0xFFu;
    pp_wk = (uint8_t)(pp_won ? (pp_wk + 1u) % 6u : lv % 6u);   /* each level starts on its own colour, then goes round: over the levels all six are seen */
    pp_won = 1u;
    pp_wt = now;
    if (lv == 4u && sc == 15u)
        return;                              /* (not over the rock's solo; the medley's directions and the running gags hold the chat themselves) */
    pc_say(0u, PP_WASH_LN[pp_wk]);
}
static void pp_wash_draw(uint32_t now)       /* the wash: every pixel of the room (the wall, the table, her, the mug) is multiplied by the colour and lifted a little, so a white is the colour and a dark stays dark. The chat is left alone */
{
    static const uint8_t WC[6][3] = {{60, 100, 255}, {255, 150, 125}, {230, 70, 200}, {40, 190, 215}, {150, 80, 255}, {60, 170, 230}};   /* each keeps some blue, so the purple room underneath stays purple-ish, never brown */
    uint8_t lr[32], lg[64], lb[32];
    uint32_t t = now - pp_wt, a, f, i, x, y, tr, tg, tb;
    if (!pp_won)
        return;
    a = t >= 900u ? 256u : t * 256u / 900u;                      /* fading in, and from one colour to the next */
    f = a;
    tr = WC[pp_wk][0]; tg = WC[pp_wk][1]; tb = WC[pp_wk][2];
    if (pp_wprev < 6u) {
        tr = (WC[pp_wprev][0] * (256u - f) + tr * f) >> 8;
        tg = (WC[pp_wprev][1] * (256u - f) + tg * f) >> 8;
        tb = (WC[pp_wprev][2] * (256u - f) + tb * f) >> 8;
        a = 256u;
    }
    {   /* every colour is dimmed to the night blue's brightness: a bright tint (amber, teal) would flatten the room, a dark one is a mood */
        uint32_t yl = (77u * tr + 150u * tg + 29u * tb) >> 8;
        if (yl > 130u) {
            tr = tr * 130u / yl;
            tg = tg * 130u / yl;
            tb = tb * 130u / yl;
        }
    }
    a = a * 190u >> 8;                                            /* at most about three quarters */
    for (i = 0; i < 32u; i++) {
        lr[i] = (uint8_t)((i * (256u - a) + (i * tr >> 8) * a + (a * tr >> 12)) >> 8);
        lb[i] = (uint8_t)((i * (256u - a) + (i * tb >> 8) * a + (a * tb >> 12)) >> 8);
        if (lr[i] > 31u) lr[i] = 31u;
        if (lb[i] > 31u) lb[i] = 31u;
    }
    for (i = 0; i < 64u; i++) {
        lg[i] = (uint8_t)((i * (256u - a) + (i * tg >> 8) * a + (a * tg >> 11)) >> 8);
        if (lg[i] > 63u) lg[i] = 63u;
    }
    for (y = 0; y < cv_h; y++) {                                  /* the screen is drawn in bands: only the rows of this band that are on the stage (y 40 and down) */
        uint16_t *px;
        if ((int32_t)y + mv_oy < 40)
            continue;
        px = &cv_px[y * cv_w + 108u];
        for (x = 0; x < 132u; x++) {
            uint16_t v = swap16(px[x]);
            px[x] = swap16((uint16_t)((lr[v >> 11] << 11) | (lg[(v >> 5) & 63u] << 5) | lb[v & 31u]));
        }
    }
}
/* ---- the finale (Level 18): she is on fire, and the fire grows. Everything below is drawn in code over the stage, no art. DRAFT ---- */
static uint32_t bx_h(uint32_t v)             /* a small hash: the same number for the same input, scattered */
{
    v ^= v >> 16;
    v *= 0x7FEB352Du;
    v ^= v >> 15;
    v *= 0x846CA68Bu;
    v ^= v >> 16;
    return v;
}
static const uint8_t BX_QS[65] = {0, 3, 6, 9, 12, 16, 19, 22, 25, 28, 31, 34, 37, 40, 43, 46, 49, 51, 54, 57, 60, 63, 65, 68, 71, 73, 76, 78, 81, 83, 85, 88, 90, 92, 94, 96, 98, 100, 102, 104, 106, 107, 109, 111, 112, 113, 115, 116, 117, 118, 120, 121, 122, 122, 123, 124, 125, 125, 126, 126, 126, 127, 127, 127, 127};   /* a quarter of a sine wave, 0 to 127 */
static const uint8_t BX_SQ[101] = {0, 2, 2, 3, 3, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 16, 16, 16, 16, 16, 16, 16};   /* the pupil's distance from its middle, 0 to 16, by squared distance (0 to 100) */
static int32_t bx_y0, bx_y1;                 /* the rows of this band that are on the stage: everything below paints only these */
static uint8_t bx_q;                         /* how much fire the chip can afford: 0 all of it, up to 3 the bare minimum. It steps down on its own when a frame takes too long */
static uint32_t bx_qt;
static int32_t bx_sin(int32_t ph)            /* sine from a table, no float: the phase is in 256ths of a turn (any whole number), the answer is -127 to 127 */
{
    int32_t q = ph & 255, i = q & 63;
    int32_t v = (q & 64) ? BX_QS[64 - i] : BX_QS[i];
    return (q & 128) ? -v : v;
}
static int32_t bx_in(int32_t a, int32_t b)   /* does the stretch of rows a to b touch this band */
{
    return b >= bx_y0 && a < bx_y1;
}
static void bx_row(int32_t y, int32_t x0, int32_t x1, int32_t r, int32_t g, int32_t b, int32_t a, uint32_t add)   /* a run of one row of the stage: add (glow) or lay (smoke, fire) a colour on it, a is 0 to 256 */
{
    uint16_t *px;
    int32_t x;
    if (y < bx_y0 || y >= bx_y1 || a <= 0)
        return;
    if (x0 < 108)
        x0 = 108;
    if (x1 > 239)
        x1 = 239;
    if (x0 > x1)
        return;
    px = &cv_px[(uint32_t)(y - mv_oy) * cv_w];
    if (a >= 256 && !add) {
        uint16_t c = swap16(EO_RGB(r, g, b));
        for (x = x0; x <= x1; x++)
            px[x] = c;
        return;
    }
    for (x = x0; x <= x1; x++) {
        uint16_t v = swap16(px[x]);
        int32_t cr = (v >> 11) << 3, cg = ((v >> 5) & 63) << 2, cb = (v & 31) << 3;
        if (add) {
            cr += r * a >> 8;
            cg += g * a >> 8;
            cb += b * a >> 8;
        } else {
            cr += (r - cr) * a >> 8;
            cg += (g - cg) * a >> 8;
            cb += (b - cb) * a >> 8;
        }
        px[x] = swap16(EO_RGB(cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb));
    }
}
static void bx_mix(int32_t x, int32_t y, int32_t r, int32_t g, int32_t b, int32_t a, uint32_t add)   /* one pixel of the stage */
{
    bx_row(y, x, x, r, g, b, a, add);
}
static void bx_flame(int32_t bx, int32_t by, int32_t h, int32_t w, uint32_t seed, uint32_t now, uint32_t gold)   /* one tongue of fire from (bx, by) up h pixels, w wide at the base: three layers (red outside, orange, a yellow core), swaying and licking, thinning to nothing */
{
    int32_t L, k, ph = (int32_t)((now % 100000u) >> 1) + (int32_t)(seed & 255u) * 15;
    if (!bx_in(by - h, by) || h < 2)
        return;
    for (L = bx_q ? 1 : 0; L < 3; L++) {
        int32_t lh = h * (10 - 2 * L) / 10, r = 255, g = gold ? (L == 0 ? 190 : L == 1 ? 225 : 250) : (L == 0 ? 50 : L == 1 ? 130 : 215), b = gold ? (L == 0 ? 30 : L == 1 ? 80 : 190) : (L == 0 ? 10 : L == 1 ? 15 : 70);
        int32_t lw = w * (10 - 3 * L) / 10, k0 = by - bx_y1 + 1, k1 = by - bx_y0, inv;
        if (lh < 2)
            continue;
        if (k0 < 0)
            k0 = 0;
        if (k1 > lh - 1)
            k1 = lh - 1;
        inv = 65536 / lh;
        for (k = k0; k <= k1; k++) {
            int32_t t = k * inv >> 8, tt = t * t >> 8, hw = (lw * (256 - tt) >> 9) * (204 + (51 * bx_sin(ph * 2 + t + L * 41) >> 7)) >> 8;
            int32_t sw = bx_sin(ph + (t * 5 >> 3) + L * 20) * (256 + 5 * tt) >> 15, x0 = bx + sw - hw, x1 = bx + sw + hw, a = (200 * (256 - (tt * 4 / 5))) >> 8, y = by - k;
            if (x1 - x0 < 3) {
                bx_row(y, x0, x1, r, g, b, a / 2, 0u);
                continue;
            }
            bx_row(y, x0, x0, r, g, b, a / 2, 0u);
            bx_row(y, x0 + 1, x1 - 1, r, g, b, a, 0u);
            bx_row(y, x1, x1, r, g, b, a / 2, 0u);
        }
    }
}
static void bx_pt(int32_t bxp, int32_t byp, int32_t *sx, int32_t *sy, int32_t ox, int32_t oy)   /* a point of her body (the art's own pixels) to the screen, turned and warped as she is */
{
    int32_t px = ox + bxp * 5 / 4, py = oy + byp * 5 / 4, rx = px - spr_rx, ry = py - spr_ry;
    *sx = spr_rx + (rx * spr_rc - ry * spr_rs) / 256;
    *sy = spr_ry + (ry * spr_rc + rx * spr_rs) / 256;
    spr_warp_pt(sx, *sy);
}
static float bx_ramp(float p, float a, float b)   /* 0 before a, 1 after b, a straight climb between */
{
    return p <= a ? 0.0f : p >= b ? 1.0f : (p - a) / (b - a);
}
static volatile uint32_t pp_boss_n, pp_boss_pc, pp_boss_us;   /* the finale: frames drawn, and how hot she is (percent): the tests read them */
static void bx_adapt(uint32_t us)            /* the finale, after each frame: if drawing took too long, fire is taken away a step; if there is room again, given back. Twice a second at most */
{
    uint32_t t = pp_ms();
    if (t - bx_qt < 500u)
        return;
    bx_qt = t;
    if (us > 55000u && bx_q < 3u)
        bx_q++;
    else if (us < 34000u && bx_q > 0u)
        bx_q--;
}
static void pp_boss_draw(uint32_t now, int32_t ox, int32_t oy)   /* the finale: she is heating up. It starts as a glow in her eyes and works its way up through the whole level: angry brows, fire in her pupils, her speaker grille heating like metal, firelight on the room, smoke, the air wavering, then walls of fire, embers, lightning, and gold at the end. Integer maths and band clipping throughout: the chip has no time to spare */
{
    static float ps = 0.0f;
    uint32_t lis = 2u * PP_CYC[17], nb = PP_NB, gold;
    int32_t tt = (int32_t)(now % 100000u);
    float p = pp_btbar <= lis ? 0.0f : (float)(pp_btbar - lis) / (float)nb;
    float rEye, rPup, rGr, rHeat, rSm, rHz, rFl, rAu, rHd, rEm, rLt;
    int32_t y, x, ex[2], ey[2], gx, gy, k, ee, fl256 = 128 + (bx_sin(tt * 7 / 8) >> 0);   /* (the flicker, 1 to 255) */
    if (p > 1.0f)
        p = 1.0f;
    if (p < ps - 0.3f)
        ps = p;                              /* (a new run of the level) */
    ps += (p - ps) * 0.06f;                  /* (it climbs smoothly, not a step a bar) */
    p = ps;
    pp_boss_n++;
    pp_boss_pc = (uint32_t)(p * 100.0f);
    bx_y0 = mv_oy < 40 ? 40 : mv_oy;
    bx_y1 = mv_oy + (int32_t)cv_h > 240 ? 240 : mv_oy + (int32_t)cv_h;
    if (bx_y0 >= bx_y1)
        return;                              /* (this band is not on the stage) */
    spr_warp_on = (uint8_t)(pp_fx_mode() != 0u);   /* (what is drawn on her follows her dance) */
    gold = (uint32_t)(p > 0.88f);
    rEye = 0.65f + 0.35f * bx_ramp(p, 0.0f, 0.4f);      /* the order of things, by how far through the level: */
    rPup = bx_ramp(p, 0.02f, 0.20f);                  /*   the pupils burn */
    rGr = bx_ramp(p, 0.06f, 0.95f);                   /*   the grille heats */
    rHeat = bx_ramp(p, 0.20f, 0.80f);                 /*   firelight on the room */
    rSm = bx_ramp(p, 0.28f, 0.75f);                   /*   smoke */
    rHz = bx_ramp(p, 0.30f, 0.90f);                   /*   the air wavers */
    rFl = bx_ramp(p, 0.42f, 0.85f);                   /*   fire on the floor */
    rAu = bx_ramp(p, 0.52f, 0.95f);                   /*   fire up her sides */
    rHd = bx_ramp(p, 0.68f, 1.0f);                    /*   fire over her head */
    rEm = bx_ramp(p, 0.35f, 0.9f);                    /*   embers */
    rLt = bx_ramp(p, 0.80f, 0.90f);                   /*   lightning */
    if (p > 0.04f) {   /* the face's own little brows are painted out in the skin tone read from her forehead, so only the angry ones show; then the angry ones go on before the light and the fire, so the heat colours them and flames cross over them */
        int32_t sx, sy, yy2, skr, skg, skb;
        uint16_t sk;
        bx_pt(47, 27, &sx, &sy, ox, oy);
        yy2 = sy - mv_oy;
        sk = (yy2 >= 0 && yy2 < (int32_t)cv_h && sx >= 0 && sx < (int32_t)cv_w) ? swap16(cv_px[(uint32_t)yy2 * cv_w + (uint32_t)sx]) : 0u;
        skr = (sk >> 11) << 3;
        skg = ((sk >> 5) & 63) << 2;
        skb = (sk & 31) << 3;
        for (ee = 0; ee < 2; ee++) {
            int32_t x0, y0, x1, y1, st;
            bx_pt(ee ? 56 : 14, 20, &x0, &y0, ox, oy);
            bx_pt(ee ? 80 : 38, 20, &x1, &y1, ox, oy);
            if (!bx_in((y0 < y1 ? y0 : y1) - 5, (y0 > y1 ? y0 : y1) + 5))
                continue;
            for (st = 0; st <= 60; st++) {
                int32_t lx = x0 + (x1 - x0) * st / 60, ly = y0 + (y1 - y0) * st / 60;
                bx_row(ly - 4, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly - 3, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly - 2, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly - 1, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly + 1, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly + 2, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly + 3, lx, lx, skr, skg, skb, 256, 0u);
                bx_row(ly + 4, lx, lx, skr, skg, skb, 256, 0u);
            }
        }
        for (ee = 0; ee < 2; ee++) {         /* the brows: a thick dark slant, the inner end low, over the top of each eye */
            int32_t x0, y0, x1, y1, st, ox0 = ee ? 76 : 18, oy0 = 23, ix0 = ee ? 50 : 44, iy0 = 32;
            bx_pt(ox0, oy0, &x0, &y0, ox, oy);
            bx_pt(ix0, iy0, &x1, &y1, ox, oy);
            if (!bx_in((y0 < y1 ? y0 : y1) - 4, (y0 > y1 ? y0 : y1) + 4))
                continue;
            for (st = 0; st <= 72; st++) {
                int32_t lx = x0 + (x1 - x0) * st / 72, ly = y0 + (y1 - y0) * st / 72, tw = 3 - (st > 54 ? 1 : 0), d;
                for (d = -tw; d <= tw; d++)
                    bx_row(ly + d, lx, lx, 34, 8, 12, 256, 0u);
            }
        }
    }
    if (rHeat > 0.0f && bx_q < 3u) {   /* the firelight: red, orange and yellow light, flickering and rolling upward, on the whole stage (wall, table, her). A row term and a column term, no per-pixel maths, two pixels at a time */
        int32_t cl[33], a = (int32_t)((0.10f + 0.90f * rHeat) * rHeat * 256.0f * 0.85f);
        for (x = 0; x < 33; x++)
            cl[x] = 128 + (127 * (154 * bx_sin(x * 18 + tt * 289 / 1000) + 102 * bx_sin(x * 44 - tt * 46 / 100)) >> 15);
        for (y = bx_y0; y < bx_y1; y++) {
            int32_t rw, ya = a * (100 + (y - 40) * 80 / 200) >> 8;
            uint16_t *px = &cv_px[(uint32_t)(y - mv_oy) * cv_w + 108u];
            rw = 128 + (127 * (154 * bx_sin(y * 5 - tt * 509 / 1000) + 102 * bx_sin(y * 13 - tt * 774 / 1000)) >> 15);
            for (x = 0; x < 33; x++) {   /* (four pixels share one tint: the flicker is smooth enough) */
                int32_t fk = (rw * 5 + cl[x] * 3 + (rw * cl[x] >> 7)) >> 3, ta = ya * (96 + fk) >> 8, gl = ta * fk >> 8, ar = 256 + (gold ? ta : ta * 3 / 2), ag = 256 - ta * (gold ? 1 : 3) / 5, ab = 256 - ta * (gold ? 2 : 3) / 3, gr = gl * 3 >> 2, gg = gl * (gold ? 5 : 2) >> 3, gb = gold ? gl >> 3 : 0, q;
                uint16_t *pp = &px[4 * x];
                for (q = 0; q < 4; q++) {
                    uint16_t v = swap16(pp[q]);
                    int32_t cr = (((v >> 11) << 3) * ar >> 8) + gr, cg = ((((v >> 5) & 63) << 2) * ag >> 8) + gg, cb = (((v & 31) << 3) * ab >> 8) + gb;
                    pp[q] = swap16(EO_RGB(cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb));
                }
            }
        }
        for (y = bx_y0; y < bx_y1; y++) {    /* (and onto the chat's edge) */
            int32_t rwc = 30 + (30 * bx_sin(y * 5 - tt * 509 / 1000) >> 7), x2, ra = (int32_t)(rHeat * 256.0f);
            uint16_t *px = &cv_px[(uint32_t)(y - mv_oy) * cv_w];
            for (x2 = 86; x2 < 106; x2++) {
                uint16_t v = swap16(px[x2]);
                int32_t aa = ((106 - x2) * rwc / 20) * ra >> 8, cr = ((v >> 11) << 3) + (255 * aa >> 9), cg = (((v >> 5) & 63) << 2) + ((gold ? 200 : 110) * aa >> 9), cb = ((v & 31) << 3) + ((gold ? 60 : 10) * aa >> 9);
                px[x2] = swap16(EO_RGB(cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb));
            }
        }
    }
    bx_pt(47, 71, &gx, &gy, ox, oy);
    if (rGr > 0.0f && bx_in(gy - 35, gy + 35)) {   /* the speaker grille heats like metal: dull red, then orange, then yellow, then white at the end; hottest in the middle, with a halo round it */
        int32_t R = 29, RY = 23, dy, dx, hr, hg, hb, a, fa, ex2[83];
        hr = 255;
        hg = rGr < 0.33f ? 10 + (int32_t)(rGr * 150.0f) : rGr < 0.7f ? 60 + (int32_t)((rGr - 0.33f) * 330.0f) : 180 + (int32_t)((rGr - 0.7f) * 250.0f);
        hb = rGr < 0.7f ? 0 : (int32_t)((rGr - 0.7f) * 520.0f);
        a = (int32_t)(40.0f + 170.0f * rGr);
        fa = a * (225 + (31 * fl256 >> 8)) >> 8;
        for (dx = -R - 12; dx <= R + 12; dx++)
            ex2[dx + R + 12] = dx * dx * 256 / (R * R);
        for (dy = -RY - 12; dy <= RY + 12; dy++) {
            int32_t y2 = gy + dy, ey2 = dy * dy * 256 / (RY * RY);
            uint16_t *px;
            if (y2 < bx_y0 || y2 >= bx_y1)
                continue;
            px = &cv_px[(uint32_t)(y2 - mv_oy) * cv_w];
            for (dx = -R - 12; dx <= R + 12; dx++) {
                int32_t e = ex2[dx + R + 12] + ey2, al, xx = gx + dx;
                uint16_t v;
                int32_t cr, cg, cb;
                if (e >= 538 || xx < 108 || xx > 239)
                    continue;
                al = e < 256 ? fa * (141 + (115 * (256 - e) >> 8)) >> 8 : a * (538 - e) / 564;
                v = swap16(px[xx]);
                cr = ((v >> 11) << 3) + (hr * al >> 8);
                cg = (((v >> 5) & 63) << 2) + (hg * al >> 8);
                cb = ((v & 31) << 3) + (hb * al >> 8);
                px[xx] = swap16(EO_RGB(cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb));
            }
        }
    }
    if (bx_in(gy - 70, gy + 70)) {   /* bursts out of the speaker grille: on every beat a puff of smoke and a spray of sparks shoots out of it, bigger as she heats, and the first beat of each bar is a blast */
        uint32_t beat = 2u * pp_beat_per, dt = now - pp_bar_t, bi = beat ? dt / beat : 0u, bt = beat ? dt % beat : 0u;
        float rB = 0.25f + 0.75f * bx_ramp(p, 0.05f, 0.8f);
        int32_t u = (int32_t)(bt * 256u / (beat > 0u ? beat : 1u)), v = 256 - ((256 - u) * (256 - u) >> 8);
        int32_t n = (5 + (int32_t)(rB * 16.0f) * (bi == 0u ? 2 : 1)) >> (bx_q >= 2u ? 1 : 0);
        if (beat && dt < 8u * beat)
            for (k = 0; k < n; k++) {
                uint32_t sd = bx_h(bi * 131u + (uint32_t)k * 7u + 3u);
                int32_t ang = (int32_t)(sd & 255u), sp = (int32_t)((26.0f + (float)((sd >> 10) % 50u)) * (0.5f + rB) * (bi == 0u ? 1.4f : 1.0f)), co = bx_sin(ang + 64), si = bx_sin(ang);
                int32_t cx = gx + (co * sp >> 7) * v / 256, cy = gy + (si * sp >> 7) * v * 4 / 1280 - 14 * u / 256, al = 256 - u;
                if (k & 1) {                 /* a spark, with a short tail */
                    int32_t t;
                    for (t = 0; t < 4; t++)
                        bx_mix(cx - (co * t >> 6), cy - (si * t * 4 / 5 >> 6), 255, gold ? 240 : 190, gold ? 150 : 40, al * (4 - t) / 4, 1u);
                    bx_mix(cx + 1, cy, 255, 240, 160, al, 1u);
                    bx_mix(cx, cy + 1, 255, 240, 160, al, 1u);
                } else {                     /* a puff of smoke */
                    int32_t rr = 3 + (u * (6 + (int32_t)(8.0f * rB)) >> 8), dy;
                    if (!bx_in(cy - rr, cy + rr))
                        continue;
                    for (dy = -rr; dy <= rr; dy++) {
                        int32_t dx = (int32_t)BX_QS[0] + 0, w2 = rr * rr - dy * dy;
                        while ((dx + 1) * (dx + 1) <= w2)
                            dx++;
                        bx_row(cy + dy, cx - dx, cx + dx, 105, 95, 90, al * (w2 + rr) / (rr * rr + rr) * 3 / 5, 0u);
                    }
                }
            }
    }
    if (rFl > 0.0f && bx_q < 3u)             /* fire along the floor */
        for (k = 0; k < (bx_q >= 2u ? 5 : 7); k++)
            bx_flame(112 + k * 20 + (int32_t)(bx_h((uint32_t)k + 5u) % 6u), 239, (int32_t)((26.0f + 40.0f * rFl) * rFl) + (int32_t)(bx_h((uint32_t)k + 8u) % 10u) * (int32_t)(rFl * 2.0f), 20, (uint32_t)k * 57u, now + 200u, gold);
    if (rAu > 0.0f && bx_q < 3u) {   /* a wall of fire up both sides of her */
        int32_t n = 3 + (int32_t)(rAu * 3.0f);
        if (bx_q >= 2u)
            n = 3;
        for (k = 0; k < n; k++) {
            uint32_t sd = bx_h((uint32_t)k * 7919u + 11u);
            int32_t hgt = (int32_t)((30.0f + 80.0f * rAu) * rAu) + (int32_t)(sd % 14u), by = 190 - (int32_t)((uint32_t)k * 150u / (uint32_t)n) - (int32_t)(sd % 9u), wd = 12 + (int32_t)(rAu * 12.0f);
            bx_flame(118 + (int32_t)(sd % 6u), by, hgt, wd, sd, now, gold);
            bx_flame(230 - (int32_t)((sd >> 5) % 6u), by + 5 - (int32_t)((sd >> 9) % 12u), hgt - 4, wd, sd >> 3, now + 400u, gold);
        }
    }
    if (rHd > 0.0f && bx_q < 2u)             /* over her head */
        for (k = 0; k < 5; k++)
            bx_flame(124 + k * 24 + (int32_t)(bx_h((uint32_t)k + 91u) % 7u), 56, (int32_t)((30.0f + 50.0f * rHd) * rHd), 18, (uint32_t)k * 33u, now, gold);
    if (bx_q < 2u)
        for (k = 0; k < (int32_t)(rSm * (bx_q ? 8.0f : 14.0f)); k++) {   /* smoke out of the speaker: a thick dark plume that spreads and climbs past her face */
            uint32_t sd = bx_h((uint32_t)k * 2654435u + 5u), life = 3200u + sd % 1200u, age = (now + sd % life) % life;
            int32_t u = (int32_t)(age * 256u / life), dy;
            int32_t cx = gx + (bx_sin(u * 4 * 41 / 256 + (int32_t)(sd & 15u) * 41) * (14 + 56 * u / 256) >> 7) + (int32_t)(sd % 15u) - 7, cy = gy - 6 - (u * (110 + (int32_t)(60.0f * rSm)) >> 8), rr = 7 + (u * 26 >> 8);
            int32_t al = ((256 - (u * u >> 8)) * (150 + (int32_t)(100.0f * rSm))) >> 8, grey = 58 + (int32_t)(sd % 40u) + (u * 70 >> 8);
            if (!bx_in(cy - rr, cy + rr))
                continue;
            for (dy = -rr; dy <= rr; dy++) {
                int32_t w2 = rr * rr - dy * dy, dx = 0;
                while ((dx + 1) * (dx + 1) <= w2)
                    dx++;
                bx_row(cy + dy, cx - dx, cx + dx, grey + 25, grey, grey - 12, al * (w2 + rr) / (rr * rr + rr), 0u);
            }
        }
    {   /* her eyes: the glow comes first, then the black of the pupil is swallowed by fire and a flame licks up off it; the angry brows come down over them */
        bx_pt(31, 35, &ex[0], &ey[0], ox, oy);
        bx_pt(64, 34, &ex[1], &ey[1], ox, oy);
        for (ee = 0; ee < 2; ee++) {
            int32_t R = 10, dy2, dx2, Rh = 8 + (int32_t)(rEye * 14.0f + rPup * 10.0f), fk2 = 50 + (30 * fl256 >> 8), rE = (int32_t)(rEye * 2.6f * 256.0f), inv = 65536 / (Rh * Rh);
            if (!bx_in(ey[ee] - Rh - 2, ey[ee] + Rh + 2) && !bx_in(ey[ee] - 40, ey[ee]))
                continue;
            for (dy2 = -Rh; dy2 <= Rh; dy2 += (bx_q >= 2u ? 2 : 1)) {                   /* the halo: the eye lights the face round it */
                int32_t yy3 = ey[ee] + dy2;
                if (yy3 < bx_y0 || yy3 >= bx_y1)
                    continue;
                for (dx2 = -Rh; dx2 <= Rh; dx2++) {
                    int32_t d2 = dx2 * dx2 + dy2 * dy2;
                    if (d2 < Rh * Rh && d2 >= R * R / 2)
                        bx_row(yy3, ex[ee] + dx2, ex[ee] + dx2, 255, gold ? 220 : 120, gold ? 100 : 20, ((Rh * Rh - d2) * fk2 * inv >> 16) * rE >> 8, 1u);
                }
            }
            for (dy2 = -R; dy2 <= R; dy2++) {                     /* the pupil: a small ember at first, white-hot in the middle, yellow, orange, red at the rim, rolling */
                int32_t yy3 = ey[ee] + dy2, al = (int32_t)((0.20f + 0.80f * rPup) * 256.0f), lim = (int32_t)(16.0f * (0.45f + 0.55f * rPup));
                if (yy3 < bx_y0 || yy3 >= bx_y1)
                    continue;
                for (dx2 = -R; dx2 <= R; dx2++) {
                    int32_t d2 = dx2 * dx2 + dy2 * dy2, u, ang;
                    if (d2 > R * R)
                        continue;
                    u = BX_SQ[d2];
                    ang = (3 * (bx_sin(dx2 * 37 / 1 + tt * 693 / 1000 + ee * 81) + bx_sin(dy2 * 45 - tt * 1059 / 1000))) >> 7;
                    u += ang;
                    if (u > lim)
                        continue;                                  /* (it starts as a small core in the pupil and spreads to the rim) */
                    if (gold)
                        bx_row(yy3, ex[ee] + dx2, ex[ee] + dx2, 255, u < 5 ? 255 : u < 10 ? 235 : u < 14 ? 190 : 120, u < 5 ? 230 : u < 10 ? 120 : u < 14 ? 40 : 10, al, 0u);
                    else
                        bx_row(yy3, ex[ee] + dx2, ex[ee] + dx2, 255, u < 5 ? 245 : u < 9 ? 200 : u < 13 ? 105 : 40, u < 5 ? 160 : u < 9 ? 40 : u < 13 ? 10 : 5, al, 0u);
                }
            }
            if (rPup > 0.25f)
                bx_flame(ex[ee], ey[ee] - 2, (int32_t)((8.0f + 28.0f * rPup) * rPup), 16, (uint32_t)ee * 17u + 3u, now, gold);
        }
    }
    for (k = 0; k < (int32_t)(rEm * (bx_q >= 2u ? 20.0f : 50.0f)); k++) {   /* embers rising through the whole stage */
        uint32_t sd = bx_h((uint32_t)k * 40503u + 77u), life = 1800u + sd % 1500u, age = (now + sd % life) % life;
        int32_t u = (int32_t)(age * 256u / life), cx = 110 + (int32_t)(sd % 126u) + (bx_sin(u * 8 * 41 / 256 + k * 41) >> 5), cy = 238 - (u * 190 >> 8), al = 256 - u;
        if (cy < bx_y0 - 1 || cy >= bx_y1)
            continue;
        bx_row(cy, cx, cx, 255, gold ? 230 : 140, gold ? 120 : 20, al * 230 >> 8, 1u);
        bx_row(cy, cx + 1, cx + 1, 255, gold ? 230 : 140, gold ? 120 : 20, al * 160 >> 8, 1u);
        bx_row(cy + 1, cx, cx, 255, gold ? 230 : 140, gold ? 120 : 20, al * 160 >> 8, 1u);
    }
    if (rLt > 0.0f && bx_q < 3u) {                        /* bolts of lightning crack off her, a new set every little while */
        uint32_t slot = now / 110u;
        for (k = 0; k < 4; k++) {
            uint32_t sd = bx_h(slot * 3u + (uint32_t)k * 101u);
            int32_t sx0 = (sd & 1u) ? 112 : 236, sy0 = 70 + (int32_t)(sd % 90u), sx1, sy1, st;
            if ((sd >> 8) % 5u < 2u)
                continue;
            sx1 = sx0 + ((sd & 1u) ? -1 : 1) * (14 + (int32_t)((sd >> 4) % 14u));
            sy1 = sy0 - 20 - (int32_t)((sd >> 12) % 30u);
            if (!bx_in(sy1 - 2, sy0 + 2))
                continue;
            for (st = 0; st < 10; st++) {
                int32_t x0 = sx0 + (sx1 - sx0) * st / 10 + (int32_t)(bx_h(sd + (uint32_t)st) % 7u) - 3, y0 = sy0 + (sy1 - sy0) * st / 10, sub;
                int32_t x1 = sx0 + (sx1 - sx0) * (st + 1) / 10 + (int32_t)(bx_h(sd + (uint32_t)st + 1u) % 7u) - 3, y1 = sy0 + (sy1 - sy0) * (st + 1) / 10;
                for (sub = 0; sub < 6; sub++) {
                    int32_t lx = x0 + (x1 - x0) * sub / 6, ly = y0 + (y1 - y0) * sub / 6;
                    bx_row(ly, lx - 1, lx - 1, 255, 220, 90, 150, 1u);
                    bx_row(ly, lx, lx, 255, 245, 190, 256, 1u);
                    bx_row(ly, lx + 1, lx + 1, 255, 220, 90, 150, 1u);
                }
            }
        }
    }
    {   /* the power-up bursts: at a quarter, a half and three quarters, a ring of light goes out from her, with a flash */
        uint32_t bar = pp_btbar, since = now - pp_bar_t;
        for (k = 0; k < 3; k++) {
            uint32_t at = lis + (k == 2 ? (nb * 3u) / 4u : k == 1 ? nb / 2u : nb / 4u);
            if (bar == at && since < 900u) {
                int32_t R = (int32_t)(since * 190u / 900u), a = (int32_t)(256u - since * 256u / 900u), ry, lo = (R - 2) * (R - 2), hi = (R + 2) * (R + 2);
                for (ry = -R - 3; ry <= R + 3; ry++) {
                    int32_t yy3 = 118 + ry, rx;
                    if (yy3 < bx_y0 || yy3 >= bx_y1)
                        continue;
                    for (rx = -R - 3; rx <= R + 3; rx++) {
                        int32_t d2 = rx * rx + ry * ry, d;
                        if (d2 < lo || d2 > hi)
                            continue;
                        d = (d2 - R * R) / (2 * (R > 0 ? R : 1));
                        if (d < 0)
                            d = -d;
                        bx_row(yy3, 172 + rx, 172 + rx, 255, k == 2 ? 245 : 180, k == 2 ? 200 : 60, a * (3 - (d > 2 ? 2 : d)) / 3, 1u);
                    }
                }
                if (since < 160u)
                    for (y = bx_y0; y < bx_y1; y += 2)
                        bx_row(y, 108, 239, 255, 200, 120, (int32_t)(160u - since) >> 1, 1u);
            }
        }
    }
    if (rHz > 0.0f && bx_q < 2u) {   /* the heat haze: the whole stage (the room, her, the fire) undulates, row by row, like air over a fire: a slow sideways ripple that gets stronger as it heats */
        int32_t ampq = (int32_t)((0.6f + 1.9f * rHz) * 16.0f);
        for (y = bx_y0; y < bx_y1; y++) {
            int32_t sh = (ampq * (166 * bx_sin(y * 17 / 2 + tt * 257 / 1000) + 90 * bx_sin(y * 19 - tt * 452 / 1000))) >> 19;
            uint16_t *px;
            if (!sh)
                continue;
            px = &cv_px[(uint32_t)(y - mv_oy) * cv_w + 108u];
            if (sh > 0) {
                for (x = 0; x < 132 - sh; x++)
                    px[x] = px[x + sh];
                for (; x < 132; x++)
                    px[x] = px[131];
            } else {
                for (x = 131; x >= -sh; x--)
                    px[x] = px[x + sh];
                for (; x >= 0; x--)
                    px[x] = px[0];
            }
        }
    }
    spr_warp_on = 0;
}
static void pp_wash_lights(void)             /* her feedback lights come first: the room's colour never touches them. After the wash, each light gets a halo of its own colour (strongest in the middle, fading out) and is painted again on top, so green, yellow and red read the same under every colour */
{
    int32_t k, n = pp_lt_g ? 4 : 1, y, x;
    for (k = 0; k < n; k++) {
        int32_t R = k ? 15 : 19, pct = k ? 70 : 80, gr = (pp_lt_g >> 11) << 3, gg = ((pp_lt_g >> 5) & 63) << 2, gb = (pp_lt_g & 31) << 3;
        if (!pp_lt_g)
            continue;
        for (y = pp_lt_y[k] - R; y <= pp_lt_y[k] + R; y++) {
            int32_t yy = y - mv_oy;
            if (yy < 0 || yy >= (int32_t)cv_h || y < 40)
                continue;
            for (x = pp_lt_x[k] - R; x <= pp_lt_x[k] + R; x++) {
                int32_t d2 = (x - pp_lt_x[k]) * (x - pp_lt_x[k]) + (y - pp_lt_y[k]) * (y - pp_lt_y[k]), w, cr, cg, cb;
                uint16_t v, *px;
                if (d2 >= R * R || x < 108 || x >= 240)
                    continue;
                w = pct * (R * R - d2) / (R * R);
                w = w * w / pct;
                px = &cv_px[(uint32_t)yy * cv_w + (uint32_t)x];
                v = swap16(*px);
                cr = ((v >> 11) << 3), cg = (((v >> 5) & 63) << 2), cb = ((v & 31) << 3);
                cr = (cr * (100 - w) + gr * w) / 100;
                cg = (cg * (100 - w) + gg * w) / 100;
                cb = (cb * (100 - w) + gb * w) / 100;
                *px = swap16(EO_RGB(cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb));
            }
        }
    }
    mdisc(pp_lt_x[0], pp_lt_y[0], pp_lt_r + 2, EO_RGB(22, 11, 34));
    mdisc(pp_lt_x[0], pp_lt_y[0], pp_lt_r, pp_lt_g ? pp_lt_g : EO_RGB(249, 151, 0));
    if (pp_lt_g)
        for (k = 1; k < 4; k++)
            mdisc(pp_lt_x[k], pp_lt_y[k], pp_lt_r, pp_lt_g);
}
static void pp_ad_brk_draw(uint32_t el)      /* the notice before an ad: the Pitch Live logo from the start screen, on a purple that flashes */
{
    uint32_t on = (el / 250u) & 1u;
    mrect(0, 0, 240, 240, on ? EO_RGB(100, 65, 165) : EO_RGB(62, 36, 112));
    mrect(0, 0, 240, 6, EO_RGB(250, 50, 99));
    mrect(0, 234, 240, 6, EO_RGB(250, 50, 99));
    pp_word(25, 98);
    pp_bubble(168, 14);
    pp_live_pill(120, 116);
    mctext(140, &FONT_M, "UNSKIPPABLE", on ? C_WHITE : EO_RGB(255, 210, 63));
    mctext(164, &FONT_M, "AD BREAK", on ? C_WHITE : EO_RGB(255, 210, 63));
    mctext(204, &FONT_M, "WE NEED REVENUE", EO_RGB(255, 210, 63));
}
static void pp_ad_prem_draw(void)            /* after the ad: the same logo, selling the way out */
{
    mrect(0, 0, 240, 240, EO_RGB(100, 65, 165));
    pp_word(25, 98);
    pp_bubble(168, 14);
    pp_live_pill(120, 116);
    mctext(140, &FONT_M, "SUBSCRIBE TO", EO_RGB(255, 210, 63));
    mctext(164, &FONT_M, "PITCH LIVE PREMIUM", EO_RGB(255, 210, 63));
    mctext(204, &FONT_S, "FOR A UTOPIAN AD-FREE EXPERIENCE", EO_RGB(235, 215, 255));
}
static uint32_t pp_perf_t2;
static void pp_perf_num(char *o, uint32_t v)   /* a number as text, up to 5 digits */
{
    uint32_t d = v >= 10000u ? 5u : v >= 1000u ? 4u : v >= 100u ? 3u : v >= 10u ? 2u : 1u, i;
    for (i = d; i > 0u; i--) {
        o[i - 1u] = (char)('0' + v % 10u);
        v /= 10u;
    }
    o[d] = 0;
}
static void look_scene(uint32_t now);
static void pp_pause_draw(void);
static void look_scene_perf(uint32_t now)   /* the scene, and over it (if REC turned it on) three numbers: the audio's load in percent of its budget and its glitches since boot, the time between frames, and the time a redraw takes (average and worst) */
{
    look_scene(now);
    if (pp_on && pp_pz)
        pp_pause_draw();
    if (pp_on && pp_perf) {
        char a[8], b[8], c[8], d[8], e[8];
        pp_perf_num(a, plat_cpu_pct());
        pp_perf_num(b, plat_xruns());
        pp_perf_num(c, pp_perf_dt16 / 16u);
        pp_perf_num(d, pp_perf_dus / 1000u);
        pp_perf_num(e, pp_perf_dmax / 1000u);
        mrect(0, 0, 240, 22, C_BLACK);
        mtext(2, 2, &FONT_S, "AUDIO", C_WHITE);
        mtext(44, 2, &FONT_S, a, C_WHITE);
        mtext(66, 2, &FONT_S, "% X", C_WHITE);
        mtext(86, 2, &FONT_S, b, C_WHITE);
        mtext(112, 2, &FONT_S, "FRAME", C_WHITE);
        mtext(154, 2, &FONT_S, c, C_WHITE);
        mtext(176, 2, &FONT_S, "MS", C_WHITE);
        mtext(2, 12, &FONT_S, "DRAW", C_WHITE);
        mtext(36, 12, &FONT_S, d, C_WHITE);
        mtext(60, 12, &FONT_S, "MS  WORST", C_WHITE);
        mtext(130, 12, &FONT_S, e, C_WHITE);
    }
}
static int32_t pp_land(uint32_t now, uint32_t fall)   /* what she puts on for a song comes down through the end of the count, 4 3 2 1, and lands on the first beat you play. -1: not yet; else ms into the fall, and `fall` is the landing */
{
    uint32_t lis = 2u * PP_CYC[pp_lvl], el = now - pp_bar_t;
    if (pp_ph == PP_END)
        return 100000;
    if (pp_ph != PP_PLAY || pp_bar == 255u || pp_bar + 1u < lis)
        return -1;
    if (pp_bar >= lis)
        return pp_bar == lis ? (int32_t)(fall + el) : 100000;
    if (el + fall < pp_bar_len)
        return -1;
    el = el + fall - pp_bar_len;
    return (int32_t)(el < fall ? el : fall - 1u);    /* (never down before the beat) */
}
#define PP_SHADES_UP 25                      /* the glasses are drawn at nine tenths, and this many tenths of a body pixel higher than her eyes' middle */
static volatile uint8_t pp_shades;           /* 1 while the sunglasses are coming down, 2 when they are on her (the tests read it) */
static void pp_shades_draw(uint32_t now, int32_t ox, int32_t oy, uint32_t mix)   /* (mix 0: paint them, before the room's light; else: that much of 256 of the frame's own pink put back after it, so it still reads as pink in a teal room) */ /* Level 16 (synthwave): big 80s sunglasses, black lenses in a hot pink frame, drawn in code. They come down onto her as the chat bot says "sunglasses on", and follow her dance. Each screen pixel is turned back onto her body and tested against the shape there, so the edges stay clean at any tilt */
{
    uint32_t el, on;
    int32_t ld = pp_on && pp_lvl == 15u ? pp_land(now, 700u) : -1;
    int32_t cx, cy, y, drop, ye;
    on = (uint32_t)(ld >= 0);
    if (!on) {
        pp_shades = 0u;
        return;
    }
    el = (uint32_t)ld;
    pp_shades = (uint8_t)(el >= 700u ? 2u : 1u);
    drop = el < 700u ? 80 - (int32_t)(el * 80u / 700u) : 0;      /* (a slow, cool slide down) */
    spr_warp_on = (uint8_t)(pp_fx_mode() != 0u);
    bx_pt(45, 38, &cx, &cy, ox, oy);         /* (her eyes, measured in all six of her faces: centred on 28 and 62, 36 to 40 down) */
    cy -= drop;
    y = cy - 42 < mv_oy ? mv_oy : cy - 42;
    if (y < 40)
        y = 40;
    ye = cy + 42 > mv_oy + (int32_t)cv_h ? mv_oy + (int32_t)cv_h : cy + 42;
    for (; y < ye; y++) {
        int32_t wy = y + drop, sc = 256, sh = 0, x, dy, u, v, us, vs;
        uint16_t *px = &cv_px[(uint32_t)(y - mv_oy) * cv_w];
        if (spr_warp_on && wy < 240) {
            sc = spr_wsc[wy] ? spr_wsc[wy] : 256;
            sh = spr_wsh[wy];
        }
        dy = wy - spr_ry;
        us = spr_rc * 256 / sc;                                  /* her body's own pixels, in 320ths, a step for each pixel across */
        vs = -spr_rs * 256 / sc;
        u = (108 - sh - spr_rx) * us + dy * spr_rs + (spr_rx - ox) * 256;
        v = (108 - sh - spr_rx) * vs + dy * spr_rc + (spr_ry - oy) * 256;
        {   /* first her eyes are covered in her casing's colour, taken from this row just outside each eye, so none of them shows round the smaller glasses in any of her faces (only before the room's light) */
            int32_t uu = u, vv = v, sk[2] = {-1, -1}, q, low = look_face == 0u || look_face == 5u;   /* (idle and worried: the eyes are lower and wider) */
            for (q = 0; !mix && !drop && q < 2; q++)   /* (and only once they are on) */
                for (x = 108, uu = u, vv = v; x < 240; x++, uu += us, vv += vs) {
                    int32_t b0 = uu / 32, b1 = vv / 32, ddx, ddy;
                    if (q == 0) {
                        if (b0 >= 108 && b0 < 122)
                            sk[0] = px[x];
                        if (b0 >= 768 && b0 < 781)
                            sk[1] = px[x];
                        continue;
                    }
                    ddx = b0 < 450 ? 283 - b0 : b0 - 620;        /* from the eye's middle, outward positive */
                    ddy = b1 - (low ? 403 : 375);
                    if (sk[b0 >= 450] >= 0 && ddx > (!low && b1 > 430 ? -100 : -135) && ddx < 140 && ddx * ddx / (low ? 24 : 21) + ddy * ddy / (low ? 22 : 19) < 1000)
                        px[x] = (uint16_t)sk[b0 >= 450];
                }
        }
        for (x = 108; x < 240; x++, u += us, v += vs) {
            int32_t by = 372 + (v / 32 + PP_SHADES_UP - 372) * 10 / 9, bx = 450 + (u / 32 - 450) * 10 / 9, e, ax, k, w, d, dv;   /* in tenths of a body pixel */
            uint16_t c;
            if (by < 219 || by > 530 || bx < 65 || bx > 835)
                continue;
            e = bx >= 450;                                       /* which lens, and how far from its middle, outward positive */
            ax = e ? bx - 620 : 280 - bx;
            k = by - 235;                                        /* down from the top edge, 0 to 275 */
            w = (ax > 0 ? 172 : 145) - (k > 0 ? k * (ax > 0 ? 62 : 40) / 275 : 0);   /* the frame narrows downward, and its outer corners flare up */
            if (k > 215)
                w -= (k - 215) * (k - 215) / 55;                 /* round at the bottom */
            d = w - (ax > 0 ? ax : -ax);                         /* how deep inside the frame, from the side, and from the top or bottom */
            dv = k < 275 - k ? k : 275 - k;
            if (dv < d)
                d = dv;
            if (d >= 34) {                                       /* the lens: black, with two slanted glints */
                int32_t g = ax * (e ? 1 : -1) + k * 6 / 10;
                c = (g > 20 && g < 52) ? EO_RGB(120, 116, 140) : (g > 74 && g < 88) ? EO_RGB(70, 66, 90) : EO_RGB(6, 5, 12);
            } else if (d >= 0) {
                c = k < 14 ? EO_RGB(255, 160, 220) : EO_RGB(255, 45, 160);   /* the frame, lit along its top */
            } else {
                int32_t br = (bx > 400 && bx < 500 && by > 263 && by < 317), arm = ((bx < 130 || bx > 770) && ax > 0 && by > 263 && by < 310);
                if (br || arm)
                    c = by < 277 ? EO_RGB(255, 160, 220) : EO_RGB(255, 45, 160);
                else if (d > -16 || (((bx > 400 && bx < 500) || ((bx < 130 || bx > 770) && ax > 0)) && by > 247 && by < 331))
                    c = EO_RGB(22, 11, 34);                      /* a dark edge, like the rest of her */
                else
                    continue;
            }
            if (mix) {
                uint16_t o = swap16(px[x]);
                int32_t m = (int32_t)mix, r = o >> 11, g = (o >> 5) & 63, b = o & 31;
                if ((c >> 11) < 31u)
                    continue;                                    /* (only the pink: its red is full) */
                r += ((int32_t)(c >> 11) - r) * m >> 8;
                g += ((int32_t)((c >> 5) & 63) - g) * m >> 8;
                b += ((int32_t)(c & 31) - b) * m >> 8;
                c = (uint16_t)(r << 11 | g << 5 | b);
            }
            px[x] = swap16(c);
        }
    }
    spr_warp_on = 0;
}
static volatile uint8_t pp_wig;              /* 1 while the wig is falling, 2 when it is on her (the tests read it) */
static void pp_wig_draw(uint32_t now, int32_t ox, int32_t oy)   /* the classical songs (baroque, waltz, vivace, prelude, and the baroque that ends the medley): a powdered wig, drawn in code, no art. It drops onto her head and then moves with her */
{
    static const int8_t C[17][3] = {   /* the curls, on her body's own pixels: where, and how big. First the rolls down her sides, then the top, back to front */
        {1, 62, 8}, {92, 62, 8}, {0, 47, 9}, {93, 47, 9}, {1, 31, 10}, {92, 31, 10}, {5, 15, 11}, {88, 15, 11},
        {18, 3, 11}, {76, 3, 11}, {32, -2, 12}, {62, -2, 12}, {47, -4, 13}, {24, 10, 8}, {70, 10, 8}, {37, 8, 8}, {57, 8, 8}};
    static uint32_t t0;
    uint32_t lv = pp_lvl, on = (uint32_t)(pp_on && (pp_ph == PP_PLAY || pp_ph == PP_END) && (lv == 9u || lv == 10u || lv == 12u || lv == 13u || (lv == PP_MED && pp_ph == PP_PLAY && pp_mcur == PP_MN - 1u))), el, pass;
    int32_t k, drop;
    int32_t ld = on && lv != PP_MED ? pp_land(now, 350u) : 0;
    if (ld < 0)
        on = 0u;                             /* (it lands on the first beat you play; in the medley, as the baroque comes in) */
    if (!on) {
        pp_wig = 0u;
        return;
    }
    if (!pp_wig)
        t0 = now;
    el = lv == PP_MED ? now - t0 : (uint32_t)ld;
    pp_wig = (uint8_t)(el >= 350u ? 2u : 1u);
    drop = el < 350u ? 70 - (int32_t)(el * el * 70u / 122500u) : el < 500u ? -(int32_t)(el - 350u) / 40 : 0;   /* (it falls, sinks a little, settles) */
    for (pass = 0; pass < 2u; pass++)        /* a dark edge round the whole wig, then the curls */
        for (k = 0; k < 17; k++) {
            int32_t x, y, rr = C[k][2] * 5 / 4;
            bx_pt(C[k][0], C[k][1], &x, &y, ox, oy);
            y -= drop;
            if (!pass) {
                mdisc(x, y, rr + 2, EO_RGB(22, 11, 34));
                continue;
            }
            mdisc(x, y, rr, EO_RGB(178, 172, 200));                   /* the curl's shadow, its powder, and the roll's eye */
            mdisc(x - 1, y - 1, rr - 2, EO_RGB(240, 236, 246));
            if (k < 8) {
                mdisc(x, y, rr / 2, EO_RGB(178, 172, 200));
                mdisc(x - 1, y - 1, rr / 2 - 2, EO_RGB(240, 236, 246));
            }
        }
}
static void look_scene(uint32_t now)
{
    if (pp_on && pp_pre) {
        pp_pre_draw(now);
        return;
    }
    if (pp_on && pp_ph == PP_AD) {
        if (pp_ad_pf)
            pp_ad_prem_draw();
        else if (now - pp_ad_bt < PP_AD_BRK_MS)
            pp_ad_brk_draw(now - pp_ad_bt);
        else
            pp_ad_draw();
        return;
    }
    static const uint8_t I_VIEW[7] = {0x1C, 0x3E, 0x3E, 0x1C, 0x00, 0x3E, 0x7F}, I_HEART[7] = {0x36, 0x7F, 0x7F, 0x7F, 0x3E, 0x1C, 0x08};
    char buf[8];
    static const uint16_t FACE_OFF[EO_LOOK_FACE_N] = {EO_LOOK_FACE_OFF0, EO_LOOK_FACE_OFF1, EO_LOOK_FACE_OFF2, EO_LOOK_FACE_OFF3, EO_LOOK_FACE_OFF4, EO_LOOK_FACE_OFF5};
    static const char *const FACES[EO_LOOK_FACE_N] = {"IDLE", "PLAYING", "SURPRISED", "GROOVING", "EXCITED", "CRINGE"};
    static const uint16_t GL[4] = {0, EO_RGB(61, 220, 107), EO_RGB(255, 210, 63), EO_RGB(255, 59, 74)};
    const uint16_t PUR = EO_RGB(174, 51, 251), LIL = EO_RGB(233, 220, 247);
    const int32_t NUM = 5, DEN = 4;         /* stored at 4/5 of the drawn size */
    const int32_t W = EO_LOOK_BODY_W * NUM / DEN, H = EO_LOOK_BODY_H * NUM / DEN;
    int32_t ox = 108 + (132 - W) / 2, oy = 240 - H, x;
    uint16_t g = GL[look_glow & 3u];
    (void)now;
    oy -= pp_fx_bob(now);
    mrect(0, 0, 240, 240, EO_RGB(22, 11, 34));
    if (!eo_res_ok()) {
        mctext(110, &FONT_S, "ART NOT INSTALLED", C_WHITE);
        return;
    }
    /* the stage: the room (66 x 108 at 2x), then her, then the mug in front of her pedestal */
    mrect(108, 40, 132, 144, EO_RGB(97, 39, 151));       /* the wall */
    if (pp_on && pp_ph >= PP_PLAY && pp_ph != PP_AD)
        pp_lights(now);                                  /* her lighting grows with her channel: nothing, a key light, RGB strips, then a whole rig */
    mrect(108, 184, 132, 16, EO_RGB(134, 57, 146));      /* the table's edge */
    mrect(108, 200, 132, 40, EO_RGB(168, 59, 145));      /* the table top */
    look_pal = EO_LOOK_BODY_PAL;
    spr_rx = ox + W / 2;                     /* the grooving face turns about 6 degrees about her middle (the face and the body together) */
    spr_ry = oy + H * 3 / 5;
    spr_rc = look_face == 3u ? 255 : 256;
    spr_rs = look_face == 3u ? 27 : 0;
    spr_warp_build(now, pp_fx_mode(), spr_ry);   /* mode-7 style: she sways with the beat when you are doing really well, and shivers when really badly */
    spr_paint_rot(look_px_body, EO_LOOK_BODY, EO_LOOK_BODY_W, EO_LOOK_BODY_H, ox, oy, NUM, DEN);
    {   /* the indicator above her eyes and the three display lights, in code (the art has them dark), turned with her */
        int32_t ix = ox + EO_LOOK_IX * NUM / DEN, iy = oy + EO_LOOK_IY * NUM / DEN, ly = oy + EO_LOOK_LY * NUM / DEN, k;
        int32_t lxs[3] = {ox + EO_LOOK_LX0 * NUM / DEN, ox + EO_LOOK_LX1 * NUM / DEN, ox + EO_LOOK_LX2 * NUM / DEN};
        int32_t r = 3 * NUM / DEN + 1, rx = ix - spr_rx, ry = iy - spr_ry;
        int32_t icx = spr_rx + (rx * spr_rc - ry * spr_rs) / 256, icy = spr_ry + (ry * spr_rc + rx * spr_rs) / 256;
        int32_t lcx[3], lcy[3];
        spr_warp_pt(&icx, icy);
        for (k = 0; k < 3; k++) {                /* the three display lights, turned and then warped like everything else */
            rx = lxs[k] - spr_rx;
            ry = ly - spr_ry;
            lcx[k] = spr_rx + (rx * spr_rc - ry * spr_rs) / 256;
            lcy[k] = spr_ry + (ry * spr_rc + rx * spr_rs) / 256;
            spr_warp_pt(&lcx[k], lcy[k]);
        }
        if (g) {      /* the glow: soft rings round each light, the glow colour mixed into what is under it (casing round the indicator, the dark display round the three) */
            look_lit(icx, icy, 26, 62, g, ox, oy, NUM, DEN);   /* the indicator shines on her (never beyond her edge) */
            for (k = 0; k < 3; k++)
                look_lit(lcx[k], lcy[k], 16, 45, g, ox, oy, NUM, DEN);
        }
        /* the face goes on after the glow, so the glow never paints over it */
        spr_paint_rot(look_px_face, EO_LOOK_FACE + FACE_OFF[(pp_on && pp_ph == PP_PLAY && pp_lvl == 17u ? 1u : look_face) % EO_LOOK_FACE_N], EO_LOOK_FACE_W, EO_LOOK_FACE_H,
                      ox + EO_LOOK_FACE_X * NUM / DEN, oy + EO_LOOK_FACE_Y * NUM / DEN, NUM, DEN);
        if (look_face == 1u) {                   /* playing: the two sound arcs beside the speaker */
            uint32_t a;
            for (a = 0; a < 2u; a++)
                spr_paint_rot(look_px_arc, EO_LOOK_ARC + (a ? EO_LOOK_ARC_OFF1 : EO_LOOK_ARC_OFF0), EO_LOOK_ARC_W, EO_LOOK_ARC_H,
                              ox + (a ? EO_LOOK_ARC_X1 : EO_LOOK_ARC_X0) * NUM / DEN, oy + EO_LOOK_ARC_Y * NUM / DEN, NUM, DEN);
        }
        pp_wig_draw(now, ox, oy);                /* (under the indicator: it shines out of the wig like a jewel) */
        mdisc(icx, icy, r + 2, EO_RGB(22, 11, 34));
        mdisc(icx, icy, r, g ? g : EO_RGB(249, 151, 0));
        if (g)
            for (k = 0; k < 3; k++)
                mdisc(lcx[k], lcy[k], r, g);
        pp_lt_x[0] = icx;                        /* where the lights are, for the wash to put them back on top */
        pp_lt_y[0] = icy;
        for (k = 0; k < 3; k++) {
            pp_lt_x[k + 1] = lcx[k];
            pp_lt_y[k + 1] = lcy[k];
        }
        pp_lt_r = r;
        pp_lt_g = g;
    }
    {   /* excited: rays round her head; cringe: sweat drops falling beside it. Drawn in code, no art. */
        int32_t hx = ox + (EO_LOOK_FACE_X + EO_LOOK_FACE_W / 2) * NUM / DEN, hy = oy + (EO_LOOK_FACE_Y + EO_LOOK_FACE_H / 2) * NUM / DEN;
        int32_t hw = EO_LOOK_FACE_W * NUM / DEN / 2 + 6, hh = EO_LOOK_FACE_H * NUM / DEN / 2 + 6, i;
        if (look_face == 4u && ((now / 160u) & 1u)) {
            int32_t sd, k;
            for (sd = -1; sd <= 1; sd += 2)          /* three short rays out from each side */
                for (i = 0; i < 3; i++)
                    for (k = 0; k < 3; k++)
                        mrect(hx + sd * (hw + 3 + k * 4) - 2, hy - hh / 2 + (i - 1) * 12 + (i - 1) * k * 4 - 2, 4, 4, EO_RGB(255, 210, 63));
        } else if (look_face == 5u) {
            for (i = 0; i < 2; i++) {
                int32_t fy = hy - hh / 2 + (int32_t)((now / 70u + (uint32_t)i * 7u) % 14u) * 2, fx = hx + hw + 2 + i * 9;
                mdisc(fx, fy + 4, 3, EO_RGB(120, 200, 255));
                mrect(fx - 1, fy - 3, 2, 4, EO_RGB(120, 200, 255));
            }
        }
    }
    spr_warp_on = 0;
    look_pal = EO_LOOK_MUG_PAL;
    spr_paint(look_px_mug, EO_LOOK_MUG, EO_LOOK_MUG_W, EO_LOOK_MUG_H, 194, 204, 2, 1);
    pp_shades_draw(now, ox, oy, 0u);         /* (before the room's colour, so the light falls on them as it does on her) */
    if (pp_on && pp_ph == PP_PLAY) {
        if (pp_lvl != 17u)
            pp_wash_draw(now);               /* the room takes the colour: everything on the stage, her too (not in the finale: the fire is the colour) */
        if (pp_won && pp_lvl == 15u)
            pp_shades_draw(now, ox, oy, 90u);
        if (pp_won && pp_lvl != 17u)
            pp_wash_lights();                /* except her lights: they stay their own colour */
        if (pp_lvl == 17u) {
            uint32_t t0b = plat_ticks24();
            pp_boss_draw(now, ox, oy);       /* the finale: she is on fire, and it grows */
            pp_boss_us += (plat_ticks24() - t0b) / PLAT_TICKS_PER_US;
        }
    }
    if (pp_on && pp_ph == PP_END) {          /* the end card: the root mode for the next song, on a plate across the foot of the stage; knob 3 changes it here */
        mrect(110, 218, 128, 20, EO_RGB(125, 82, 200));
        mrect(111, 219, 126, 18, EO_RGB(24, 13, 35));
        mtext(174 - (int32_t)text_w(&FONT_S, PP_ROOTM[pp_keymode % 3u]) / 2, 221, &FONT_S, PP_ROOTM[pp_keymode % 3u], pp_keymode ? EO_RGB(255, 210, 63) : EO_RGB(185, 176, 255));
    }
    /* the chat: a dark box with its purple edge, and a bar that names her face */
    mrect(0, 40, 106, 200, EO_RGB(24, 13, 35));
    mrect(106, 40, 2, 200, EO_RGB(93, 58, 126));
    {
        int32_t y = 46;
        if (pp_on) {
            pp_panel();
        } else {
            y = look_chat(y, "tone_ninja", EO_RGB(173, 47, 246), EO_RGB(214, 166, 255), "is this thing on?");
            y = look_chat(y, "new2pitch", EO_RGB(122, 108, 255), EO_RGB(185, 176, 255), "anyone here??");
            (void)look_chat(y, "pitchbot", EO_RGB(249, 57, 177), EO_RGB(251, 136, 212), "Welcome!");
        }
    }
    mrect(4, 214, 98, 22, EO_RGB(125, 82, 200));
    mrect(5, 215, 96, 20, EO_RGB(24, 13, 35));
    if (pp_on) {                             /* the bar under the chat names the level */
        const char *const *NM = PP_LVNAME;
        char lb[16];
        uint32_t n = 0, k;
        if (pp_ph <= PP_RES) {
            lb[0] = 0;
            mtext(10, 218, &FONT_S, "SOUND CHECK", EO_RGB(176, 138, 230));
        } else if (pp_ph == PP_END) {
            mtext(10, 218, &FONT_S, pp_pass && pp_lvl + 1u < PP_NLVL ? "PLAY: NEXT" : pp_pass ? "PLAY: AGAIN" : "PLAY: RETRY", EO_RGB(185, 176, 255));
        } else {
            lb[n++] = 'L'; lb[n++] = 'V';
            if (pp_lvl >= 9u) { lb[n++] = '1'; lb[n++] = (char)('0' + pp_lvl - 9u); } else lb[n++] = (char)('1' + pp_lvl);
            lb[n++] = ' ';
            for (k = 0; NM[pp_lvl][k] && n < 15u; k++)
                lb[n++] = NM[pp_lvl][k];
            lb[n] = 0;
            mtext(text_w(&FONT_S, lb) > 90 ? 7 : 10, 218, &FONT_S, text_w(&FONT_S, lb) > 90 ? lb + 2 : lb, EO_RGB(176, 138, 230));   /* (a long name drops the "LV" so it stays in its box) */
        }
    } else
        mtext(10, 218, &FONT_S, FACES[look_face % EO_LOOK_FACE_N], EO_RGB(176, 138, 230));
    /* the header: P badge, LIVE, viewers on the left, hearts on the right; counts are plain up to 999, then 1K to 99K */
    mrect(0, 0, 240, 38, EO_RGB(30, 15, 44));
    mrect(0, 38, 240, 2, EO_RGB(101, 58, 136));
    {   /* the Pitch logo: a chat bubble with a tail, and a chunky P whose hole is a pink dot (a wink at Twitch's bubble, not a copy) */
        static const uint8_t P6[7] = {0x3E, 0x33, 0x33, 0x3E, 0x30, 0x30, 0x30};
        int32_t r, b;
        mrect(6, 3, 26, 1, PUR);
        mrect(4, 5, 30, 22, PUR);
        mrect(5, 4, 28, 24, PUR);
        mrect(7, 28, 12, 2, PUR);
        mrect(7, 30, 7, 2, PUR);
        mrect(7, 32, 3, 2, PUR);
        for (r = 0; r < 7; r++)
            for (b = 0; b < 6; b++)
                if (P6[r] & (0x20u >> b))
                    mrect(8 + 3 * b, 5 + 3 * r, 3, 3, C_WHITE);
        mrect(14, 8, 6, 6, EO_RGB(250, 50, 99));
    }
    x = 40;
    mrect(x, 6, 66, 26, EO_RGB(250, 50, 99));
    mrect(x + 6, 16, 6, 6, C_WHITE);
    mtext(x + 17, 7, &FONT_M, "LIVE", C_WHITE);
    x += 70;
    look_icon(x, 11, I_VIEW, LIL);
    look_num(buf, pp_on ? pp_view : LOOK_V[look_cnt % 5u]);
    mtext(x + 18, 7, &FONT_M, buf, C_WHITE);
    look_num(buf, pp_on ? pp_hearts : LOOK_H[look_cnt % 5u]);
    x = 236 - text_w(&FONT_M, buf);
    mtext(x, 7, &FONT_M, buf, C_WHITE);
    look_icon(x - 18, 11, I_HEART, EO_RGB(255, 90, 160));
}

static void sel_enter(void)
{
    pp_on = 0;
    ui.state = ST_SELECT;
    sel_cur = set.game == GAME_COPYCAT ? 0u : set.game == GAME_DOGTOR ? 1u : 2u;
    ui.redraw = 1;
}

static void mv_end(void)                                 /* skipped, or done: the music and the effects stop */
{
    uint32_t i;
    eo_smp_halt++;
    mv_wave_t0 = 0;
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    for (i = 0; i < CHORD_VOICES; i++)
        eo_chord_note[i] = -1;
    sel_enter();
}

static void sel_blip(uint32_t key, uint8_t vo)
{
    seq_on = 0;
    mv_sfx(0, 0, 70, key, vo);
    seq_n = 1;
    seq_end = 90;
    eo_seq_start(0, 0);
}

static void sel_move(int32_t d)
{
    int32_t c = clamp((int32_t)sel_cur + d, 0, (int32_t)SEL_N - 1);
    if (c == (int32_t)sel_cur)
        return;
    sel_cur = (uint8_t)c;
    sel_blip(12u + (uint32_t)c * 2u, V_TRI);
    ui.redraw = 1;
}

/* ---------------------------------------------------------------- Simone's introduction --- */
/* A one-time show (per power-on) before Simone Says: a fortune teller who speaks in rhyme until her memory trips her up.
 * The text types a letter at a time with a bubbly blub for each (its pitch from the theme's scale); the down-triangle
 * says the card is done, and a key goes on. A synth theme in the double harmonic scale loops under it; it slows to a stop like a record on the "uh" of card 3, stays silent through cards 4 and 5, and returns on card 6. '~' is e-acute (the font has none; the accent is drawn). */
typedef struct { const char *l[3]; int16_t ev_at; int8_t ev; } sim_card_t;   /* ev: 1 theme starts, -1 the record stops, at this typed letter */
#define SIM_FULL 10u                     /* the first ten cards are the show; the last two are a repeat visit's */
#define SIM_CARDS 12u
static const sim_card_t sim_cards[SIM_CARDS] = {
    {{"Come closer, seeker, hear my call,", "for I see all. I am Simon~.", "I know it all."}, 0, 1},
    {{"Gaze into my crystal bowl,", "into my eyes,", "where your fate and future lies."}, 0, 0},
    {{"I looked three seconds on, and saw", "the fate of every... uh. Hm.", ""}, 57, -1},          /* the music drops out on "uh" */
    {{"It was right here.", "It was a... thing.", "It had a... shape."}, 0, 0},
    {{"Aw shucks... I was doing so well...", "What was I saying?", ""}, 0, 0},
    {{"No matter! Spirits speak in four:", "Drip. Water. Splash. Splish.", ""}, 0, 1},
    {{"Repeat each word, then one word more,", "in order, as I said before.", ""}, 0, 0},
    {{"If I should lose my place, don't fret.", "Remind me. Wait... have we met?", ""}, 0, 0},
    {{"The spirits wait. The hour is near.", "Do... Did you want something, dear?", ""}, 0, 0},
    {{"Now splash on in and make a wish,", "for I am Simon~, the all-knowing", "forgetful fish."}, 0, 0},
    {{"Come closer, seeker, hear my...", "", ""}, 0, 0},               /* a second visit: she starts the speech again */
    {{"Oh. Did I do this part already?", "...Yes? Okay. Carry on.", ""}, 0, 0},
};
static const uint8_t SIM_SCALE[8] = {0, 1, 4, 5, 7, 8, 11, 12};   /* the double harmonic scale, from A */
static const sim_card_t *sim_set = sim_cards;           /* the cards being shown: her introduction, or a level-up's */
static uint8_t sim_up_mode;              /* the cards are a level-up's: the end starts the new level */
static const sim_card_t sim_up_cards[SIMON_LEVELS - 1u][5] = {
    {
        {{"Level two! Simon~ sees you glow.", "Simon~ knew you'd pass. ...She knew.", ""}, 0, 1},
        {{"Your eyes grow heavy. Sleep is near.", "I had a dark premonition... a...", "a tabby... uh. Hm."}, 82, -1},
        {{"No matter! Drowsy or bright,", "we'll play till stars say good night.", ""}, 0, 1},
    },
    {
        {{"Level three! Simon~ spots a gem.", "The spirits clap. Simon~ claps too.", ""}, 0, 1},
        {{"The crystal ball may call. Don't fall.", "I had a dark premonition... a...", "a van... a stranger... uh. Hm."}, 96, -1},
        {{"Blue and bubbly, words alone.", "Hold your breath. Make them your own.", ""}, 0, 1},
    },
    {
        {{"Level four! Come, ask for more.", "A star pupil, I adore!", ""}, 0, 1},
        {{"I may lose my place. Keep your pace.", "I had a dark premonition... a...", "a ghost in a bowl... uh. Hm. Me."}, 92, -1},
        {{"If I forget, don't fret.", "Just wait, and I'll remember yet.", ""}, 0, 1},
    },
    {
        {{"Level five! Simon~ feels you thrive!", "The spirits hum. Simon~ hums along.", ""}, 0, 1},
        {{"Some notes are shy. Use your eye.", "I had a dark premonition... a...", "a raccoon in a trench coat... uh. Hm."}, 98, -1},
        {{"Read the words, my sweet.", "Drip, water, splash, repeat.", ""}, 0, 1},
        {{"Another firmware calls your name,", "a drum machine, a different game?", ""}, 0, 0},
        {{"But darling, none will help your ear", "like Simon~, so stay right here.", ""}, 0, 1},
    },
    {
        {{"Level six! Oh, what a mix!", "Simon~ taught the spirits the tricks.", ""}, 0, 1},
        {{"My riddles say how to play today.", "I had a dark premonition... a...", "a dog... in scrubs... uh. Hm."}, 90, -1},
        {{"Listen close, my dear.", "The riddle makes it clear.", ""}, 0, 1},
        {{"Simon~ lives in a bowl in the FM-1...", "A box of whimsy, a box of fun.", ""}, 0, 0},
        {{"The best firmware? Simon~ once knew.", "Too many to remember,", "Simon~ doesn't have a clue."}, 0, 1},
    },
    {
        {{"Level seven! Simon~ is in heaven!", "Even her crystal says you're clever.", ""}, 0, 1},
        {{"I'll dim the lights. Ears take flight.", "I had a dark premonition... a...", "a speaker... that talks... uh. Hm."}, 100, -1},
        {{"Close your eyes. Don't be shy.", "Your ears will see them passing by.", ""}, 0, 1},
    },
    {
        {{"Level eight! The final gate!", "Darling, Simon~ knew you'd be worth it.", ""}, 0, 1},
        {{"All my tricks, in any weather.", "I had a dark premonition... a...", "a low, dark root... uh. Hm. Coming."}, 85, -1},
        {{"Another firmware calls your name,", "a synth, a sampler... all the same...", ""}, 0, 0},
        {{"No, wait. It isn't. Come back, my dear,", "only I, Simon~, will train your ear.", ""}, 0, 0},
        {{"Do too well, and the spirits yell!", "You'll be fine. ...Probably. Farewell.", ""}, 0, 1},
    },
};
static uint8_t sim_card, sim_hi, sim_music, sim_ev_done;   /* the card now, and the one the show ends after */
static uint32_t sim_t0, sim_stop_t;
static uint16_t sim_typed_last;

static uint32_t sim_len(const sim_card_t *c)             /* the letters in a card: its lines joined by one pause character */
{
    uint32_t i, n = 0;
    for (i = 0; i < 3u; i++)
        if (c->l[i][0])
            n += (uint32_t)eo_strlen(c->l[i]) + (i < 2u && c->l[i + 1u][0] ? 1u : 0u);
    return n;
}

static char sim_at(const sim_card_t *c, uint32_t k)      /* the k-th letter of the card (a line break is a space) */
{
    uint32_t i, n;
    for (i = 0; i < 3u; i++) {
        n = (uint32_t)eo_strlen(c->l[i]);
        if (k < n)
            return c->l[i][k];
        k -= n;
        if (i < 2u && c->l[i + 1u][0]) {
            if (k == 0u)
                return ' ';
            k--;
        }
    }
    return 0;
}

static uint32_t sim_typed(const sim_card_t *c, uint32_t el)   /* how many letters are out after el ms: a stop at each pause */
{
    uint32_t k = 0, t = 0, n = sim_len(c);
    while (k < n) {
        char ch = sim_at(c, k), nx = sim_at(c, k + 1u), pv = k ? sim_at(c, k - 1u) : 0;
        uint32_t d = 40u;
        if (ch == '.')
            d = (pv == '.' || nx == '.') ? 170u : 260u;
        else if (ch == ',' || ch == ':')
            d = 200u;
        else if (ch == '!' || ch == '?')
            d = 280u;
        if (t + d > el)
            break;
        t += d;
        k++;
    }
    return k;
}

static void sim_theme_start(uint32_t spin)                        /* the loop: a droning A, a hollow fifth, a bell playing the scale */
{
    uint32_t i;
    static const uint8_t arp[24] = {0, 1, 4, 5, 7, 5, 4, 1,   7, 8, 11, 12, 11, 8, 7, 5,   4, 5, 7, 8, 7, 5, 4, 1};
    seq_on = 0;
    for (i = 0; i < 24u; i++)
        mv_sfx(i, i * 300u, 270u, 16u + arp[i], V_BELL);
    seq_n = 24;
    seq_end = 24u * 300u + 300u;
    eo_seq_start(0, 0);
    eo_drone_set(45, 0.9f);
    eo_chord_note[0] = 57;
    eo_chord_note[1] = 64;
    if (spin)
        eo_rec_up++;
    else
        eo_rec_go++;
    sim_music = 1;
}

static void sim_music_off(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    voice_fx = 0xFFu;
    eo_drone_note = -1;
    eo_chord_note[0] = eo_chord_note[1] = -1;
    eo_rec_go++;
    sim_music = 0;
}

static void sim_enter(uint32_t again)
{
    sim_set = sim_cards;
    sim_up_mode = 0;
    sim_card = again ? SIM_FULL : 0u;
    sim_hi = again ? SIM_CARDS : SIM_FULL;
    sim_t0 = plat_ms();
    sim_typed_last = 0;
    sim_ev_done = 0;
    sim_music = 0;
    ui.state = ST_SIMONE;
    ui.redraw = 1;
}

static void sim_enter_up(void)           /* a level is done: she tells you what is new, over the theme, a card at a time */
{
    uint32_t ly = eo_level();
    sim_set = sim_up_cards[ly - 2u];
    sim_up_mode = 1;
    sim_card = 0;
    for (sim_hi = 3; sim_hi < 5u && sim_set[sim_hi].l[0]; sim_hi++)
        ;
    sim_t0 = plat_ms();
    sim_typed_last = 0;
    sim_ev_done = 0;
    sim_music = 0;
    ui.state = ST_SIMONE;
    ui.redraw = 1;
}

static void sim_end(void)
{
    sim_music_off();
    if (sim_up_mode) {                   /* on to the new level */
        sim_up_mode = 0;
        sim_set = sim_cards;
        eo_start_game();
        return;
    }
    ans_len = 0;
    ui.text = TX_READY;
    ui.state = ST_READY;
    ui.say[0] = 0;
    ui.redraw = 1;
}

static void sim_tick(uint32_t now)                       /* the typing's blubs, the card's music cue, the theme's loop */
{
    const sim_card_t *c = &sim_set[sim_card];
    uint32_t n = sim_typed(c, now - sim_t0);
    if (n != sim_typed_last) {
        if (n > sim_typed_last && sim_at(c, n - 1u) != ' ') {
            eo_blub_note = 57 + 12 + SIM_SCALE[(n * 3u + sim_card) % 8u] + ((n & 4u) ? 12 : 0);
            eo_blub_trig++;
        }
        sim_typed_last = (uint16_t)n;
    }
    if (c->ev && !sim_ev_done && n >= (uint32_t)c->ev_at && (sim_card > 0u || now - sim_t0 > 480u)) {   /* (card 1 lets the choosing chime finish first) */
        sim_ev_done = 1;
        if (c->ev > 0) {
            sim_theme_start(sim_card > 0u);              /* card 1 starts at full speed; card 6 spins up from low */
        } else if (sim_music == 1) {
            sim_music = 2;                               /* the record slows to a stop */
            sim_stop_t = now;
            eo_rec_stop++;
        }
    }
    if (sim_music == 2 && now - sim_stop_t > 800u) {     /* silent now; keep it so until card 6 */
        sim_music_off();
        sim_music = 3;
    }
    if (sim_music == 1 && !seq_on)
        sim_theme_start(0u);
}

static void sim_next(uint32_t now)
{
    if (sim_card + 1u >= sim_hi) {
        sim_end();
        return;
    }
    sim_card++;
    sim_t0 = now;
    sim_typed_last = 0;
    sim_ev_done = 0;
    ui.redraw = 1;
}

static void sim_key(uint32_t now)                        /* a key: finish the line, or go on to the next card */
{
    const sim_card_t *c = &sim_set[sim_card];
    if (sim_typed(c, now - sim_t0) < sim_len(c))
        sim_t0 = now - 60000u;
    else
        sim_next(now);
}

static void sim_line(int32_t y, const char *s, uint32_t n, uint16_t col)   /* one line, typed up to n letters; '~' is e-acute */
{
    char full[48], part[48];
    uint32_t i, len = (uint32_t)eo_strlen(s);
    int32_t x0;
    const felucca_font_t *f = &FONT_S;
    for (i = 0; i < len && i < 47u; i++)
        full[i] = s[i] == '~' ? 'e' : s[i];
    full[i] = 0;
    if (text_w(&FONT_S, full) > 222)                     /* too wide for the screen: the smaller font, never cut off */
        f = &FONT_XS;
    x0 = 10;                                             /* every line from the same left edge, like a typewriter */
    if (n > len)
        n = len;
    for (i = 0; i < n && i < 47u; i++)
        part[i] = full[i];
    part[i] = 0;
    mtext(x0, y, f, part, col);
    for (i = 0; i < n; i++)
        if (s[i] == '~') {
            char pre[48];
            uint32_t j;
            int32_t ex;
            for (j = 0; j < i; j++)
                pre[j] = full[j];
            pre[j] = 0;
            ex = x0 + text_w(f, pre) + text_w(f, "e") / 2;
            mrect(ex, y + 1, 2, 1, col);
            mrect(ex - 1, y + 2, 2, 1, col);
        }
}

static void sim_scene(uint32_t now)
{
    const sim_card_t *c = &sim_set[sim_card];
    uint32_t el = now - sim_t0, n = sim_typed(c, el), tot = sim_len(c), i, used = 0;
    int32_t bob = ((now / 500u) & 1u) ? 2 : 0;
    mrect(0, 0, 240, 150, EO_RGB(22, 10, 40));
    for (i = 0; i < 14u; i++) {                          /* stars, twinkling */
        int32_t sx = (int32_t)((i * 53u + 17u) % 236u), sy = (int32_t)((i * 37u + 9u) % 140u);
        if (((now / 260u) + i) % 6u)
            mrect(sx, sy, 2, 2, EO_RGB(120, 100, 170));
    }
    cast_paint(0u, (n < tot && ((now / 120u) & 1u)) ? 1u : 0u, 24, 6 + bob, 2, 1);   /* the goldfish, mouth moving while she talks */
    mrect(0, 150, 240, 90, C_BLACK);
    mrect(0, 150, 240, 2, EO_RGB(120, 100, 170));
    for (i = 0; i < 3u; i++) {
        uint32_t len = (uint32_t)eo_strlen(c->l[i]);
        if (!len)
            continue;
        sim_line(158 + (int32_t)i * 19, c->l[i], n > used ? n - used : 0u, C_WHITE);
        used += len + (i < 2u && c->l[i + 1u][0] ? 1u : 0u);
    }
    if (n >= tot && ((now / 450u) & 1u)) {               /* the card is done: a solid down-triangle says go on */
        int32_t r;
        for (r = 0; r < 6; r++)
            mrect(224 + r, 222 + r, 12 - 2 * r, 1, C_AMB);
    }
}

#include "text/eo_van_game.h"
#include "text/eo_wn_game.h"                  /* Wrong Note: the hedgehog inspector */
#include "text/eo_cd_game.h"                  /* Chord Detective: the raccoon */
#include "text/eo_tt_game.h"                  /* Tuna Tuner: the bear */
#include "text/eo_bs_game.h"                  /* Beep Sweep: the crab beachcomber */
#include "text/eo_ts_game.h"                  /* Tweet Sheet: the birds */
#include "text/eo_te_game.h"                  /* Transpose Echo: the goat */

/* the games whose words are in the resource region (gen_text.py FILES): without it they cannot run (the select says ART NOT INSTALLED) */
#define EO_NEEDS_TEXT(st) ((st) == ST_VAN || (st) == ST_WN || (st) == ST_CD || (st) == ST_TT || (st) == ST_BS || (st) == ST_TS || (st) == ST_TE)

static void sel_go(void)
{
    int32_t g = sel_game[sel_cur];
    if (g < 0 || (!eo_res_ok() && (g == SEL_VAN || g == SEL_WN || g == SEL_CD || g == SEL_TT || g == SEL_BS || g == SEL_TS || g == SEL_TE))) {   /* not made yet, or its words are missing: a small wah-wah */
        seq_on = 0;
        mv_sfx(0, 0, 140, 12, V_TRI);
        mv_sfx(1, 150, 260, 7, V_TRI);
        seq_n = 2;
        seq_end = 420;
        eo_seq_start(0, 0);
        return;
    }
    eo_drone_set(-1, 0.0f);
    seq_on = 0;                                          /* the choosing chime: a rising fifth, G3 then D4, in the soft triangle voice */
    mv_sfx(0, 0, 130, 2, V_TRI);
    mv_sfx(1, 120, 330, 9, V_TRI);
    seq_n = 2;
    seq_end = 470;
    eo_seq_start(0, 0);
    if (g == SEL_VAN) {                                  /* Van's hangout is not one of the three games: its own state */
        van_enter();
        return;
    }
    if (g == SEL_WN) {                                   /* Wrong Note: its own state */
        wn_enter();
        return;
    }
    if (g == SEL_CD) {                                   /* Chord Detective: its own state */
        cd_enter();
        return;
    }
    if (g == SEL_TT) {                                   /* Tuna Tuner: its own state */
        tt_enter();
        return;
    }
    if (g == SEL_BS) {                                   /* Beep Sweep: its own state */
        bs_enter();
        return;
    }
    if (g == SEL_TS) {                                   /* Tweet Sheet: its own state */
        ts_enter();
        return;
    }
    if (g == SEL_TE) {                                   /* Transpose Echo: its own state */
        te_enter();
        return;
    }
    if (g == SEL_PITCH) {                                /* Pitch Please, in development: the stream screen and the prototype */
        look_enter();
        pp_enter();
        return;
    }
    if (g != (int32_t)set.game) {
        set.game = (uint8_t)g;
        set_dirty = 1;
    }
    eo_voice_sync();
    ans_len = 0;
    ui.text = TX_READY;
    ui.state = ST_READY;
    ui.say[0] = 0;
    if (g == GAME_DOGTOR)
        dogtor_say(DS_READY, 0, 2200u);
    if (g == GAME_SIMON) {                               /* Simone introduces herself; after the first time she starts to, and remembers */
        sim_enter(eo_sim_seen);
        eo_sim_seen = 1;
        return;
    }
    if (g == GAME_COPYCAT && !eo_cat_seen) {             /* the cat introduces itself, once a power-on */
        eo_cat_seen = 1;
        ui.state = ST_INTRO;
        ui.ctl_page = 0;
    }
    ui.redraw = 1;
}

#define SEL_BPM8 188u                                    /* the select's pulse: eighth notes at 94 bpm (319 ms) */
static const char *const sel_desc[SEL_N][2] = {
    {"Meow sings a melody. You play it back.", "Be careful, he's judgmental!"},
    {"Help Dr. Diggie Diagnose the Chord", "Major, minor, or something worse?"},
    {"Simon~ says. You play it back.", "She's a goldfish. She forgot already."},
    {"Van's place. Hang out a while.", "Name the notes. Eventually."},
    {"SpeakHer asks. You play the root.", "IN DEVELOPMENT"},
    {"One note changed. Which one?", "He will be inspecting today."},
    {"Hear the chords. Pin them to his board.", "Question everything."},
    {"Turn the knob till his line is in tune.", "He's sorry. About everything."},
    {"Hear the tone. Dig when it comes back.", "Everything is energy, man."},
    {"Read the birds on the wires. Play them.", "A dog, a fish and a horse. Allegedly."},
    {"He sings it up a fourth. Spot him.", "Never skips leg day. Or yodel day."},
};

static void sel_arrow(int32_t x, int32_t cy, int left, uint16_t c)
{
    int32_t r;
    for (r = -8; r <= 8; r++) {
        int32_t a = r < 0 ? -r : r;
        mrect(left ? x + a : x, cy + r, 10 - a, 1, c);
    }
}

static void sel_scene(uint32_t now)                      /* one game at a time, full screen */
{
    uint32_t i;
    uint32_t qph = now % 638u;                           /* a quarter note at 94 bpm: the bounce, eased, no frame flips */
    int32_t k, sh = (int32_t)(now / 5u % 48u), bob = (int32_t)((638u - qph) * (638u - qph) * 5u / (638u * 638u)), cur = sel_game[sel_cur];
    const eo_char_t *c = &eo_chars[sel_ch[sel_cur]];
    uint16_t a = cur >= 0 ? EO_RGB(c->r, c->g, c->b) : EO_RGB(120, 120, 150);
    for (k = -2; k < 11; k++)                            /* the pinstripes, in the game's colour */
        mrect(k * 24 + sh, 0, 24, 240, (k & 1) ? mv_scale(a, 3u) : mv_scale(a, 2u));
    if (cur == GAME_COPYCAT)
        cast_paint(EO_CAST_CAT, 0u, 24, 30 + bob, 2, 1);
    else if (cur == GAME_DOGTOR)
        dog_paint_sc(DOG_LISTEN, 72, 30 + bob, 2, 1);
    else if (cur == GAME_SIMON)                          /* Simone is the goldfish */
        cast_paint(0u, 0u, 24, 30 + bob, 2, 1);
    else if (cur == SEL_VAN)                             /* Van, here for the snacks */
        cast_paint(2u, 0u, 24, 30 + bob, 2, 1);
    else if (cur == SEL_WN)                              /* the hedgehog, with his clipboard (he does not bounce) */
        cast_paint(6u, 0u, 24, 30, 2, 1);
    else if (cur == SEL_CD)                              /* the raccoon: he bounces twice as fast (he is wired) */
        cast_paint(3u, 0u, 24, 30 + (int32_t)((now / 319u) & 1u) * 2, 2, 1);
    else if (cur == SEL_TT)                              /* the bear, with his rod: a slow, heavy bob */
        cast_paint(5u, 0u, 24, 30 + bob / 2, 2, 1);
    else if (cur == SEL_BS)                              /* the crab: he sways a little, side to side (he is in no hurry) */
        cast_paint(4u, 0u, 24 + bob - 2, 30, 2, 1);
    else if (cur == SEL_TS)                              /* the birds: they sing on every other beat */
        cast_paint(7u, (now / 638u) & 1u, 24, 30 + bob, 2, 1);
    else if (cur == SEL_TE)                              /* the goat: a squat on every beat (he is always training) */
        cast_paint(8u, 0u, 24, 30 + bob * 2, 2, 1);
    else if (cur == SEL_PITCH && eo_res_ok()) {          /* SpeakHer, the listener: the painted body and her idle face, a bit smaller to fit */
        int32_t ox = 120 - EO_LOOK_BODY_W * 4 / 10, oy = 30 + bob;
        look_pal = EO_LOOK_BODY_PAL;
        spr_rx = 120;
        spr_ry = oy + 64;
        spr_rc = 256;
        spr_rs = 0;
        spr_paint_rot(look_px_body, EO_LOOK_BODY, EO_LOOK_BODY_W, EO_LOOK_BODY_H, ox, oy, 4, 5);
        spr_paint_rot(look_px_face, EO_LOOK_FACE + EO_LOOK_FACE_OFF0, EO_LOOK_FACE_W, EO_LOOK_FACE_H, ox + EO_LOOK_FACE_X * 4 / 5, oy + EO_LOOK_FACE_Y * 4 / 5, 4, 5);
        mdisc(ox + EO_LOOK_IX * 4 / 5, oy + EO_LOOK_IY * 4 / 5, 3, EO_RGB(249, 151, 0));
    }
    else
        mctext(70 + bob, &FONT_L, "?", C_WHITE);
    if (!eo_res_ok() && cur >= 0) {                      /* the art is in the resource region and this FM-1 does not hold it */
        mrect(20, 64, 200, 56, C_BLACK);
        mctext(74, &FONT_S, "ART NOT INSTALLED", C_WHITE);
        mctext(94, &FONT_XS, "Run the install tool again", C_GRAY);
    }
    mrect(0, 0, 240, 28, C_BLACK);                       /* the header: the game */
    mgame(5, &FONT_B, cur >= 0 ? c->game : "COMING SOON", a);
    if (set.pad & 1u)
        mtext(4, 8, &FONT_XS, "DEBUG", C_AMB);
    mrect(0, 176, 240, 64, C_BLACK);                     /* the footer: who, what, where */
    for (i = 0; i < SEL_N; i++)                          /* the page dots */
        mrect(120 - (int32_t)SEL_N * 6 + 3 + (int32_t)i * 12, 180, 9, 5, i == sel_cur ? C_WHITE : sel_game[i] >= 0 ? C_GRAY : C_LINE);
    mctext(190, &FONT_S, cur >= 0 ? c->cap : "THE MYSTERY", C_AMB);
    mctext(207, &FONT_XS, sel_desc[sel_cur][0], C_WHITE);
    mctext(222, &FONT_XS, sel_desc[sel_cur][1], C_GRAY);
    {                                                    /* the arrows: turn PRESETS for another game */
        int32_t nudge = bob / 2;
        sel_arrow(6 - nudge, 100, 1, sel_cur > 0u ? C_WHITE : C_LINE);
        sel_arrow(224 + nudge, 100, 0, sel_cur < SEL_N - 1u ? C_WHITE : C_LINE);
    }
}

/* ---- Simone Says: the screen. The sequence is a row of word bubbles (the mnemonic: DRIP WATER SPLASH SPLISH, one per
 * note); on your turn they pop oldest first, a goldfish's memory, and you play it back before it is gone. */
static const char *const SIM_WORD[4] = {"DRIP", "WATER", "SPLASH", "SPLISH"};
static const uint16_t SIM_COL[4] = {EO_RGB(90, 170, 255), EO_RGB(80, 220, 170), EO_RGB(255, 214, 80), EO_RGB(255, 120, 180)};
static uint32_t sim_gap_n(uint32_t now)                  /* the letters of her pause line that are out so far */
{
    uint32_t t = now - sim_gap_t0;
    if (t < 250u)
        return 0;
    return sim_cameo && t >= 3200u ? (t - 3200u) / 50u + 1u : (t - 250u) / (sim_cameo ? 50u : 55u) + 1u;
}
static void sim_game_tick(uint32_t now)                  /* a frame about every 33 ms, for the goldfish's bob */
{
    static uint32_t last_fr;
    {
        static uint8_t mi;                   /* the wrong-note sound: three falling bass plucks */
        static const int8_t fall[3] = {52, 48, 43};
        if (ui.state == ST_MISS && set.game == GAME_SIMON) {
            if (mi < 3u && now - sim_miss_t0 >= mi * 210u) {
                eo_bass_note = fall[mi];
                eo_bass_vel = 1.0f;
                eo_bass_trig++;
                mi++;
            }
        } else {
            mi = 0;
        }
    }
    if (now / 33u != last_fr) {
        last_fr = now / 33u;
        ui.redraw = 1;
        if (ui.state == ST_GAP) {            /* her pause line types itself out, a bubble a letter */
            uint32_t n = sim_gap_n(now);
            if (SIM_READ && sim_full && !sim_cameo) {    /* the pause lasts until the line is typed out and has been on screen long enough to read */
                uint32_t need = sim_gap_t0 + 250u + 55u * (uint32_t)eo_strlen(sim_full) + 2200u;
                if (gap_until < need)
                    gap_until = need;
            }
            if (n < sim_typed_n)
                sim_typed_n = 0;             /* (the second beat of a cameo starts the typing again) */
            if (n > sim_typed_n) {
                eo_blub_note = 57 + 12 + SIM_SCALE[(n * 3u) % 8u] + ((n & 4u) ? 12 : 0);
                eo_blub_trig++;
            }
            sim_typed_n = n;
        }
        if (sim_in_preroll()) {
            uint32_t ph = seq_pos % 900u, tri = ph < 450u ? ph : 900u - ph;      /* the push has a sound: a low hum that climbs as she nears */
            lights();                        /* the dazzle moves with no input */
            eo_drone_set(KEY_NOTE0 + (int32_t)ROOT_MIN - 12 + (int32_t)(tri / 45u), 0.35f);
            sim_push_snd = 1;
        } else if (sim_push_snd) {
            sim_push_snd = 0;
            eo_drone_set(-1, 0.0f);
        }
        {   /* a lapse has its own sounds: the intro's record slowing to a stop on "...uh.", a drooping blub on "Where was I?", a bright blub when she remembers */
            static uint8_t fi;
            static const uint16_t ft_t[2] = {0, 1800};
            static const uint8_t ft_n[2] = {74, 67};
            if (ui.state == ST_LISTEN && seq_on && sim_gap_len && seq_pos >= sim_gap_at) {
                uint32_t d = seq_pos - sim_gap_at;
                if (sim_gap_stall) {
                    uint32_t want = d >= ft_t[1] ? 2u : 1u;
                    while (fi < want) {
                        eo_blub_note = ft_n[fi];
                        eo_blub_trig++;
                        fi++;
                    }
                } else {
                    if (fi < 1u) {                   /* the music (a low drone and a fifth) starts... */
                        eo_rec_go++;
                        eo_drone_set(45, 0.7f);
                        eo_chord_note[0] = 57;
                        eo_chord_note[1] = 64;
                        fi = 1;
                    }
                    if (fi < 2u && d >= 150u) {      /* ...and slows down like a record, in a long groan */
                        eo_rec_stop++;
                        fi = 2;
                    }
                    if (fi < 3u && d >= 1000u) {     /* silent again */
                        eo_drone_set(-1, 0.0f);
                        eo_chord_note[0] = eo_chord_note[1] = -1;
                        eo_rec_go++;
                        fi = 3;
                    }
                    if (fi < 4u && d >= 1300u) {     /* "Where was I?" */
                        eo_blub_note = 62;
                        eo_blub_trig++;
                        fi = 4;
                    }
                }
                if (seq_pos >= sim_gap_at + sim_gap_len && fi < 8u) {     /* she remembers */
                    eo_blub_note = 88;
                    eo_blub_trig++;
                    fi = 8u;
                }
            } else {
                fi = 0;
            }
        }
        {   /* Meow's cameo purrs while he sits by the bowl (the second beat) */
            uint32_t pt = now - sim_gap_t0;
            uint8_t want = (uint8_t)(ui.state == ST_GAP && sim_cameo && pt >= 3200u && pt < 6000u && !seq_on);
            if (want) {
                voice_fx = V_PURR;
                voice_note = KEY_NOTE0 + (int32_t)ROOT_MIN - 12;
                sim_purr_on = 1;
            } else if (sim_purr_on) {
                sim_purr_on = 0;
                voice_note = -1;
                voice_fx = 0xFFu;
            }
        }
    }
}

/* the screen: Simone owns the top left, big; her quips are the top right (she speaks in rhyme until her memory trips her);
 * the keys are pushed to the bottom: C D E G big, in their colours, with the unused keys between them dim for parity. The
 * key that sounds (or that you hold) fills with its colour and its word sits on it. The numbers live in the header. The keys
 * run from the middle band down into the foot, so they are painted twice, each time with its own top edge. */
static void sim_key_label(int32_t x, int32_t w, int32_t y, const char *s, uint16_t c)
{
    cv_text(x + (w - text_w(&FONT_XS, s)) / 2, y, &FONT_XS, s, c);
}

static uint16_t sim_hue(uint32_t p)       /* a rainbow, p 0..255 */
{
    uint32_t r, g, bl, ph = (p & 255u) * 6u, seg = ph >> 8, f = ph & 255u;
    r = seg == 0u ? 255u : seg == 1u ? 255u - f : seg == 2u ? 0u : seg == 3u ? 0u : seg == 4u ? f : 255u;
    g = seg == 0u ? f : seg == 1u ? 255u : seg == 2u ? 255u : seg == 3u ? 255u - f : 0u;
    bl = seg == 2u ? f : seg == 3u ? 255u : seg == 4u ? 255u : 0u;
    return EO_RGB(r, g, bl);
}

static void sim_keys(int32_t y0)         /* y0: where the keys' top edge is, in this band (negative: above it) */
{
    static const uint8_t WH[5] = {7, 9, 11, 12, 14};         /* C D E F G */
    static const uint8_t BA[3] = {0, 1, 3};                  /* the white key each follows */
    uint32_t i, bright, mid, dim;
    key_levels(&bright, &mid, &dim);
    for (i = 0; i < 5u; i++) {                               /* the white keys */
        int32_t x = SIM_KX + (int32_t)i * SIM_KP;
        uint32_t k = WH[i], ix = simon_word_ix(k - SIMON_BASE);
        int play = (k != 12u);                               /* F is not in play */
        int lit = play && (int)((bright >> k) & 1u);
        uint16_t c = !play ? C_LINE : lit ? SIM_COL[ix] : mv_scale(SIM_COL[ix], 2u);
        if (sim_in_preroll()) {              /* the dazzle: a rainbow rolls over every key, one at a time brighter */
            uint32_t t = seq_pos, on = ((t / 110u) + i) % 5u == 2u;
            c = mv_scale(sim_hue((t / 5u + i * 50u) & 255u), on ? 8u : 3u);
            lit = (int)on;
        }
        cv_rect(x, y0, 44, 90, c);
        if (lit)
            cv_rect(x, y0, 44, 3, C_WHITE);                  /* a bright rim: it is the one */
        if (play)
            sim_key_label(x, 44, y0 + 74, SIM_WORD[ix], lit ? C_BLACK : mv_scale(SIM_COL[ix], 5u));
    }
    for (i = 0; i < 3u; i++)                                 /* the black keys: never in play, so dark */
        {   /* a real black key: from the top edge down, a near-black body with a thin lighter edge so it never reads as a hole */
            int32_t bx = SIM_KX + ((int32_t)BA[i] + 1) * SIM_KP - 15;
            cv_rect(bx - 1, y0, 28, 55, C_GRAY);
            cv_rect(bx, y0, 26, 54, EO_RGB(10, 10, 16));
        }
}

static const char *const sim_praise[8] = {      /* after a round with a trick: she is delighted with you */
    "You saw right through my trick! My, aren't you quick!", "Brilliant, darling! Even the spirits gasped. ...I knew. Obviously.",
    "The spirits swoon! You're in tune!", "Through every wobble, you did not hobble. Marvelous!",
    "Stunning, my sweet! Not a single missed beat!", "Simon~ tried to trick you, dear. You laughed. Simon~ is impressed. And a bit scared.",
    "Oh, you magnificent creature. The crystal bows to you.", "A flawless feat! You are a treat. Come, take a seat!"};
static const char *const sim_gap_say[8] = {
    "Simon~ sees a star, darling. Oh... it's you! There you are!", "The cards adore you, dear. Simon~'s fee is near.",
    "The crystal clears... I see... me! Hello!",             "Oh sweet one, you have the gift. Simon~ is swept! Let's lift!",
    "My palm says the next note is... a note.",              "Behold, my love, a longer chain! Do not complain.",
    "Simon~ is getting a message from the spirits. It says... blub.", "Stay close, darling. Simon~ has a feeling. ...Or a snack. Same thing."};
static char sim_buf[96];
static const char *sim_full;            /* the whole of a line being typed: the card is sized for it, so it never grows or changes font as it types */
static const char *sim_typed_text(const char *full, uint32_t n)   /* the first n letters of a line */
{
    uint32_t i;
    for (i = 0; i < n && full[i] && i < 94u; i++)
        sim_buf[i] = full[i];
    sim_buf[i] = 0;
    return sim_buf;
}
static const char *sim_quip(uint32_t tx)                     /* what she says: rhyme, until she loses it */
{
    uint32_t lv = eo_level(), now = plat_ms();
    sim_alert = 0;
    sim_full = 0;
    if (ui.state == ST_WISH || (ui.state == ST_READY && ui.text == TX_OVER)) {   /* you have angered the spirits */
        static const char *const talk[6] = {"The fates willed this upon you, darling. Be at peace.",
                                            "Simon~ foresaw a wrong note. ...Just now. Truly.",
                                            "It was written in the stars, my sweet. Smudged, but written.",
                                            "A mistake is only the future arriving early, dear.",
                                            "The spirits whisper: again. They are never cross, darling.",
                                            "Chin up, my love. Tomorrow's stars are kind. ...Did Simon~ say that before?"};
        static char wl[48];
        uint32_t t = now - sim_wish_t0, beat;
        if (t < 3600u) {                     /* the shout, once */
            return "Oh, darling. The fates have spoken.";     /* (a plain line, not a big card) */
        }
        beat = (t - 3600u) / 4200u;          /* then she talks: mostly plain words, the instruction every other beat */
        if (beat & 1u) {
            if (ui.state == ST_WISH) {
                char wn[8];
                sim_alert = 1;
                wl[0] = 0;
                text_cat(wl, "SELECT: A WISH (");
                int_text((int32_t)sim_wishes, wn);
                text_cat(wl, wn);
                text_cat(wl, " LEFT). PLAY: GIVE UP.");
                return wl;
            }
            sim_alert = 1;
            return "Oh, the spirits cry! Press PLAY to try.";
        }
        return talk[(beat / 2u + sim_say_n) % 6u];
    }
    if (ui.state == ST_GAP) {                /* the pause: a line typed out a letter at a time (Meow, now and then) */
        uint32_t n = sim_gap_n(now), t = now - sim_gap_t0;
        if (sim_cameo) {
            sim_full = t < 3200u ? "AHHHH!! MEOW DON'T EAT ME!" : "...wait, who's Meow?";
            return sim_typed_text(t < 3200u ? "AHHHH!! MEOW DON'T EAT ME!" : "...wait, who's Meow?", n);
        }
        {
            const char *g = sim_distract ? sim_praise[sim_say_n & 7u] : sim_gap_say[(ans_len + sim_say_n) & 7u];
            sim_full = g;
            return sim_typed_text(g, n);
        }
    }
    if (ui.state == ST_LISTEN && seq_on) {
        static const char *const fortune[6] = {"Come close, my dear. The spirits are near.", "I see a door. And... one door more.",
                                               "The cards foretell: you'll do quite well, dear.", "A tall dark stranger! ...Oh. It's you, gorgeous.",
                                               "I see a long road... and a short road... and snacks.", "Your aura is... teal! Or a dolphin. Teal."};
        uint32_t g0 = sim_gap_at, g1 = sim_gap_at + sim_gap_len;
        if (now < sim_wish_until) {          /* a wish is being granted */
            sim_alert = 1;
            return sim_wish_peek ? "Listen well. The wish is a spell." : "Your wish is granted. Try again, enchanted.";
        }
        if (sim_angry_pre && sim_pre && seq_pos < sim_pre) {
            sim_alert = 2;
            return seq_pos < sim_pre / 2u ? "THE FATES DEMAND A TWIST!" : "NOW PLAY IT BACKWARDS!";
        }
        if (sim_dark && sim_pre && seq_pos < sim_pre) {
            sim_alert = 1;
            return seq_pos < sim_pre / 2u ? "I'll dim the lights, my darling dear..." : "...but you will hear! TRUST YOUR EARS!";
        }
        if (sim_twice && sim_pre && seq_pos < sim_pre) {
            static const char *const ra[6] = {0, "I double your fortune, the future is nice...", "The omens are nice. I'll say it twice...",
                                              "Ignore the middle, that's the riddle...", "The first note's shy. Let it pass by...", "The last note loves a bow, you know..."};
            static const char *const rb[6] = {0, "...but only if you REPEAT EACH NOTE TWICE!", "...the SECOND note must be played THRICE!",
                                              "...play only the FIRST and the LAST. Be fast!", "...and play all the REST. Do your best!", "...so play it TWICE before you go!"};
            sim_alert = 1;
            return seq_pos < sim_pre / 2u ? ra[sim_rule] : rb[sim_rule];
        }
        if (sim_mute && sim_pre && seq_pos < sim_pre) {
            sim_alert = 1;
            if (sim_mute == 1u)
                return seq_pos < sim_pre / 2u ? "You've used your ears, my dear..." : "...now use your EYES! Watch the words appear!";
            return seq_pos < sim_pre / 2u ? "One note is shy. It makes no sound..." : "...so watch the WORD that floats around!";
        }
        if (sim_sleepy && sim_pre && seq_pos < sim_pre) {
            sim_alert = 1;
            return seq_pos < sim_pre / 2u ? "Your eyes grow heavy, my dear..." : "...sleep... is... near...";
        }
        if (sim_crystal && sim_pre && seq_pos < sim_pre) {
            sim_alert = 1;
            return "Into the crystal ball you fall!";
        }
        if (sim_gap_len && seq_pos >= g0 && seq_pos < g1 + 2000u) {      /* a lapse: the lines that matter, on the big card */
            sim_alert = 1;
            if (sim_gap_stall)
                return seq_pos < g1 ? (seq_pos < g0 + 1800u ? "Hmmmm..." : "On the tip of my fin...") : "Got it!";
            if (seq_pos < g1)
                return seq_pos < g0 + 1200u ? "...uh." : "Where was I?";
            return sim_gap_restart ? "From the top!" : "Ah. Right. Onward.";
        }
        if (sim_pre && seq_pos < sim_pre) {
            if (sim_pre_first) {             /* the first time she does it, she says what it is: a distraction */
                sim_alert = 1;
                return "I'll dazzle you, my dear. Watch the keys, never fear!";
            }
            {
                static const char *const eyes[3] = {"Look deep into my eyes... and be wise.", "Closer, darling... closer... deeper...",
                                                    "You are getting sleepy... no. Wrong game."};
                return eyes[sim_say_n % 3u];
            }
        }
        if (sim_mute)
            return sim_mute == 1u ? "Read the words, darling. Read them." : "Ears... and eyes, my sweet. Both.";
        if (sim_dark)
            return "Eyes closed, ears open, darling. Or the other way round.";
        if (sim_sleepy)
            return "Zzz... listen, darling... zzz...";
        if (lv >= 2u && ans_len >= 3u && !sim_crystal)
            return fortune[(ans_len + lv + sim_say_n) % 6u];     /* one fortune a round, held: read the keys, not her */
    }
    if (ui.state == ST_TURN && sim_twice) {  /* a riddle: say the rule again at the start of your turn */
        static const char *const rt[6] = {0, "EACH NOTE TWICE!", "2ND NOTE THRICE!", "FIRST AND LAST ONLY!", "SKIP THE FIRST NOTE!", "LAST NOTE TWICE!"};
        static const char *const rx[6] = {0, "Each note twice, my dear. Do it nice!", "Note two, three times. Mind the rhymes!",
                                          "Just the ends, my friends. The middle bends.", "The first is shy, my dear. Let it disappear.",
                                          "Last note twice, my dear. Make it clear."};
        if (now - sim_turn_t0 < 3000u) {
            sim_alert = 1;
            return rt[sim_rule];
        }
        return rx[sim_rule];
    }
    if (ui.state == ST_TURN && sim_back) {   /* the angry round: you play it backwards */
        if (now - sim_turn_t0 < 3600u) {
            sim_alert = 2;
            return "BACKWARDS! LAST NOTE FIRST!";
        }
        return "Backwards, dear: last note first. Do your worst!";
    }
    if (ui.state == ST_READY) {
        static const char *const rd[8][3] = {
            {"Press PLAY, darling. Your future's calling.", "Come closer, seeker. The bowl is warm... and so are you.", "Press PLAY, my dear. I see it clear. ...Or is it near?"},
            {"Press PLAY, my love. The stars above approve.", "The spirits hum. They say you're someone. Press PLAY, someone.", "Faster now, darling. Hold on to your fins."},
            {"Shh. The crystal hums. Sometimes... it lends a hand.", "Press PLAY, my sweet. The water's neat.", "Third time's the charm, darling. ...Is it the third?"},
            {"Mind Simon~'s memory, darling. It's a leaky bowl.", "Press PLAY. If Simon~ forgets, don't fret.", "Your turn to shine, my dear. Simon~ will try to stay here."},
            {"Watch my words, my sweet. Your eyes can eat.", "Press PLAY. Some notes may hide away.", "Drip, water, splash... Press PLAY, I'll dash."},
            {"Riddles, darling! Simon~ speaks in rhyme. ...Always. Mostly.", "Listen well, my sweet. The riddle's in the beat.", "Press PLAY. A rule is coming your way."},
            {"The lights may dim. Don't be grim.", "Trust your ears, my dear. The lights may disappear.", "Press PLAY, my sweet. Let's feel the beat."},
            {"Everything at once, my darling. Don't panic. ...I'm panicking.", "The finale, my dear. The end is near.", "One last PLAY, my love. The spirits are above."}};
        if (lv == 1u && sim_say_n == 0u && !set.mode)
            return "Simon~ grants you three wishes, darling. SELECT hears a round again.";
        return rd[(lv < 1u ? 1u : lv > 8u ? 8u : lv) - 1u][sim_say_n % 3u];
    }
    if (tx == TX_WATCH) {
        static const char *const w[5] = {"Come closer, darling. Watch and hear. The fates are near.", "Mmm, listen, love. The spirits sing... a little thing.",
                                         "Eyes on the keys, my dear. Ears wide. The future's inside.", "Hush now, hush. The waters rush. ...What rush?",
                                         "Watch my fin, darling. Now begin."};
        return w[sim_say_n % 5u];
    }
    if (tx == TX_NICE) {
        static const char *const n[4] = {"Splendid, darling! Simon~ knew it. ...Knew what?", "Ooh, you glow! The spirits know.",
                                         "Magnificent! A perfect run. ...Of what, my sweet? Fun.", "Simon~ felt that in her fins. Delicious. Again!"};
        return sim_distract ? sim_praise[(sim_say_n + 3u) & 7u] : n[sim_say_n & 3u];
    }
    if (tx == TX_MISS) {
        static const char *const m[3] = {"Oh, my sweet. The song disappeared. ...How weird!", "Alas, my dear. The note's not here. ...Was it ever near?",
                                         "A sour note. The spirits gloat. ...I'm so sorry. Press PLAY."};
        return m[sim_say_n % 3u];
    }
    {
        static const char *const y[5] = {"Now you play, my lovely. Don't stray.", "Your turn, my sweet. Let's hear the beat.",
                                         "Go on, darling. Show the spirits you're charming.", "Don't think, just feel. Make it real!",
                                         "Play it back, my dear. ...Play what? Oh. That."};
        return y[sim_say_n % 5u];
    }
}

static uint32_t sim_any_lit(void)
{
    uint32_t i, bright, mid, dim;
    key_levels(&bright, &mid, &dim);
    for (i = 0; i < 4u; i++)
        if ((bright >> (SIMON_BASE + simon_level(1)->off[i])) & 1u)
            return 1;
    return 0;
}

static void sim_sprite(uint32_t now, int32_t band_top, int32_t band_h)   /* her, big, over the keys: once per band */
{
    int32_t num = 20, ox, oy, sway = 0, hop = 0, pose = (int32_t)sim_any_lit();
    if (ui.state == ST_LEVELUP) {            /* she is delighted with you: bouncing, eyes wide */
        uint32_t ph = (now / 110u) % 8u;
        hop = (int32_t)(ph < 4u ? ph : 8u - ph) * 4;
        pose = 1;
    }
    if (ui.state == ST_LISTEN && seq_on) {
        if (sim_pre && seq_pos < sim_pre && !sim_sleepy && !sim_twice && !sim_dark && !sim_mute) {  /* the push: she swells toward you and falls back, over and over, eyes wide */
            uint32_t ph = seq_pos % 900u;
            int32_t tri = ph < 450u ? (int32_t)ph : (int32_t)(900u - ph);       /* 0..450..0 */
            num = 20 + sim_env(seq_pos, 0u, sim_pre) * tri * 14 / 450 / 8;
            pose = 1;
            sway = (int32_t)(seq_pos % 900u < 450u ? seq_pos % 450u : 450u - seq_pos % 450u) / 45 - 5;   /* and rocks side to side */
            sway = sway * sim_env(seq_pos, 0u, sim_pre) / 8;
        } else if (sim_gap_len && !sim_gap_stall && seq_pos >= sim_gap_at && seq_pos < sim_gap_at + sim_gap_len) {
            num = 20 - sim_env(seq_pos, sim_gap_at, sim_gap_at + sim_gap_len) * 7 / 8;     /* the lapse: she shrinks back */
        }
    }
    if (sim_mute && ((ui.state == ST_LISTEN && seq_on && seq_pos >= sim_pre) || (ui.state == ST_TURN && now - sim_turn_t0 < 600u))) {
        /* use your eyes: she shrinks away like a mode 7 sprite sliding off to the horizon, then comes back when it is your turn */
        int32_t t = ui.state == ST_LISTEN ? (int32_t)(seq_pos - sim_pre) : 600 - (int32_t)(now - sim_turn_t0);
        num = t >= 600 ? 0 : 20 - t * 20 / 600;
        if (num < 1)
            return;
        sway = (20 - num) / 3;
        hop = (20 - num) * 2;                /* up toward the horizon as she shrinks */
    }
    if (ui.state == ST_MISS && set.game == GAME_SIMON && now - sim_miss_t0 < 650u)
        sway = ((now - sim_miss_t0) / 60u) & 1u ? 7 : -7;     /* a wrong note: she shakes */
    ox = 80 - 6 * num;                       /* the bowl stays centred on the same spot as she swells */
    oy = 76 - (9 * num) / 2;
    mv_oy = band_top;                        /* the sprite painter clips to the band, in the middle band's coordinates */
    mv_h = band_h;
    cast_paint(0u, (uint32_t)pose, ox + sway, oy - hop + (int32_t)((now / 700u) & 1u), num, 8);
}

static int32_t sim_eyes_word(void)       /* a silent note is sounding: its word (0..3), to show big; else -1 */
{
    uint32_t i;
    if (set.game != GAME_SIMON || ui.state != ST_LISTEN || !seq_on || !sim_mute || (sim_pre && seq_pos < sim_pre))
        return -1;
    for (i = 0; i < seq_n; i++)
        if (seq_pos >= seq_at[i] && seq_pos < (uint32_t)seq_at[i] + seq_len[i] && seq_mute[i])
            return (int32_t)simon_word_ix((uint32_t)seq_key[i] - SIMON_BASE);
    return -1;
}

static uint32_t sim_crystal_on(void)     /* the crystal ball is showing: her pre-roll is over and her sequence is playing */
{
    return set.game == GAME_SIMON && ui.state == ST_LISTEN && seq_on && sim_crystal && !(sim_pre && seq_pos < sim_pre);
}

#define SIM_BLUE EO_RGB(18, 52, 160)
static uint8_t sim_mask[32][112];        /* the word's coverage, drawn once at 1x, then painted twice the size, rippling */
static uint32_t sim_mask_w;
static int32_t sim_crystal_word(void)    /* the word that sounds now (0..3), or -1 */
{
    uint32_t i, p = seq_pos;
    int32_t act = -1;
    for (i = 0; i < seq_n; i++)
        if (p >= seq_at[i] && p < (uint32_t)seq_at[i] + seq_len[i])
            act = (int32_t)i;
    return act < 0 ? -1 : (int32_t)simon_word_ix((uint32_t)seq_key[act] - SIMON_BASE);
}
static void sim_crystal_mask(uint32_t w)   /* the canvas is black: draw the word white, keep what it covers */
{
    uint32_t x, y, tw = (uint32_t)text_w(&FONT_L, SIM_WORD[w]);
    tw = tw > 112u ? 112u : tw;
    cv_text(0, 0, &FONT_L, SIM_WORD[w], C_WHITE);
    for (y = 0; y < 32u; y++)
        for (x = 0; x < tw; x++)
            sim_mask[y][x] = (uint8_t)((swap16(cv_px[y * cv_w + x]) >> 5) & 63u);
    sim_mask_w = tw;
}
static void sim_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)   /* a 0..63 over what is there */
{
    uint32_t bg, r, g, b;
    if (x < 0 || x >= (int32_t)cv_w || y < 0 || y >= (int32_t)cv_h || !a)
        return;
    bg = swap16(cv_px[(uint32_t)y * cv_w + (uint32_t)x]);
    r = ((uint32_t)(c >> 11) * a + (bg >> 11) * (63u - a)) / 63u;
    g = ((uint32_t)((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (63u - a)) / 63u;
    b = ((uint32_t)(c & 31u) * a + (bg & 31u) * (63u - a)) / 63u;
    cv_px[(uint32_t)y * cv_w + (uint32_t)x] = swap16((r << 11) | (g << 5) | b);
}
static void sim_crystal_paint(uint32_t now, uint32_t w)   /* the word, doubled, drifting and rippling as if seen through water */
{
    int32_t dy, sx, x0 = (240 - 2 * (int32_t)sim_mask_w) / 2, y0 = 36 + (int32_t)(4.0f * fm_sinf((float)now * 0.003f));
    for (dy = 0; dy < 64; dy++) {
        float ph = 0.2f * (float)dy + (float)now * 0.004f, wv = fm_sinf(ph);
        int32_t off = (int32_t)(3.0f * wv);
        for (sx = 0; sx < (int32_t)sim_mask_w; sx++) {
            uint32_t a = sim_mask[dy / 2][sx];
            if (!a)
                continue;
            sim_blend(x0 + sx * 2 + off + 5, y0 + dy + 5, EO_RGB(6, 20, 90), a * 3u / 4u);    /* the wobbling shadow below it */
        }
    }
    for (dy = 0; dy < 64; dy++) {
        float wv = fm_sinf(0.2f * (float)dy + (float)now * 0.004f);
        int32_t off = (int32_t)(3.0f * wv);
        uint16_t col = wv > 0.92f ? C_WHITE : SIM_COL[w];          /* a glint runs down the word */
        for (sx = 0; sx < (int32_t)sim_mask_w; sx++) {
            uint32_t a = sim_mask[dy / 2][sx];
            if (!a)
                continue;
            sim_blend(x0 + sx * 2 + off, y0 + dy, col, a);
            sim_blend(x0 + sx * 2 + off + 1, y0 + dy, col, a);
        }
    }
}
static void sim_crystal_layer(uint32_t now, int32_t y0, int32_t word)   /* the whole screen, one band of it: bubbles rising and the word */
{
    uint32_t i;
    for (i = 0; i < 10u; i++) {
        int32_t sz = 6 + (int32_t)(i % 3u) * 4;
        int32_t x = 12 + (int32_t)((i * 29u + (i * i * 13u) % 19u) % 210u);
        int32_t y = 250 - (int32_t)((now * (28u + (i % 4u) * 9u) / 1000u + i * 53u) % 280u) - y0;
        cv_rect(x, y, sz, sz, EO_RGB(130, 180, 255));
        cv_rect(x + 1, y + 1, sz - 2, sz - 2, EO_RGB(46, 96, 214));
        cv_rect(x + 2, y + 2, 2, 2, EO_RGB(200, 225, 255));
    }
    if (y0 == 36 && word >= 0)
        sim_crystal_paint(now, (uint32_t)word);
}

/* the level-up scene: she bounces over the keys and says what is new in her own verse, one beat at a time */
static const char *const sim_up_say[SIMON_LEVELS + 1u][3] = {
    {0, 0, 0},
    {0, 0, 0},
    {"Well done, my dear! The future's clear.", "Now faster, faster! Pure disaster.", "Simon~ might forget. Don't fret!"},
    {"Splendid, darling! You listened well. A lovely spell.", "Sometimes Simon~ stalls. The crystal ball may call.", "Late in a level, Simon~ dims the lights."},
    {"A star pupil, I swear! Or luck. Who cares?", "Your ears must lead, my love. Indeed.", "Do too well, and the spirits yell!"},
};
static void sim_up_band(uint32_t now)
{
    uint32_t lv = eo_level(), beat = (now - sim_up_t0) / 4400u, ly;
    const char *q;
    int32_t yb;
    if (beat > 2u)
        beat = 2u;
    ly = lv > SIMON_LEVELS ? SIMON_LEVELS : lv;
    q = sim_up_say[ly][beat] ? sim_up_say[ly][beat] : "Splendid!";
    sim_keys(114);
    sim_sprite(now, 0, 144);
    wrap_dry = 1;
    yb = wrap_text(142, 12, 90, &FONT_B, q, C_WHITE, 20);
    wrap_dry = 0;
    cv_rect(134, 4, 106, yb - 2, C_HI);
    cv_rect(137, 7, 100, yb - 8, C_BLACK);
    wrap_text(142, 12, 90, &FONT_B, q, C_WHITE, 20);
    if (beat >= 2u && ((now / 500u) & 1u))
        cv_text(142, yb + 4, &FONT_XS, "PLAY: ONWARD", C_HI);
}

static void sim_star(int32_t x, int32_t y, uint16_t c)   /* a wish: a little plus-shaped star */
{
    cv_rect(x + 3, y, 3, 9, c);
    cv_rect(x, y + 3, 9, 3, c);
    cv_rect(x + 2, y + 2, 5, 5, c);
}

static void sim_band(uint32_t now)
{
    uint32_t tx = eo_text();
    const char *q;
    sim_keys(114);
    sim_sprite(now, 0, 144);
    if (sim_mute && ui.state == ST_LISTEN && seq_on && seq_pos >= sim_pre)
        return;                              /* use your eyes: she is gone, and only the words show */
    if (ui.state == ST_MISS) {               /* a wrong note: a red card, so it is clear (the fates, not anger) */
        uint32_t t = now - sim_miss_t0;
        uint16_t bc = (t / 120u) & 1u ? EO_RGB(255, 60, 60) : EO_RGB(255, 140, 60);
        cv_rect(64, 6, 112, 22, bc);               /* (a small tag, not a big card) */
        cv_rect(67, 9, 106, 16, C_BLACK);
        ctext(11, &FONT_S, "WRONG NOTE", C_WHITE);
        return;
    }
    if (ui.state == ST_WIN)
        return;                              /* the win lasts a moment: the big NICE! says it, and her line comes in typed, so no line flashes by first */
    q = sim_quip(tx);
    if (sim_alert) {                         /* this one matters: a big card across the screen, its border flashing (red: the spirits are angry) */
        uint16_t bc = sim_alert == 2u ? ((now / 220u) & 1u ? EO_RGB(255, 60, 60) : C_HI) : ((now / 220u) & 1u ? C_HI : C_AMB);
        cv_rect(10, 4, 220, 100, bc);
        cv_rect(14, 8, 212, 92, C_BLACK);
        if (eo_strlen(q) > 27u)
            wrap_text(22, 16, 196, &FONT_B, q, C_WHITE, 24);
        else
            wrap_text(22, 12, 196, &FONT_L, q, C_WHITE, 28);
        return;
    }
    {
        int32_t yb, bx = (ui.state == ST_GAP && sim_cameo) ? 4 : 136;   /* (with Meow in, her card moves to the top left, so his head is not under it) */
        int32_t bw = bx == 4 ? 126 : 102;
        const felucca_font_t *fn = &FONT_B;
        int32_t lh = 20;
        wrap_dry = 1;
        yb = wrap_text(bx + 6, 12, bw - 12, &FONT_B, sim_full ? sim_full : q, C_WHITE, 20);
        if (yb > (bx == 4 ? 60 : 126)) {                      /* a long line: the small font, so none of it is cut off */
            fn = &FONT_S;
            lh = 15;
            yb = wrap_text(bx + 6, 12, bw - 12, fn, sim_full ? sim_full : q, C_WHITE, lh);
        }
        wrap_dry = 0;
        cv_rect(bx, 6, bw, yb - 6, C_BLACK);                  /* her words sit on a black card over her bowl */
        wrap_text(bx + 6, 12, bw - 12, fn, q, (tx == TX_NICE || tx == TX_WATCH || ui.state == ST_GAP) ? C_HI : C_WHITE, lh);
    }
    if (ui.state == ST_GAP && sim_cameo) {   /* Meow drops in, and leaves again: drawn last, over everything */
        uint32_t t = now - sim_gap_t0;
        int32_t in = (int32_t)(t < 600u ? t : 600u), out = t > 5900u ? (int32_t)(t - 5900u) : 0;
        mv_oy = 0;
        mv_h = 144;
        spr_flip = 1;                        /* he faces the bowl */
        cast_paint(EO_CAST_CAT, 1u, 240 - in * 170 / 600 + out * 170 / 700, 4, 16, 8);
        spr_flip = 0;   /* as big as the bowl: he looms */
    }

}

static uint8_t sim_dream;                /* this frame is the sleepy screen: gray-blue, rippling like a sine wave running down it */
static void sim_dream_post(int32_t y0, uint32_t now)   /* tint the band just drawn and shear each row sideways by a travelling sine wave */
{
    static uint16_t row[240];
    uint32_t x, y;
    for (y = 0; y < cv_h; y++) {
        uint16_t *p = &cv_px[y * cv_w];
        float ph = 0.09f * (float)((int32_t)y + y0) - (float)now * 0.0035f;
        int32_t off = (int32_t)(5.0f * fm_sinf(ph) + 0.5f) + (cv_w == 240u ? 0 : 0);
        for (x = 0; x < cv_w && x < 240u; x++) {
            uint32_t v = swap16(p[x]), r = (v >> 11) * 2u, g = (v >> 5) & 63u, b = (v & 31u) * 2u, l = (r * 77u + g * 150u + b * 29u) >> 8;
            uint32_t R = l * 5u / 8u, G = l * 6u / 8u, B = l * 7u / 8u + 4u;     /* gray with a blue tint, a little dimmer */
            R = R > 63u ? 63u : R;
            G = G > 63u ? 63u : G;
            B = B > 63u ? 63u : B;
            row[x] = swap16((uint16_t)(((R >> 1) << 11) | (G << 5) | (B >> 1)));
        }
        for (x = 0; x < cv_w && x < 240u; x++) {
            int32_t sx = (int32_t)x - off;
            sx = sx < 0 ? 0 : sx >= (int32_t)cv_w ? (int32_t)cv_w - 1 : sx;
            p[x] = row[sx];
        }
    }
}
static uint32_t sim_bub_live;
static void sim_bub_draw(int32_t y0, uint32_t now)   /* the bubbles, in this band: they rise about 2.4 s, wobbling a little */
{
    uint32_t i;
    for (i = 0; i < SIM_NB; i++) {
        int32_t age, y, x, sz;
        if (!sim_bub[i].t0 || now < sim_bub[i].t0)
            continue;
        age = (int32_t)(now - sim_bub[i].t0);
        if (age > 2400) {
            sim_bub[i].t0 = 0;
            continue;
        }
        sim_bub_live = now;
        sz = sim_bub[i].sz;
        y = 240 - age * (95 + (int32_t)(sim_bub[i].seed % 40u)) / 1000 - y0;
        x = sim_bub[i].x + (int32_t)(4.0f * fm_sinf((float)age * 0.006f + (float)sim_bub[i].seed));
        if (y + sz < 0 || y >= (int32_t)cv_h)
            continue;
        cv_rect(x, y, sz, sz, EO_RGB(150, 200, 255));
        cv_rect(x + 1, y + 1, sz - 2, sz - 2, SIM_COL[sim_bub[i].w]);
        cv_rect(x + 1, y + 1, 2, 2, C_WHITE);
    }
}
static void sim_blit(int32_t x, int32_t y)
{
    if (set.game == GAME_SIMON)
        sim_bub_draw(y, plat_ms());
    if (sim_dream)
        sim_dream_post(y, plat_ms());
    cv_blit(x, y);
}
static void draw(void)
{
    sim_dream = (uint8_t)(set.game == GAME_SIMON && ui.state == ST_LISTEN && seq_on && sim_sleepy);
    char t[48], n[12];
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u, bright, mid, dim, tx = eo_text();
    if (ui.state == ST_MOVIE) {
        mv_bands(mv_scene, now);
        return;
    }
    if (ui.state == ST_SIMONE) {
        mv_bands(sim_scene, now);
        return;
    }
    if (ui.state == ST_VAN) {
        van_bands(now);
        return;
    }
    if (ui.state == ST_WN) {
        wn_bands(now);
        return;
    }
    if (ui.state == ST_CD) {
        cd_bands(now);
        return;
    }
    if (ui.state == ST_BS) {
        bs_bands(now);
        return;
    }
    if (ui.state == ST_TS) {
        ts_bands(now);
        return;
    }
    if (ui.state == ST_TE) {
        te_bands(now);
        return;
    }
    if (ui.state == ST_TT) {
        tt_bands(now);
        return;
    }
    if (ui.state == ST_LOOK) {
        mv_bands(look_scene_perf, pp_on ? pp_ms() : now);
        return;
    }
    if (ui.state == ST_SELECT) {
        mv_bands(sel_scene, now);
        return;
    }
    if (ui.state == ST_INTRO || ui.state == ST_CONTROLS) {
        draw_narration(now);
        return;
    }
    if (set.game == GAME_DOGTOR) {
        draw_dogtor(now, pct);
        return;
    }
    if (eo_round_screen()) {
        draw_round(now, pct);
        return;
    }
    key_levels(&bright, &mid, &dim);
    if (sim_crystal_on()) {                  /* the crystal ball: all three bands blue, nothing but bubbles and the word */
        int32_t cw = sim_crystal_word();
        cv_begin(240, 36, SIM_BLUE);
        sim_crystal_layer(now, 0, -1);
        sim_blit(0, 0);
        cv_begin(240, 144, C_BLACK);         /* the word is drawn once on black, to be painted again bigger */
        if (cw >= 0)
            sim_crystal_mask((uint32_t)cw);
        cv_begin(240, 144, SIM_BLUE);
        sim_crystal_layer(now, 36, cw);
        sim_blit(0, 36);
        cv_begin(240, 60, SIM_BLUE);
        sim_crystal_layer(now, 180, -1);
        vol_overlay(36, now, pct);
        sim_blit(0, 180);
        return;
    }
    /* the header: the name, or a message for a moment */
    cv_begin(240, 36, C_BLACK);
    if (now < ui.msg_until) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], C_HI);
    } else if (set.game == GAME_COPYCAT) {   /* Copycat: where you are, not the app's name */
        char h[24], hn[12];
        h[0] = 0;
        text_cat(h, "COPYCAT - LEVEL ");
        int_text((int32_t)eo_level(), hn);
        text_cat(h, hn);
        cv_text(10, 6, &FONT_B, h, C_WHITE);
        {   /* the root and the voice together: C4 - MEOW (the root moves from level 29) */
            char r[32], rn[12];
            r[0] = 0;
            if (eo_moves()) {
                text_cat(r, "MOVING");
            } else {
                note_name(KEY_NOTE0 + (int32_t)set.root, rn);
                text_cat(r, rn);
            }
            text_cat(r, " - ");
            text_cat(r, eo_voice_name[set.voice < VOICES ? set.voice : 0u]);
            cv_text(230 - text_w(&FONT_XS, r), 10, &FONT_XS, r, C_GRAY);
        }
    } else {
        int32_t x = set.game == GAME_SIMON ? 0 : cv_text(10, 6, &FONT_B, APP_NAME, C_WHITE);
        if (set.game == GAME_SIMON) {            /* she has the strip to herself (her crystal ball sits up here), and the numbers */
            sim_sprite(now, -36, 36);            /* the numbers live up here: LEVEL 1, then LEVEL 1  3/5 in a round */
            char h[32], hn[12];
            h[0] = 0;
            if (ui.state == ST_READY || ui.state == ST_LEVELUP) {
                text_cat(h, "LEVEL ");
                int_text((int32_t)eo_level(), hn);
                text_cat(h, hn);
            } else {
                text_cat(h, "LEVEL ");
                int_text((int32_t)eo_level(), hn);
                text_cat(h, hn);
                text_cat(h, "  ");
                int_text((int32_t)ans_len, hn);
                text_cat(h, hn);
                text_cat(h, "/");
                int_text((int32_t)simon_goal(eo_level()), hn);
                text_cat(h, hn);
            }
            cv_text(232 - text_w(&FONT_S, h), 3, &FONT_S, h, C_AMB);
            if (!set.mode && ui.state != ST_READY && ui.state != ST_LEVELUP) {    /* the wishes left */
                uint32_t w;
                for (w = 0; w < 3u; w++)
                    sim_star(205 + (int32_t)w * 10 - 2, 25, w < sim_wishes ? C_HI : C_DIM);
            }
        } else {
            const char *vn = eo_voice_name[eo_voice < VOICES ? eo_voice : 0u];
            cv_text(x + 8, 10, &FONT_XS, EO_VERSION, C_DIM);
            cv_text(230 - text_w(&FONT_XS, vn), 10, &FONT_XS, vn, C_GRAY);
        }
    }
    sim_blit(0, 0);
    /* the middle: the game and its level, the big word, the progress, the numbers, a hint */
    cv_begin(240, 144, C_BLACK);
    ui.redraw_cat = 0;
    if (set.game == GAME_COPYCAT) {
        cc_band(now);
        sim_blit(0, 36);
    } else if (ui.state == ST_LEVELUP && set.game == GAME_SIMON) {
        sim_up_band(now);
        sim_blit(0, 36);
    } else if (ui.state == ST_LEVELUP) {     /* GOOD JOB: the new level, and what is different about it */
        const char *const *ln = eo_up_text[set.game][eo_level()];
        ctext(4, &FONT_L, TX[TX_GOOD], C_HI);
        t[0] = 0;
        text_cat(t, "LEVEL ");
        int_text((int32_t)eo_level(), n);
        text_cat(t, n);
        ctext(44, &FONT_M, t, C_WHITE);
        for (i = 0; i < 3u && ln[i]; i++)
            ctext(80 + (int32_t)i * 15, &FONT_XS, ln[i], i ? C_GRAY : C_WHITE);
        ctext(128, &FONT_XS, "PLAY CONTINUE      HOME STOP", C_DIM);
        sim_blit(0, 36);
    } else if (set.game == GAME_SIMON) {
        int32_t ew = sim_eyes_word();
        if (ew >= 0) {                       /* use your eyes: the silent note's word, big and rippling, over her bowl */
            cv_begin(240, 144, C_BLACK);
            sim_crystal_mask((uint32_t)ew);
            cv_begin(240, 144, C_BLACK);
        }
        sim_band(now);
        if (ew >= 0)
            sim_crystal_paint(now, (uint32_t)ew);
        sim_blit(0, 36);
    } else {
    t[0] = 0;
    text_cat(t, eo_game_name[set.game]);
    text_cat(t, "   LEVEL ");
    int_text((int32_t)eo_level(), n);
    text_cat(t, n);
    if (set.game == GAME_COPYCAT)
        text_cat(t, copycat_level(eo_level())->lit == LIT_ALL ? "   LIGHTS ON" :
                    copycat_level(eo_level())->lit == LIT_CHROMATIC ? "   CHROMATIC LIT" : "   NO LIGHTS");
    else {
        text_cat(t, "   ");
        int_text(simon_level(eo_level())->n, n);
        text_cat(t, n);
        text_cat(t, " KEYS");
    }
    ctext(2, &FONT_XS, t, C_GRAY);
    ctext(18, &FONT_L, TX[tx], (tx == TX_ROOT || tx == TX_LISTEN || tx == TX_WATCH || tx == TX_NICE) ? C_HI : C_WHITE);
    if (ans_len && ui.state != ST_READY) {   /* one box per note: filled as you play them right */
        int32_t pitch = 220 / (int32_t)ans_len > 18 ? 18 : 220 / (int32_t)ans_len, w = (int32_t)ans_len * pitch - 4;
        int32_t x = (240 - w) / 2;
        for (i = 0; i < ans_len; i++)
            cv_rect(x + (int32_t)i * pitch, 56, pitch - 4, 10,
                    (ui.state == ST_TURN || ui.state == ST_WIN) && i < ans_pos ? C_HI : C_LINE);
    }
    t[0] = 0;
    if (set.game == GAME_COPYCAT) {
        text_cat(t, "ROOT ");
        if (!eo_moves()) {                   /* a moving root is found by ear and by its lit key, not by its name */
            note_name(KEY_NOTE0 + (int32_t)set.root, n);
            text_cat(t, n);
        }
        text_cat(t, "     STREAK ");
        int_text((int32_t)streak, n);
        text_cat(t, n);
    } else if (ui.text == TX_OVER) {
        text_cat(t, "SCORE ");
        int_text((int32_t)eo_score, n);
        text_cat(t, n);
    } else if (ans_len) {
        text_cat(t, "LENGTH ");
        int_text((int32_t)ans_len, n);
        text_cat(t, n);
        if (eo_level() < SIMON_LEVELS) {
            text_cat(t, "/");
            int_text((int32_t)simon_goal(eo_level()), n);
            text_cat(t, n);
        }
    }
    if (t[0])
        text_cat(t, "     ");
    text_cat(t, "BEST ");
    int_text(set.best[set.game], n);
    text_cat(t, n);
    ctext(72, &FONT_S, t, C_AMB);
    t[0] = 0;                                /* the way to the next level */
    if (eo_level() >= eo_levels[set.game]) {
        text_cat(t, "TOP LEVEL");
    } else if (set.game == GAME_COPYCAT) {
        text_cat(t, "LEVEL UP: ");
        int_text(set.prog[GAME_COPYCAT], n);
        text_cat(t, n);
        text_cat(t, "/");
        int_text((int32_t)eo_rounds(GAME_COPYCAT), n);
        text_cat(t, n);
        text_cat(t, " RIGHT");
    } else {
        text_cat(t, "LEVEL UP: A SEQUENCE OF ");
        int_text((int32_t)simon_goal(eo_level()), n);
        text_cat(t, n);
    }
    ctext(91, &FONT_XS, t, C_DIM);
    if (ui.state == ST_READY) {
        ctext(110, &FONT_XS, "PLAY START      PRESETS GAME", C_DIM);
        ctext(125, &FONT_XS, set.game == GAME_COPYCAT ? "SELECT ROOT      K1 LEVEL" : "K1 LEVEL", C_DIM);
    } else if (ui.state == ST_TURN && set.game == GAME_COPYCAT)
        ctext(118, &FONT_XS, "PLAY AGAIN  SELECT STEP  HOME STOP", C_DIM);
    else
        ctext(118, &FONT_XS, "HOME STOP", C_DIM);
    sim_blit(0, 36);
    }
    /* the foot: Simon's keys (Copycat has none on the screen), and the volume for a moment after it changes */
    cv_begin(240, 60, C_BLACK);
    if (set.game == GAME_SIMON) {
        sim_keys(-30);
        sim_sprite(now, 144, 60);        /* her bowl comes down over the keys: the foot's part of her */
    } else if (ui.state == ST_READY)
        cc_facts();
    vol_overlay(36, now, pct);
    sim_blit(0, 180);
}

void app_splash(void)                    /* the very first frame: black, not fm1-base's white title card */
{
    lcd_fill(0, 0, 240, 240, 0);
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t last_pct, last_bright, last_tx;
    uint32_t now = plat_ms(), pct = plat_master() * 100u / 4096u, bright, mid, dim, tx;
    eo_res_refresh();                    /* (a resource transfer can finish while the game runs) */
    if (!eo_res_ok() && EO_NEEDS_TEXT(ui.state)) {   /* (or begin: the words are being replaced) */
        app_panic();
        sel_enter();
    }
    input();
    if (ui.state == ST_SIMONE)
        sim_tick(now);
    if (ui.state == ST_VAN)
        van_tick(now);
    if (ui.state == ST_WN)
        wn_tick(now);
    if (ui.state == ST_CD)
        cd_tick(now);
    if (ui.state == ST_BS)
        bs_tick(now);
    if (ui.state == ST_TS)
        ts_tick(now);
    if (ui.state == ST_TE)
        te_tick(now);
    if (ui.state == ST_TT)
        tt_tick(now);
    if (ui.state != ST_SELECT && !(ui.state == ST_VAN && van_jam_on))
        { eo_sel_in = 0; eo_pad_vol = 0.0f; }     /* the select's bass pattern starts over on each visit, and the pad is off */
    if (ui.state == ST_MOVIE || ui.state == ST_SELECT || ui.state == ST_SIMONE || ui.state == ST_VAN) {   /* the movie, the select and Simone's show: a frame about every 33 ms */
        static uint32_t last_mv;
        if (ui.state == ST_MOVIE) {
            movie_tick(now);
        } else if (ui.state == ST_SELECT) {              /* the select's pulse: a plucked bass on each eighth note at 94 bpm, two bars: G2 x8, D#2 x4, F2 x4 */
            static uint32_t last_bt = 0xFFFFFFFFu, bt0;
            uint32_t bt = now * SEL_BPM8 / 60000u, bi;
            if (!eo_sel_in) {                               /* each visit starts the pattern on its first G */
                eo_sel_in = 1;
                bt0 = bt;
                last_bt = 0xFFFFFFFFu;
            }
            bi = (bt - bt0) & 15u;
            {   /* the pad: from the second time round the two bars, a string-pad major triad on each bass note (G, Eb, F), voiced so each note moves only a step or two, the level an arc over the two bars */
                uint32_t u = now * SEL_BPM8 - bt0 * 60000u;
                static const int32_t pc[3][3] = {{67, 71, 74}, {67, 70, 75}, {65, 69, 72}};
                const int32_t *c = pc[bi < 8u ? 0 : bi < 12u ? 1 : 2];
                eo_pad_n[0] = c[0];
                eo_pad_n[1] = c[1];
                eo_pad_n[2] = c[2];
                eo_pad_vol = u >= 960000u ? fm_sinf(3.14159265f * (float)(u % 960000u) * (1.0f / 960000.0f)) : 0.0f;
            }
            if (bt != last_bt) {
                last_bt = bt;
                eo_bass_note = bi < 8u ? 43 : bi < 12u ? 39 : 41;     /* G2 eight times, D#2 four, F2 four */
                eo_bass_vel = (bt & 1u) ? 0.75f : 1.0f;      /* the downbeat a little harder */
                eo_bass_trig++;
            }
        }
        if (now / 33u != last_mv) {
            last_mv = now / 33u;
            ui.redraw = 1;
            if (ui.state == ST_MOVIE)
                lights();                    /* the wave moves with no input */
        }
    }
    key_levels(&bright, &mid, &dim);
    if (bright != last_bright) {             /* a sequence's notes change the lit keys with no input */
        last_bright = bright;
        ui.redraw = 1;
    }
    tx = eo_text();
    if (tx != last_tx) {                     /* ROOT gives way to LISTEN with no input either */
        if (last_tx == TX_ROOT && tx == TX_LISTEN)
            app_say("LISTEN", "");
        last_tx = tx;
        ui.redraw = 1;
    }
    if (eo_win_pending) {                    /* a round won: its sound comes when you have let go of the last key */
        if (ui.keys)
            eo_win_due = now + 250u;
        if (now >= eo_win_due || now >= eo_win_at + 1500u)
            eo_win_sound();
    }
    if (seq_done) {                          /* a sequence has ended: what comes next depends on what it was */
        seq_done = 0;
        if (ui.state == ST_LISTEN) {
            ui.state = ST_TURN;
            ui.text = TX_TURN;
            ans_pos = 0;
            sim_turn_t0 = now;
            if (set.game == GAME_COPYCAT && !copycat_level(eo_level())->drone)
                eo_drone_set(-1, 0.0f);      /* the top level: the root is not kept for you */
            app_say("YOUR TURN", "");
        } else if (ui.state == ST_WIN) {
            if (eo_levelup) {
                eo_enter_levelup();
            } else if (set.game == GAME_DOGTOR) {
                ui.state = ST_GAP;               /* the title card, and the ostinato under it */
                gap_until = now + 2500u;
                dt_card_until = gap_until;
            } else {
                ui.state = ST_GAP;
                gap_until = now + 700u;
                if (set.game == GAME_SIMON) {    /* the pause between rounds: she says something, typed out with bubbles; sometimes Meow drops in */
                    sim_cameo = (uint8_t)(SIM_FORCE == 7u || (!set.mode && eo_level() >= 2u && !SIM_FORCE && !sim_cameo_last && sim_fx_rand() % 6u == 0u));
                    sim_cameo_last = sim_cameo;
                    sim_gap_t0 = now;
                    sim_typed_n = 0;
                    gap_until = now + (sim_cameo ? 6600u : 3800u);
                }
            }
        } else if (ui.state == ST_MISS && set.mode && set.game == GAME_COPYCAT) {
            ui.state = ST_TURN;              /* practice: the same melody, played from the start again */
            ui.text = TX_TURN;
            ans_pos = 0;
            ui.result = 0;
            if (!copycat_level(eo_level())->drone)
                eo_drone_set(-1, 0.0f);
            ui.kb_show = 0;
            if (eo_assist()) {               /* it has been a while: the cat plays it again, lit, and the keyboard stays */
                eo_say("Sssss... let me hit the lights for you.", 6000u);
                ui.kb_show = 1;
                ui.kb_at = now;
                copycat_play(1u);
            } else {
                eo_say("Again. Focus.", 2500u);
            }
            app_say("AGAIN", "");
        } else if (ui.state == ST_MISS) {
            eo_drone_set(-1, 0.0f);
            if (set.game == GAME_SIMON) {
                if (!set.mode && sim_wishes) {   /* you have angered the spirits: a wish, or give up */
                    ui.state = ST_WISH;
                    ui.text = TX_MISS;
                    sim_wish_t0 = now;
                } else {
                    simon_over();
                }
            } else {
                if (save_pending) {              /* the streak has ended: a new best is kept now, in the quiet */
                    save_pending = 0;
                    store_now();
                }
                ui.state = ST_GAP;
                gap_until = now + (set.game == GAME_DOGTOR ? 2500u : 900u);
                if (set.game == GAME_DOGTOR)
                    dt_card_until = gap_until;
            }
        }
        ui.redraw = 1;
    }
    if (ui.state == ST_GAP && now >= gap_until) {   /* the pause is over: the next round */
        if (set.game == GAME_SIMON)
            simon_grow();
        else if (set.game == GAME_DOGTOR)
            dogtor_round(0u);
        else
            copycat_round();
    }
    if (set.game == GAME_SIMON && (ui.state <= ST_LEVELUP || ui.state == ST_WISH)) {
        sim_game_tick(now);
        eo_sleep = (uint8_t)(ui.state == ST_LISTEN && seq_on && sim_sleepy);
        eo_water = (uint8_t)(ui.state == ST_LISTEN && seq_on && (sim_crystal || sim_sleepy));
        eo_rev = (uint8_t)(set.game == GAME_SIMON && (ui.state == ST_TURN || ui.state == ST_WIN || ui.state == ST_MISS) && sim_back && !seq_on);
    } else {
        eo_water = eo_van_water, eo_rev = 0, eo_sleep = 0;
    }
    if (set.game == GAME_DOGTOR && ui.state != ST_INTRO && ui.state != ST_CONTROLS && ui.state != ST_MOVIE && ui.state != ST_SELECT && ui.state != ST_LOOK && ui.state != ST_WN && ui.state != ST_CD && ui.state != ST_TT && ui.state != ST_BS && ui.state != ST_TS && ui.state != ST_TE) {
        static uint32_t last_breath;
        uint32_t br = now / 600u;
        static uint32_t last_pose = 99u;
        uint32_t pz = dt_pose(now);
        dogtor_tick(now);
        if (pz != last_pose) {               /* a new face: at once, not on the next breath */
            last_pose = pz;
            ui.redraw = 1;
        }
        if (br != last_breath) {             /* the dog breathes: a pixel up, a pixel down */
            last_breath = br;
            ui.redraw = 1;
        }
    }
    speak();
    if (pct != last_pct || (ui.msg_until && now >= ui.msg_until)) {
        static uint8_t vol_seen;
        if (pct != last_pct && vol_seen) {
            ui.vol_until = now + 1200u;      /* the volume shows for a moment, then goes */
            if (ui.state == ST_VAN)
                van_vol_nudge(now);    /* (in the middle of the song, he stops and asks) */
        }
        vol_seen = 1;
        last_pct = pct;
        if (now >= ui.msg_until)
            ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ui.vol_until && now >= ui.vol_until) {   /* the moment is over: draw without it */
        ui.vol_until = 0;
        ui.redraw = 1;
    }
    if (ui.say[0] && ui.say_until && now >= ui.say_until) {   /* the cat has finished speaking */
        ui.say_until = 0;
        ui.redraw = 1;
    }
    if (ui.kb_show && now - ui.kb_at < 330u)
        ui.redraw = 1;                       /* the keyboard is sliding in */
    if (ui.state == ST_INTRO || ui.state == ST_CONTROLS) {   /* the cat talks: its mouth, and PRESS ANY KEY, blink */
        static uint32_t last_talk;
        uint32_t tk = now / 170u + now / 500u * 1000u;
        if (tk != last_talk) {
            last_talk = tk;
            ui.redraw = 1;
        }
    }
    if (set.game == GAME_COPYCAT && ui.state != ST_INTRO && ui.state != ST_CONTROLS && ui.state != ST_MOVIE && ui.state != ST_SELECT && ui.state != ST_VAN && ui.state != ST_LOOK && ui.state != ST_WN && ui.state != ST_CD && ui.state != ST_TT && ui.state != ST_BS && ui.state != ST_TS && ui.state != ST_TE) {   /* the cat's animation */
        static uint32_t last_pose = 99u, last_frame;
        uint32_t pose = eo_pose(now), fr = eo_frame(now, pose);
        if (copycat_level(eo_level())->contour) {    /* the contour: a note comes out, or the sounding one changes */
            static int32_t last_cur = -2;
            static uint32_t last_heard = 99u;
            int32_t cur;
            uint32_t hd = eo_heard(&cur);
            if (cur != last_cur || hd != last_heard || ui.state != ST_LISTEN) {
                if (cur != last_cur || hd != last_heard)
                    ui.redraw = 1;
                last_cur = cur;
                last_heard = hd;
            }
        }
        if (pose != last_pose || fr != last_frame) {
            last_pose = pose;
            last_frame = fr;
            ui.redraw_cat = 1;
        }
        if (ui.state == ST_LEVELUP && now >= ui.up_until && ui.up_until) {   /* the celebration is over: the card */
            ui.up_until = 0;
            ui.redraw = 1;
        }
    }
    if (ui.redraw) {
        uint32_t t0 = plat_ticks24(), us;
        ui.redraw = 0;
        draw();
        us = (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
        pp_perf_dus = (pp_perf_dus * 7u + us) / 8u;
        if (pp_on && pp_lvl == 17u && pp_ph == PP_PLAY)
            bx_adapt(pp_perf_dus);          /* the finale: if drawing the fire is too slow, there is less of it */
        if (us > pp_perf_dmax || now / 2000u != pp_perf_t2)
            pp_perf_dmax = us;
        pp_perf_t2 = now / 2000u;
    } else if (ui.redraw_cat) {
        ui.redraw_cat = 0;
        draw_cat_only(now);
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    uint32_t bright, mid, dim;
    key_levels(&bright, &mid, &dim);
    if (!strcmp(what, "game"))
        *got = set.game;
    else if (!strcmp(what, "root"))
        *got = set.root;
    else if (!strcmp(what, "voice"))
        *got = set.voice;
    else if (!strcmp(what, "speed"))
        *got = set.speed * 5;                /* as a percent */
    else if (!strcmp(what, "mode"))
        *got = set.mode;
    else if (!strcmp(what, "kb"))
        *got = ui.kb_show;
    else if (!strcmp(what, "tries"))
        *got = (int)eo_tries;
    else if (!strcmp(what, "top"))
        *got = set.top[set.game];
    else if (!strcmp(what, "open"))
        *got = (int)eo_open(set.game);
    else if (!strcmp(what, "unlock")) {  /* a test hook: every level completed, so every level is open */
        set.top[GAME_SIMON] = SIMON_LEVELS;
        set.top[GAME_COPYCAT] = COPYCAT_LEVELS;
        set.top[GAME_DOGTOR] = DOGTOR_LEVELS;
        *got = COPYCAT_LEVELS;
    } else if (!strcmp(what, "round_root"))
        *got = eo_croot();
    else if (!strcmp(what, "level"))
        *got = (int)eo_level();
    else if (!strcmp(what, "best"))
        *got = set.best[set.game];
    else if (!strcmp(what, "streak"))
        *got = (int)streak;
    else if (!strcmp(what, "score"))
        *got = (int)eo_score;
    else if (!strcmp(what, "prog"))
        *got = set.prog[set.game];
    else if (!strcmp(what, "pending"))
        *got = eo_win_pending;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "note"))
        *got = voice_note;
    else if (!strcmp(what, "drone"))
        *got = eo_drone_note;
    else if (!strcmp(what, "state"))
        *got = ui.state;
    else if (!strcmp(what, "unpacks"))   /* the most pictures unpacked in one frame of the movie's cast build-up */
        *got = mv_unp_max;
    else if (!strcmp(what, "smp"))
        *got = eo_smp_run;
    else if (!strcmp(what, "res"))       /* the resource region (art and music) is there: 1 or 0 */
        *got = eo_res_ok();
    else if (!strcmp(what, "padon"))        /* the select's pad is swelling (over 5%) */
        *got = eo_pad_vol > 0.05f;
    else if (!strcmp(what, "padnote"))      /* the pad chord's lowest note */
        *got = eo_pad_n[0];
    else if (!strcmp(what, "bass"))
        *got = eo_bass_note;
    else if (!strcmp(what, "simcard"))
        *got = sim_card;
    else if (!strcmp(what, "simtyped"))
        *got = (int)sim_typed(&sim_set[sim_card], plat_ms() - sim_t0);
    else if (!strcmp(what, "simmusic"))
        *got = sim_music;
    else if (!strcmp(what, "bend"))
        *got = (int)(eo_bend_v * 100.0f);
    else if (!strcmp(what, "sel"))
        *got = sel_cur;
    else if (!strcmp(what, "vanmode"))
        *got = van_mode;
    else if (!strcmp(what, "vanchips"))
        *got = van_chips;
    else if (!strcmp(what, "vanprog"))
        *got = set.van_prog;
    else if (!strcmp(what, "vanlvl"))
        *got = set.van_lvl;
    else if (!strcmp(what, "vantop"))
        *got = set.van_top;
    else if (!strcmp(what, "vanseen"))
        *got = set.van_seen;
    else if (!strcmp(what, "vancard"))
        *got = van_ci;
    else if (!strcmp(what, "vanwindow"))        /* 1 while the talk over the window rain is on */
        *got = van_win_on;
    else if (!strcmp(what, "vanwindowci"))      /* which card of the window talk is up */
        *got = (int)van_ci;
    else if (!strcmp(what, "vancards"))
        *got = van_cn;
    else if (!strcmp(what, "vanright"))   /* the key of the right answer, so a test can play it */
        *got = van_answer_key[van_q_right];
    else if (!strcmp(what, "vanpressright")) {   /* a test hook: the right answer's key pressed, through the real key handler */
        van_key(1u << van_answer_key[van_q_right], 0);
        *got = 0;
    } else if (!strcmp(what, "vanpresswrong")) {   /* a test hook: a wrong answer's key pressed, through the real key handler */
        van_key(1u << van_answer_key[van_q_right ? 0u : 1u], 0);
        *got = 0;
    } else if (!strcmp(what, "vanwrong"))   /* the key of a wrong answer */
        *got = van_answer_key[van_q_right ? 0u : 1u];
    else if (!strcmp(what, "vankeys"))
        *got = van_q_n;
    else if (!strcmp(what, "vansemi"))
        *got = van_q_semi;
    else if (!strcmp(what, "vanlines"))
        *got = (int)van_check_lines();
    else if (!strcmp(what, "vansince"))
        *got = van_since;
    else if (!strcmp(what, "vanbeat"))
        *got = van_cur;
    else if (!strcmp(what, "blubtrig"))
        *got = (int)eo_blub_trig;
    else if (!strcmp(what, "vancover")) {  /* every beat is in exactly one thread, and no thread names a beat that is not there */
        uint32_t cnt[160] = {0}, th, k, ok = 1;
        for (th = 0; th < VAN_THREADS; th++)
            for (k = 0; k < 6u && van_thread[th][k] != 255u; k++) {
                if (van_thread[th][k] >= VAN_NBEATS)
                    ok = 0;
                else
                    cnt[van_thread[th][k]]++;
            }
        for (k = 0; k < VAN_NBEATS; k++)
            if (k != 82u && k != 85u && k != 98u && k != VAN_STQ && k != VAN_DIFQ && k != VAN_MORE && (k < VAN_CONV_FIRST || k >= 118u) && (k < 45u || k > 48u) && cnt[k] != 1u)   /* 45-48: the retired socks beats */
                ok = 0;
        *got = (int)ok;
    } else if (!strcmp(what, "vanth"))
        *got = van_th;
    else if (!strcmp(what, "vantp"))
        *got = van_tp;
    else if (!strcmp(what, "vancmp"))
        *got = van_cmp;
    else if (!strcmp(what, "vanbranch")) {  /* a test hook: your first pick on the "what do you do all day" ask; its reply is two cards */
        van_cur = 73;
        van_choose(0);
        *got = van_cn;
    }
    else if (!strcmp(what, "vansong")) {  /* a test hook: say yes to the song; the cards it makes, and the ask that ends it */
        van_cur = 81;
        van_choose(0);
        *got = (int)van_cn * 100 + (int)van_cur;
    }
    else if (!strcmp(what, "vanlastcard")) {   /* a test hook: jump to the last card of the cards now ("So. What do you think?") */
        van_sing_stop();
        van_ci = (uint8_t)(van_cn - 1u);
        van_card_start(plat_ms());
        *got = 0;
    }
    else if (!strcmp(what, "vanbasscount"))   /* bass notes played so far (it stops when the song ends) */
        *got = (int)eo_sbass_trig;
    else if (!strcmp(what, "vansongpaused"))   /* 1 while the song waits for the volume to stop moving */
        *got = (int)van_song_paused;
    else if (!strcmp(what, "vansongdone"))     /* 1 once the song has played this sitting */
        *got = (int)van_song_done;
    else if (!strcmp(what, "vansongcur"))    /* the card of the song now (-1 when it is not playing) */
        *got = van_song_cur;
    else if (!strcmp(what, "vannight"))      /* 1 while the red tilted shot is on (the second verse) */
        *got = (int)van_nightmare(plat_ms());
    else if (!strcmp(what, "vanmeow"))      /* 1 while the song cuts away to Meow (the disco build-up) */
        *got = (int)van_meow_cut(plat_ms());
    else if (!strcmp(what, "vanstation"))   /* which radio station is on: 0 bossa, 1 drift, 2 waltz, 3 groove */
        *got = (int)van_station;
    else if (!strcmp(what, "vansktr"))      /* the sketch stations' key now (semitones from where they were drawn, plus 2 so it is never negative), */
        *got = eo_sk_tr + 2;
    else if (!strcmp(what, "vanskmoved"))   /* ...and whether one has moved on at least once */
        *got = eo_sk_changes ? 1 : 0;
    else if (!strncmp(what, "vanrdst", 7))  /* a test hook: put the radio on station 0-3 right now (to listen to it or measure it) */
        { van_station = (uint8_t)(what[7] - '0'); eo_radio_st = van_station; *got = 0; }
    else if (!strcmp(what, "vanstnext0"))
        { van_stn_force = 0u; *got = 0; }
    else if (!strcmp(what, "vanstnext1"))   /* test hooks: the next scan lands on drift, the waltz or the groove */
        { van_stn_force = 1u; *got = 0; }
    else if (!strcmp(what, "vanstnext2"))
        { van_stn_force = 2u; *got = 0; }
    else if (!strcmp(what, "vanstnext3"))
        { van_stn_force = 3u; *got = 0; }
    else if (!strcmp(what, "vanradio"))     /* the radio's level, in percent */
        *got = (int)(eo_radio_on ? eo_radio_vol * 100.0f + 0.5f : 0.0f);
    else if (!strcmp(what, "vanblink")) {   /* a test hook: the staring contest now */
        van_blink_start();
        *got = 0;
    }
    else if (!strncmp(what, "vanblinkfx", 10)) {   /* a test hook: the staring contest now, with look 0 to 4 */
        van_blink_fx = (uint8_t)(what[10] - '0');
        van_blink_start();
        *got = 0;
    }
    else if (!strcmp(what, "vanten")) {     /* a test hook: 10-ISH on now (Van's next beat plays over it) */
        van_ten_start();
        *got = 0;
    }
    else if (!strcmp(what, "vanontv"))      /* 1 when the shot is the TV with the game running, 0 on a cutaway */
        *got = (int)van_on_tv(plat_ms());
    else if (!strcmp(what, "vanpick0") || !strcmp(what, "vanpick1")) {   /* a test hook: pick the first (or second) choice of the ask now */
        van_choose(what[7] == '1' ? 1u : 0u);
        *got = 0;
    }
    else if (!strncmp(what, "vanconvdue", 10) && what[10] >= '0' && what[10] <= '3' && !what[11]) {   /* a test hook: that longer conversation (0 to 3) is due now and is the one picked */
        van_conv_due = 0;
        van_conv_used = (uint8_t)(0xFu & ~(1u << (uint32_t)(what[10] - '0')));
        van_conv_n = 0;
        van_estab = 0;
        van_force = 0xFFu;
        van_next_beat();                 /* the next beat is that conversation */
        *got = 0;
    }
    else if (!strcmp(what, "vanconvok")) {   /* every conversation's chain ends in plain cards within three beats, and every ask has all three labels short enough for two lines */
        uint32_t c, ok = 1;
        for (c = 0; c < 4u; c++) {
            uint32_t ix = VAN_CONV_FIRST + c * 3u, steps = 0;
            while (van_beat[ix].nx && steps < 4u) {
                uint32_t j;
                for (j = 0; j < 3u; j++)
                    if (!van_beat[ix].ch[j] || !van_beat[ix].re[j])
                        ok = 0;
                ix = van_beat[ix].nx;
                steps++;
            }
            if (van_beat[ix].kind != K_SAY || steps < 1u || steps > 2u)
                ok = 0;
        }
        *got = (int)ok;
    }
    else if (!strcmp(what, "vanconvn"))     /* longer conversations told this visit */
        *got = van_conv_n;
    else if (!strcmp(what, "vandiffq")) {   /* a test hook: he asks "different station?" now */
        van_cur = (uint8_t)VAN_DIFQ;
        van_say(P_LOUNGE, VN_CHOICE, van_beat[VAN_DIFQ].c[0], 0, 0, 0);
        *got = 0;
    }
    else if (!strcmp(what, "vanpick2")) {   /* a test hook: pick the third choice of the ask now */
        van_choose(2u);
        *got = 0;
    }
    else if (!strcmp(what, "vanscandue"))   /* the question count at which he next changes the station himself */
        *got = (int)van_scan_due;
    else if (!strcmp(what, "vanscandue0")) {   /* a test hook: he is due to change the station now, and the next beat does it */
        van_scan_due = 0;
        van_scan_hold = 0;
        *got = 0;
    }
    else if (!strcmp(what, "vanremarkodds")) {   /* 1 if a score remark comes between 18 and 32 percent of the time over 2000 points (one in four) */
        uint32_t i, hits = 0;
        for (i = 0; i < 2000u; i++)
            hits += van_score_remark_now();
        *got = (hits >= 360u && hits <= 640u) ? 1 : 0;
    }
    else if (!strcmp(what, "vanremark")) {   /* a test hook: a quiet stretch, then Van scores and says a score line (forced). Returns the card count (1) */
        van_after = VN_BEAT;
        pg_after_remark = 0;
        van_done_cards();
        pg_sv++;
        pg_after_remark = 1;
        van_say(P_TALK, VN_BEAT, van_score_van[van_bag(1u, 4u)], 0, 0, 0);
        *got = (int)van_cn;
    }
    else if (!strcmp(what, "vanafterremark")) {   /* the remark's card is done: 1 if the next bit came (not another quiet stretch) */
        van_after = VN_BEAT;
        van_done_cards();
        *got = van_mode == VM_CARDS;
    }
    else if (!strcmp(what, "vanquietnow")) {   /* a test hook: a bit has just ended while 10-ISH is on */
        van_after = VN_BEAT;
        van_done_cards();
        *got = van_mode;
    }
    else if (!strcmp(what, "vanpon"))       /* 1 when 10-ISH is on the TV */
        *got = pg_on;
    else if (!strcmp(what, "vanqsset4")) {  /* a test hook: pretend four questions are done */
        van_qs = 4;
        *got = 4;
    }
    else if (!strcmp(what, "vandropforce")) {   /* a test hook: the next right higher/lower answer gets the name-drop and the vibe */
        van_drop_force = 1;
        *got = 1;
    }
    else if (!strcmp(what, "vanjokeforce")) {   /* a test hook: level 4, and the next question gets its joke answer */
        set.van_lvl = 4;
        set.van_prog = 1;
        van_joke_force = 1;
        van_question();
        *got = 1;
    } else if (!strcmp(what, "vanjokeix"))
        *got = van_joke_ix == 0xFFu ? -1 : (int)van_joke_ix;
    else if (!strcmp(what, "vanjokepick")) {
        van_answer(van_joke_ix);
        *got = 0;
    } else if (!strcmp(what, "vanjokemask"))
        *got = set.van_joke;
    else if (!strcmp(what, "vannameall"))   /* a test hook: Van has already named every interval (so a named level starts with a named question) */
        { set.van_named = 0x1FFEu; *got = 0; }
    else if (!strcmp(what, "vannamepart"))  /* a test hook: every interval named but the major 6th and minor 7th */
        { set.van_named = 0x19FEu; *got = 0; }
    else if (!strcmp(what, "vancorrect"))   /* the semitones of the right answer (on a bigger/smaller question, of the right gap) */
        *got = van_cmp ? (int)(van_q_right ? van_q_semi2 : van_q_semi) : (int)van_q_semi;
    else if (!strcmp(what, "vannamed"))     /* which intervals Van has named so far: bit n for n semitones */
        *got = set.van_named;
    else if (!strcmp(what, "vanjokeold"))   /* a test hook: save as the record from before the jokes */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_V1_SIZE);
    else if (!strcmp(what, "vanquietforce")) {   /* a test hook: the next end of a topic while 10-ISH is on is a quiet stretch */
        van_quiet_force = 1;
        van_th = 0xFFu;                  /* (and the topic now told is the last of its thread) */
        *got = 1;
    }
    else if (!strcmp(what, "vanhit")) {   /* a test hook: the ball reaches your paddle dead centre; the new ball speed (a thousandth of a pixel a second; sign: towards Van is negative) */
        pg_vx = pg_vx < 0 ? -pg_vx : pg_vx;
        pg_bx = (PG_W - 14) * 16;
        pg_hide_until = pg_hold_until = 0;   /* (a test hook places the ball: no serve pause) */
        pg_by = pg_pp;
        pg_ms = plat_ms() - 10u;
        van_tenish_step(plat_ms());
        *got = pg_vx;
    }
    else if (!strcmp(what, "vanwall")) {   /* a test hook: the ball (going towards Van at 1000, down at 300) reaches the bottom wall; the new speed along (a thousandth of a pixel a second) */
        pg_vx = -1000;
        pg_vy = 300;
        pg_bx = PG_W * 8;
        pg_hide_until = pg_hold_until = 0;   /* (a test hook places the ball: no serve pause) */
        pg_by = PG_H * 16 - 40;
        pg_ms = plat_ms() - 10u;
        van_tenish_step(plat_ms());
        *got = pg_vx;
    }
    else if (!strcmp(what, "vanwallvy"))   /* ...and the new speed up and down after that bounce (sign: now going up is negative) */
        *got = pg_vy;
    else if (!strcmp(what, "vanchase0") || !strcmp(what, "vanchase1")) {   /* a test hook: the ball is going towards Van, high up, far from him (chase0) or past the middle (chase1); how far his paddle moved in one step (negative is up) */
        pg_vx = -1000;
        pg_vy = 0;
        pg_aim = 0;
        pg_by = 160;
        pg_vp = PG_H * 8;
        pg_bx = !strcmp(what, "vanchase0") ? (PG_W - 30) * 16 : (PG_W / 2 - 10) * 16;
        pg_hide_until = pg_hold_until = 0;   /* (a test hook places the ball: no serve pause) */
        pg_ms = plat_ms() - 50u;
        van_tenish_step(plat_ms());
        *got = pg_vp - PG_H * 8;
    }
    else if (!strcmp(what, "vanturn1") || !strcmp(what, "vanturn2") || !strcmp(what, "vanturn3")) {   /* a test hook: one click of the knob with the ball at its normal speed (1), one and a half times (2), or way past twice (3); how far your paddle moved (a sixteenth of a pixel) */
        pg_vx = !strcmp(what, "vanturn1") ? 1000 : !strcmp(what, "vanturn2") ? -1500 : 2800;
        pg_pp = PG_H * 8;
        van_tenish_turn(1);
        *got = pg_pp - PG_H * 8;
    }
    else if (!strcmp(what, "vanballslow")) {   /* a test hook: the ball is back at its normal speed (the knob gearing follows the ball's speed, which depends on how many walls it has hit) */
        pg_vx = -1000;                   /* (towards Van, far from your paddle, so nothing speeds it up in the next moment) */
        pg_bx = PG_W * 12;
        pg_hide_until = pg_hold_until = 0;   /* (a test hook places the ball: no serve pause) */
        pg_vy = 0;                       /* (and level, so it hits no wall in the next moment) */
        pg_by = PG_H * 8;
        *got = 0;
    }
    else if (!strcmp(what, "vantenwin") || !strcmp(what, "vantenlose")) {   /* a test hook: it is 8 to 0 (to you: vantenwin; to Van: vantenlose) and the ball is just past the loser's paddle; 1 when that ended the game */
        int win = !strcmp(what, "vantenwin");
        pg_sp = win ? VAN_TEN_WIN - 1u : 0u;
        pg_sv = win ? 0u : VAN_TEN_WIN - 1u;
        pg_vy = 0;
        pg_over = 0;
        if (win) {
            pg_vx = -1000;
            pg_bx = 1;
        pg_hide_until = pg_hold_until = 0;   /* (a test hook places the ball: no serve pause) */
            pg_by = 48;
            pg_vp = PG_H * 8;
        } else {
            pg_vx = 1000;
            pg_bx = PG_W * 16 - 1;
        pg_hide_until = pg_hold_until = 0;   /* (a test hook places the ball: no serve pause) */
            pg_by = 48;
            pg_pp = PG_H * 8;
        }
        pg_ms = plat_ms() - 40u;
        van_tenish_step(plat_ms());
        *got = pg_over;
    }
    else if (!strcmp(what, "vantenover"))    /* 1 while a game is over and frozen */
        *got = pg_over;
    else if (!strcmp(what, "vantenend"))     /* 1 once he has said the end */
        *got = pg_end_done;
    else if (!strcmp(what, "vanmoredue"))    /* 1 if he is due to offer more 10-ISH (a few questions after a game) */
        *got = van_more_due != 0u;
    else if (!strcmp(what, "vanthreaddone")) {   /* a test hook: the topic that is being told is over (so the next beat boundary may be broken into) */
        van_tp = 6;
        *got = 0;
    }
    else if (!strcmp(what, "vanchat")) {     /* a test hook: jump to the first ordinary topic (humans and their habits) right now */
        van_estab = 0;
        van_force = 0;
        van_since = 0;
        van_next_beat();
        *got = 0;
    }
    else if (!strcmp(what, "vanthread0")) {  /* a test hook: the first topic (six beats) is under way, its first beat told */
        van_th = 0;
        van_tp = 1;
        van_force = 0xFFu;
        van_estab = 0;
        van_cur = van_thread[0][0];
        *got = 0;
    }
    else if (!strcmp(what, "vanforceevents")) {   /* a test hook: a question is due (and nothing else) */
        van_since = 9;
        van_qs = 9;
        van_scan_due = 200;
        van_conv_n = 2;
        pg_offers = 3;
        *got = 0;
    }
    else if (!strcmp(what, "vanmid"))        /* 1 while a topic is half told: nothing may come in between its beats */
        *got = (int)van_mid_thread();
    else if (!strcmp(what, "vaninvite")) {   /* a test hook: the short invitation (once you have played) is up */
        van_cur = 85;
        van_say(P_LOUNGE, VN_CHOICE, van_ten_free, 0, 0, 0);
        *got = 0;
    }
    else if (!strcmp(what, "vansame")) {     /* a test hook: the Adam beat (VAN-039) now */
        van_cur = 29;
        van_say(P_TALK, VN_BEAT, van_beat[29].c[0], 0, 0, 0);
        *got = 0;
    }
    else if (!strcmp(what, "vantyped"))      /* how many letters of the card are typed so far */
        *got = (int)van_typed(plat_ms());
    else if (!strcmp(what, "vanphone")) {    /* a test hook: Mom calls now */
        const van_beat_t *pb = &van_beat[86];
        van_cur = 86;
        van_special_next = 1;
        van_say(pb->pose, VN_BEAT, pb->c[0], pb->c[1], pb->c[2], pb->c[3]);
        *got = 0;
    }
    else if (!strcmp(what, "vanmoreup"))     /* 1 while the "more 10-ISH?" question is the beat on screen */
        *got = van_cur == (uint8_t)VAN_MORE;
    else if (!strcmp(what, "vanoffers"))     /* how many 10-ISH invitations (3: no more this visit) */
        *got = pg_offers;
    else if (!strcmp(what, "vanmorenow")) {  /* a test hook: the offer of more 10-ISH is due now */
        van_more_due = van_qs ? van_qs : 1u;
        *got = 0;
    }
    else if (!strcmp(what, "vanmorepick0") || !strcmp(what, "vanmorepick1")) {   /* a test hook: answer the offer (0 yea, 1 nah) */
        van_cur = (uint8_t)VAN_MORE;
        van_choose((uint32_t)(what[11] - '0'));
        *got = 0;
    }
    else if (!strcmp(what, "vanrulesoff")) {   /* a test hook: the rules have been said already this visit (so a test that starts 10-ISH goes straight to the next beat) */
        van_rules_seen = 1;
        *got = 0;
    }
    else if (!strcmp(what, "vanrules"))      /* 1 if the rules were said this visit */
        *got = van_rules_seen;
    else if (!strcmp(what, "vansweeptv")) {   /* a test hook: with 10-ISH on, which beats (and cards) would show the TV? one line each on stderr */
        uint32_t k, c, hits = 0;
        pg_on = 1;
        for (k = 1; k < VAN_NBEATS; k++) {
            const van_beat_t *b = &van_beat[k];
            const char *cards[4] = {0, 0, 0, 0};
            uint32_t n = 0;
            if (!b->c[0])
                continue;
            for (c = 0; c < 4u && b->c[c]; c++)
                cards[n++] = b->c[c];
            van_cur = (uint8_t)k;
            van_special_next = (b->kind == K_PHONE || b->kind == K_FRIDGE || b->kind == K_MOM || b->kind == K_BLINK || b->kind == K_HUM);
            van_say(b->pose, b->kind == K_ASK ? VN_CHOICE : b->kind == K_HUM ? VN_HUM : b->kind == K_FISH ? VN_FISH : b->kind == K_BLINK ? VN_BLINK : b->kind == K_FRIDGE ? VN_LISTEN : b->kind == K_MOM ? VN_MOMENT : VN_BEAT, cards[0], cards[1], n > 2u ? cards[2] : 0, n > 3u ? cards[3] : 0);
            for (c = 0; c < van_cn; c++) {
                van_ci = (uint8_t)c;
                van_card_start(plat_ms());
                if (van_on_tv(plat_ms()) && (van_special || b->pose == P_PHONE || b->pose == P_ASLEEP)) {   /* only the ones whose picture is the point */
                    fprintf(stderr, "TVBEAT %u kind %u pose %u card %u: %.50s\n", k, b->kind, b->pose, c, van_cd[c]);
                    hits++;
                }
            }
        }
        pg_on = 0;
        *got = (int)hits;
    }
    else if (!strcmp(what, "vannamed"))     /* 1: the fifth was named, 2: the octave */
        *got = van_named5 + 2 * van_named8;
    else if (!strcmp(what, "vannamedoff")) {   /* a test hook: pretend the fifth and the octave were already named, so no naming card turns up by chance */
        van_named5 = van_named8 = 1;
        *got = 0;
    }
    else if (!strcmp(what, "vanbag")) {     /* a test hook: 86 draws from a pool of 43 lines; the most any line was used (the bag keeps it even: 2) */
        uint32_t k, mx = 0;
        for (k = 0; k < 48u; k++)
            van_use[8][k] = 0;
        for (k = 0; k < 86u; k++)
            (void)van_bag(8u, 43u);
        for (k = 0; k < 43u; k++)
            if (van_use[8][k] > mx)
                mx = van_use[8][k];
        *got = (int)mx;
    }
    else if (!strcmp(what, "vandrops"))     /* how many name-drops so far */
        *got = van_drops;
    else if (!strcmp(what, "vanpacing")) {  /* a test hook: run 60 beats; the topic count at which the fish and Meow first came, as fish*10+meow */
        uint32_t n = 0, fish = 99, meow = 99, i;
        van_set_used = van_norm = 0;
        van_th = 0xFFu;
        for (i = 0; i < 60u; i++) {
            van_since = 0;
            van_next_beat();
            if (van_tp == 1u) {
                n++;
                if (van_thread[van_th][0] == 12u && fish == 99u)
                    fish = n;
                if (van_thread[van_th][0] == 2u && meow == 99u)
                    meow = n;
            }
        }
        *got = (int)(fish * 10u + meow);
    }
    else if (!strcmp(what, "vanfair")) {    /* a test hook: 500 beats in a visit; how unevenly the ordinary topics were told (most minus least; the rule keeps it at 1 or less) */
        static const uint8_t SF[VAN_NSET] = {12, 2, 37, 81, 84, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97};
        uint32_t cnt[VAN_PLAIN] = {0}, i, k, th, mx = 0, mn = 9999;
        for (k = 0; k < sizeof van_th_told; k++)
            van_th_told[k] = 0;
        van_set_used = van_norm = 0;
        van_th = 0xFFu;
        for (i = 0; i < 500u; i++) {
            van_since = 0;
            van_next_beat();
            if (van_tp == 1u && van_th < VAN_PLAIN)
                cnt[van_th]++;
        }
        for (th = 0; th < VAN_PLAIN; th++) {
            uint32_t sp = 0;
            for (k = 0; k < VAN_NSET; k++)
                if (van_thread[th][0] == SF[k])
                    sp = 1;
            if (sp)
                continue;
            if (cnt[th] > mx)
                mx = cnt[th];
            if (cnt[th] < mn)
                mn = cnt[th];
        }
        *got = (int)(mx - mn);
    }
    else if (!strcmp(what, "vanlvl6")) {      /* a test hook: level 6, no progress */
        set.van_lvl = 6;
        set.van_prog = 0;
        *got = 0;
    }
    else if (!strcmp(what, "vanopener"))      /* 1 when the thread now is one of the level-1 openers */
        *got = van_th >= VAN_PLAIN && van_th < VAN_THREADS;
    else if (!strcmp(what, "vanskipopener")) {   /* a test hook: no level-1 opener this visit */
        van_estab = 0;
        *got = 0;
    }
    else if (!strcmp(what, "vanfridge")) {  /* a test hook: the fridge, listening, now */
        van_fridge_start();
        *got = 0;
    }
    else if (!strcmp(what, "vancricketgone"))   /* the cricket's goodbye is among the cards */
        *got = (van_cn > 0u && van_cd[van_cn - 1u] == van_cricket_bye) ? 0 : 1;
    else if (!strcmp(what, "vancricketq"))  /* questions the cricket has left to live */
        *got = van_cr_q;
    else if (!strcmp(what, "vancricket")) { /* a test hook: the "did you hear that" beat now */
        van_cur = 87;
        van_say(P_COOKED, VN_CHOICE, van_beat[87].c[0], van_beat[87].c[1], van_beat[87].c[2], 0);
        van_cr_once = plat_ms() + 2600u;
        van_cr_vol = 0.006f;
        *got = 0;
    }
    else if (!strcmp(what, "vanrdmoved"))   /* the radio has changed chords or key at least twice */
        *got = eo_rd_changes >= 2u ? 1 : 0;
    else if (!strcmp(what, "vanrdkey"))     /* ... and the key it is in, semitones from C, plus 2 */
        *got = eo_rd_tr + 2;
    else if (!strcmp(what, "vanmoment11")) {   /* a test hook: the wall clock now */
        van_cd[0] = "...";
        van_cn = 1;
        van_ci = 0;
        van_mom_start(11u);
        *got = 0;
    }
    else if (!strcmp(what, "vanmoment10")) {   /* a test hook: Meow asleep now */
        van_cd[0] = "...";
        van_cn = 1;
        van_ci = 0;
        van_mom_start(10u);
        *got = 0;
    }
    else if (!strcmp(what, "vanmoment0") || !strcmp(what, "vanmoment1") || !strcmp(what, "vanmoment2") || !strcmp(what, "vanmoment3") || !strcmp(what, "vanmoment4") ||
             !strcmp(what, "vanmoment5") || !strcmp(what, "vanmoment6") || !strcmp(what, "vanmoment7") || !strcmp(what, "vanmoment8") || !strcmp(what, "vanmoment9")) {   /* a test hook: that moment now */
        van_cd[0] = van_beat[88u + (uint32_t)(what[9] - '0')].c[1] ? van_beat[88u + (uint32_t)(what[9] - '0')].c[1] : van_beat[88u + (uint32_t)(what[9] - '0')].c[0];
        van_cn = 1;
        van_ci = 0;
        van_mom_start((uint32_t)(what[9] - '0'));
        *got = 0;
    }
    else if (!strcmp(what, "vanrushn"))     /* skipped long lines in a row so far */
        *got = (int)van_rush_n;
    else if (!strcmp(what, "vanrushok"))    /* 1 while the cards on screen are an ordinary chat beat (the only ones where skipping counts) */
        *got = (int)((van_qs >= 1u || van_beat_seen) && !van_lock);
    else if (!strcmp(what, "vanrush"))      /* how many questions are being brought forward because you are tapping through the talk */
        *got = (int)van_rush_left;
    else if (!strcmp(what, "vanrushsaid"))  /* how many times he has said so this visit */
        *got = (int)van_rush_said;
    else if (!strcmp(what, "vanagain"))     /* extra measurements still due right after this one */
        *got = (int)van_again2;
    else if (!strcmp(what, "vanknock"))     /* the door knock's midrange layers so far */
        *got = (int)eo_knock_trig;
    else if (!strcmp(what, "vanstep"))      /* footsteps' top layers so far */
        *got = (int)eo_step_trig;
    else if (!strcmp(what, "vanplops"))     /* the quiet time's soft bubbles so far */
        *got = (int)eo_fb_trig;
    else if (!strcmp(what, "vanfridgevol")) /* the fridge level in tenths */
        *got = (int)(eo_fridge_vol * 10.0f);
    else if (!strcmp(what, "vanfridgeon"))  /* 1 while the real fridge hum is on */
        *got = (int)eo_fridge_hum;
    else if (!strcmp(what, "vanfoot")) {    /* a test hook: the footsteps beat, on its second card ("Hold on. Let me turn down the radio.") */
        van_cur = 88;
        van_mode = VM_CARDS;
        van_ci = 1;
        van_cn = 3;
        van_cd[0] = van_beat[88].c[0];
        van_cd[1] = van_beat[88].c[1];
        van_cd[2] = van_beat[88].c[2];
        van_card_start(plat_ms());
        *got = 0;
    }
    else if (!strcmp(what, "vannext")) {    /* a test hook: on to the next beat now */
        van_next_beat();
        *got = 0;
    }
    else if (!strcmp(what, "vanqs"))        /* questions answered right this visit */
        *got = van_qs;
    else if (!strcmp(what, "vanoffers"))    /* 10-ISH invitations made this visit */
        *got = pg_offers;
    else if (!strcmp(what, "vancur"))       /* the beat now */
        *got = van_cur;
    else if (!strcmp(what, "vanqsset")) {   /* a test hook: pretend two questions are done */
        van_qs = 2;
        *got = 2;
    }
    else if (!strcmp(what, "vancut")) {     /* a test hook: cut to Van (medium shot) */
        van_cam = 1;
        *got = 1;
    }
    else if (!strcmp(what, "vancuttv")) {   /* a test hook: cut back to the TV */
        van_cam = 3;
        *got = 3;
    }
    else if (!strcmp(what, "vanpcut"))      /* 10-ISH: 1 once the game has waited through half a second of cutaways */
        *got = pg_cut > 500u ? 1 : 0;
    else if (!strcmp(what, "vanprun"))      /* 10-ISH: 0 until the game has run for a second (it waits on every cutaway) */
        *got = pg_run > 1000u ? 1 : 0;
    else if (!strcmp(what, "vanpp"))        /* 10-ISH: your paddle's place, in pixels */
        *got = pg_pp / 16;
    else if (!strcmp(what, "vanpv"))        /* ... Van's */
        *got = pg_vp / 16;
    else if (!strcmp(what, "vanpscore"))    /* ... the points: yours */
        *got = (int)pg_sp;
    else if (!strcmp(what, "vanpvscore"))   /* ... Van's */
        *got = (int)pg_sv;
    else if (!strcmp(what, "vanphint"))     /* ... how many times he has told you how to play */
        *got = (int)pg_hint;
    else if (!strcmp(what, "vanfish")) {  /* a test hook: the long look at the fish now */
        van_fish_start();
        *got = 0;
    }
    else if (!strcmp(what, "vantyped"))
        *got = (int)van_typed(plat_ms());
    else if (!strcmp(what, "vanask")) {   /* a test hook: a question now, the notes sounding; the right key */
        van_since = 0;
        van_question();
        van_done_cards();
        *got = 0;
    } else if (!strcmp(what, "vanwin")) { /* a test hook: the right answer, as if pressed */
        van_answer(van_q_right);
        *got = 0;
    } else if (!strcmp(what, "vanreplaycard"))   /* 1 if the first card on now is one of the "you played it twice" lines */
        *got = (van_cn && (van_cd[0] == van_replay_say[0] || van_cd[0] == van_replay_say[1] || van_cd[0] == van_replay_say[2])) ? 1 : 0;
    else if (!strncmp(what, "vanplay", 7) && ((what[7] >= '0' && what[7] <= '9') || (what[7] == 'c' && what[8] >= '0' && what[8] <= '9'))) {   /* a test hook: vanplayN = a Play question now for the N-semitone interval (level 3, that interval already got right), straight to the keys; vanplaycN keeps the set-up cards */
        uint32_t cards = what[7] == 'c', sm = (uint32_t)atoi(what + 7 + cards);
        set.van_lvl = 3;
        set.van_right |= (uint16_t)(1u << sm);
        van_pl_force = (uint8_t)sm;
        van_since = 0;
        van_question();
        van_pl_force = 0;
        if (!cards)
            van_done_cards();
        *got = van_pl;
    } else if (!strcmp(what, "vanprog3")) {   /* a test hook: three intervals named right at this level */
        set.van_prog = 3;
        *got = 0;
    } else if (!strcmp(what, "vanplnocount")) {   /* a test hook: this Play question has had its count already (so a test of the comments is never interrupted by it) */
        van_pl_cnt = 1;
        *got = 0;
    } else if (!strcmp(what, "vanhardq")) {     /* a test hook: the game is won, the hard level is on and explained, and a question comes now */
        set.van_win |= (uint8_t)(VAN_WIN_WON | VAN_WIN_INTRO);
        set.van_lvl = (uint8_t)VAN_LEVELS;
        set.van_prog = 0;
        van_since = 0;
        van_question();
        van_done_cards();
        *got = 0;
    } else if (!strcmp(what, "vanwon"))         /* the win bits (1 won, 2 hard mode explained, 4 interval master said) */
        *got = set.van_win;
    else if (!strcmp(what, "vanqroot"))         /* the key of the root of the question's notes */
        *got = van_qroot;
    else if (!strcmp(what, "vanplroot"))        /* the key of a Play question's root */
        *got = van_pl_rootk;
    else if (!strcmp(what, "vanharddue"))       /* the question count when he asks again about the hard mode (0: not planned) */
        *got = van_hard_due;
    else if (!strcmp(what, "vanprog5")) {       /* a test hook: five right at this level */
        set.van_prog = 5;
        *got = 0;
    } else if (!strcmp(what, "vanhardsave")) {  /* a test hook: the settings saved as the record from before the hard mode */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_V5_SIZE);
    } else if (!strcmp(what, "vanhardsweep")) { /* a test hook: 300 hard-mode questions (multiple choice and Play): how many were bad (0 is good), and 100000 more if a kind never came up */
        uint32_t i, bad = 0, seen = 0, roots = 0, pls = 0;
        set.van_win |= (uint8_t)(VAN_WIN_WON | VAN_WIN_INTRO);
        set.van_lvl = (uint8_t)VAN_LEVELS;
        set.van_hr = 0x3Fu;
        for (i = 0; i < 300u; i++) {
            uint32_t semi, root, ok;
            set.van_prog = (uint8_t)(i % 7u);
            van_since = 0;
            van_question();
            semi = van_q_semi;
            root = van_pl ? van_pl_rootk : van_qroot;
            ok = van_hb(semi) >= 0 && root + semi <= 26u && root <= 14u;
            if (!van_pl)
                ok = ok && van_q_n == 4u && van_q_right < 4u && van_lbl[van_q_right] == van_iv[semi - 1u].name;
            else
                pls++;
            bad += !ok;
            seen |= 1u << (uint32_t)van_hb(semi);
            roots |= 1u << root;
        }
        set.van_prog = 0;
        *got = (int)(bad + (seen == 0x3Fu ? 0u : 100000u) + (roots > 0x1FFu ? 0u : 100000u) + (pls ? 0u : 100000u));
    } else if (!strcmp(what, "vanplfnok")) {    /* 1 if the count left one to three follow-up cards (a joke and an explainer) */
        *got = (van_pl_fn >= 1u && van_pl_fn <= 3u) ? 1 : 0;
    } else if (!strcmp(what, "vanplfnle1")) {   /* 1 if the count left at most one follow-up card (the explainer is once a sitting) */
        *got = van_pl_fn <= 1u ? 1 : 0;
    } else if (!strcmp(what, "vanplfdone")) {   /* 1 once every queued follow-up card has been shown */
        *got = van_pl_fi >= van_pl_fn ? 1 : 0;
    } else if (!strcmp(what, "vanplexpl")) {    /* the explainers said this sitting (1 bottom row, 2 top row) */
        *got = van_pl_expl;
    } else if (!strcmp(what, "vanplfcheck")) {  /* 1 if every follow-up card of the last count is filled in (no square brackets, no empty card) */
        uint32_t i, ok = 1;
        for (i = 0; i < van_pl_fn; i++) {
            const char *t = van_pl_fb[i];
            ok = ok && t[0] && !strchr(t, '[') && !strchr(t, ']');
        }
        *got = (int)ok;
    } else if (!strcmp(what, "vanplcountforce")) {  /* a test hook: the next wrong note in this Play question is counted out */
        van_pl_cnt = 0;
        van_pl_cnt_force = 1;
        *got = 0;
    } else if (!strcmp(what, "vanplseq"))   /* 1 while the notes are sounding */
        *got = seq_on;
    else if (!strcmp(what, "vanpl"))      /* 1 while a Play question is on */
        *got = van_pl;
    else if (!strcmp(what, "vanplph"))      /* the Play lights: 0 none, 1 root, 2 whole keyboard, 3 solved */
        *got = van_pl_ph;
    else if (!strcmp(what, "vanplmiss"))    /* wrong notes so far in this Play question */
        *got = van_pl_miss;
    else if (!strcmp(what, "vanplseen"))    /* 1 once the first-ever set-up has been told */
        *got = van_pl_told;
    else if (!strcmp(what, "vanplayed"))    /* the Play progress: bit n for n semitones */
        *got = set.van_played;
    else if (!strcmp(what, "vanrightmask")) /* the intervals answered right as named questions: bit n for n semitones */
        *got = set.van_right;
    else if (!strcmp(what, "vanplright")) { /* a test hook: say every named interval has been got right (so Play questions may ask for any) */
        set.van_right = 0x1FFEu;
        *got = 0;
    } else if (!strcmp(what, "vanplv4"))    /* a test hook: the settings saved as the record from before the Play tiers */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_V4_SIZE);
    else if (!strcmp(what, "vanpltier"))    /* the tier of the question now on (1 to 3) */
        *got = van_pl_tier;
    else if (!strncmp(what, "vanplcount", 10) && what[10] >= '0' && what[10] <= '9')   /* the tier count saved for the N-semitone interval (0 to 3; a Play question done before the tiers is 1) */
        *got = van_pl_count_of((uint32_t)atoi(what + 10));
    else if (!strncmp(what, "vanplset", 8) && what[8] >= '0' && what[8] <= '9') {   /* a test hook: vanplsetN = the N-semitone interval has been found right three times (tier 3) */
        uint32_t sm = (uint32_t)atoi(what + 8);
        van_pl_set_count(sm, 3u);
        *got = 0;
    } else if (!strcmp(what, "vanjamunlock")) {   /* a test hook: four intervals played in Play That Interval (the jam opens) */
        set.van_played |= (uint16_t)((1u << 3) | (1u << 4) | (1u << 7) | (1u << 12));
        *got = 0;
    } else if (!strcmp(what, "vanjamunlocked"))
        *got = van_jam_unlocked();
    else if (!strcmp(what, "vanjamseen"))     /* 1 once the first jam has been had (saved) */
        *got = (set.van_seen & VAN_JAM_SEEN) != 0u;
    else if (!strcmp(what, "vanjamdue0")) {   /* a test hook: the jam is due at the next beat */
        van_jam_due = 0;
        *got = 0;
    } else if (!strcmp(what, "vanjamoffer")) {   /* a test hook: he makes the offer now */
        van_jam_offer();
        *got = 0;
    } else if (!strcmp(what, "vanjamstart")) {   /* a test hook: the jam starts now */
        van_jam_start();
        *got = 0;
    } else if (!strcmp(what, "vanjam"))       /* 1 while the jam is on */
        *got = van_jam_on;
    else if (!strcmp(what, "vanjamstate"))    /* 0 your turn, 1 his, 2 winding down */
        *got = van_jam_st;
    else if (!strcmp(what, "vanjamex"))       /* his answers so far */
        *got = van_jam_ex;
    else if (!strcmp(what, "vanjamask"))      /* the interval he is asking for now (semitones; 0 none) */
        *got = van_jam_ask;
    else if (!strncmp(what, "vanjamask", 9) && what[9] >= '0' && what[9] <= '9') {   /* a test hook: he asks for the N-semitone interval now */
        van_jam_do_ask((uint32_t)atoi(what + 9), plat_ms());
        *got = 0;
    } else if (!strcmp(what, "vanjamhits"))   /* intervals he has heard */
        *got = van_jam_hits;
    else if (!strcmp(what, "vanjamnn"))       /* notes of your phrase so far */
        *got = van_jam_nn;
    else if (!strcmp(what, "vanjamoutn"))     /* the notes of his last answer */
        *got = van_jam_outn;
    else if (!strncmp(what, "vanjamout", 9) && what[9] >= '0' && what[9] <= '9')   /* key number of the Nth note of his last answer */
        *got = van_jam_out[what[9] - '0'];
    else if (!strcmp(what, "vanjamoutok")) {  /* 1 if his last answer is all white keys, ends on C, E or G, and has no leap of a fourth or more left open */
        uint32_t i, ok = van_jam_outn >= 3u && van_jam_stable(van_jam_out[van_jam_outn - 1u]);
        for (i = 0; i < van_jam_outn; i++)
            ok = ok && van_jam_white(van_jam_out[i]);
        *got = (int)ok;
    } else if (!strcmp(what, "vanjambeat"))     /* beats of the bed so far */
        *got = van_jam_beat_n > 3u ? 3 : (int)van_jam_beat_n;
    else if (!strcmp(what, "vanjamwind")) {   /* a test hook: he winds down by himself now */
        van_jam_wind(0, plat_ms());
        *got = 0;
    } else if (!strcmp(what, "vanjamcomp")) {   /* a test hook: he plays the showy composed phrase now */
        van_jam_sty_force = 0;
        van_jam_composed(plat_ms());
        van_jam_sty_force = 255u;
        *got = 0;
    } else if (!strcmp(what, "vanjamcompok")) {   /* 1 if the phrase just made is eighteen white-key notes */
        uint32_t i, ok = van_jam_outn >= 16u;
        for (i = 0; i < van_jam_outn; i++)
            ok = ok && van_jam_white(van_jam_out[i]);
        *got = (int)ok;
    } else if (!strncmp(what, "vanjamsty", 9) && what[9] >= '0' && what[9] <= '2' && !what[10]) {   /* a test hook: a composed phrase of that kind (0 showy, 1 jazz, 2 motif) now */
        van_jam_sty_force = (uint8_t)(what[9] - '0');
        van_jam_composed(plat_ms());
        van_jam_sty_force = 255u;
        *got = 0;
    } else if (!strcmp(what, "vanjamstyok")) {   /* 1 if the last composed phrase has 10 to 24 notes, all within keys 5 to 24, and ends on a diatonic tone */
        uint32_t i, ok = van_jam_outn >= 10u && van_jam_outn <= 24u && seq_n == van_jam_outn;
        for (i = 0; i < van_jam_outn; i++)
            ok = ok && van_jam_out[i] >= 3u && van_jam_out[i] <= 23u;
        ok = ok && van_jam_white(van_jam_out[van_jam_outn - 1u]);
        *got = (int)ok;
    } else if (!strcmp(what, "vanjamnoguests")) {   /* a test hook: no guests by chance in the jam (the forced ones still come) */
        van_jam_guests_off = 1;
        *got = 0;
    } else if (!strcmp(what, "vanjamact1") || !strcmp(what, "vanjamact2")) {   /* a test hook: his next turn in the jam is Meow (1) or Simone (2) */
        if (what[9] == '1')
            van_jam_act_force = VJA_MEOW;
        else
            van_jam_fish_force = 1;
        *got = 0;
    } else if (!strcmp(what, "vanjamact"))      /* the guest now: 0 none, 1 Meow, 2 Simone */
        *got = van_jam_act;
    else if (!strcmp(what, "vanjamwater"))
        *got = eo_van_water;
    else if (!strcmp(what, "vanjamvoice"))
        *got = van_jam_voice;
    else if (!strcmp(what, "vanjamsweep")) {   /* a test hook: 300 composed phrases of random kinds; how many were bad (0 is good), and 100000 more if a kind never showed up or two in a row matched */
        uint32_t i, bad = 0, seen = 0, prev = 99u;
        for (i = 0; i < 300u; i++) {
            uint32_t j, ok;
            van_jam_t0 = plat_ms() - 1234u - i * 97u;
            van_jam_composed(plat_ms());
            ok = van_jam_outn >= 10u && van_jam_outn <= 24u && seq_n == van_jam_outn && van_jam_white(van_jam_out[van_jam_outn - 1u]);
            for (j = 0; j < van_jam_outn; j++)
                ok = ok && van_jam_out[j] >= 3u && van_jam_out[j] <= 23u;
            bad += !ok;
            if (van_jam_sty_last == prev)
                bad += 1000u;
            prev = van_jam_sty_last;
            seen |= 1u << van_jam_sty_last;
        }
        *got = (int)(bad + (seen == 7u ? 0u : 100000u));
    } else if (!strcmp(what, "vanjamcoin")) {   /* 1 if the choice to play something composed lands between 40 and 60 percent over 1000 turns */
        uint32_t i, hits = 0;
        van_jam_ex = 3;
        for (i = 0; i < 1000u; i++)
            hits += van_jam_wants_comp();
        *got = (hits >= 400u && hits <= 600u) ? 1 : 0;
    } else if (!strcmp(what, "vanjamhinted"))   /* 1 once he has said you can stop whenever */
        *got = van_jam_hinted;
    else if (!strcmp(what, "vanjamex2")) {   /* a test hook: two answers have gone by */
        van_jam_ex = 2;
        *got = 0;
    } else if (!strcmp(what, "vanjamex5")) {  /* a test hook: five answers have gone by */
        van_jam_ex = 5;
        *got = 0;
    } else if (!strcmp(what, "vanplold"))   /* a test hook: the settings saved as the record from before the Play progress */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_V3_SIZE);
    else if (!strcmp(what, "vanplcmt"))     /* the group of the last Play comment (0 to 5 by distance, 6 below the root, 7 the root again, 8 a count, 9 the keyboard reminder) */
        *got = van_pl_lg;
    else if (!strcmp(what, "vanplcards"))   /* how many cards the Play set-up has */
        *got = van_cn;
    else if (!strcmp(what, "vanmiss")) {   /* a test hook: a wrong answer, as if pressed */
        van_answer(van_q_right ? 0u : 1u);
        *got = 0;
    } else if (!strcmp(what, "vanold")) { /* a test hook: the settings saved as the record from before Van's fields */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_OLD_SIZE);
    } else if (!strcmp(what, "vanhum")) { /* a test hook: the TV hum beat now */
        van_hum_start();
        *got = 0;
    } else if (!strcmp(what, "vansongagain")) {   /* a test hook: the song comes up a second time this sitting; returns 1 if the line shown is the skip line */
        uint32_t k;
        van_song_done = 1;
        van_estab = 0;
        van_again2 = 0;
        van_more_due = 0;
        for (k = 0; k < VAN_THREADS; k++)
            if (van_thread[k][0] == 81u)
                van_force = (uint8_t)k;
        van_next_beat();
        *got = (van_cn == 1u && van_cd[0] && van_cd[0][0] == 'O' && van_cd[0][1] == 'n' && van_cd[0][2] == 'c') ? 1 : 0;
    } else if (!strcmp(what, "vanlock")) {    /* 1 while the cards on screen cannot be tapped through until they have typed */
        *got = (int)van_lock;
    } else if (!strcmp(what, "vanhumok")) {   /* 1 if the static gag is allowed this visit */
        *got = (int)van_hum_ok;
    } else if (!strcmp(what, "vanfishok")) {  /* 1 if the fish is allowed this visit */
        *got = (int)van_fish_ok;
    } else if (!strcmp(what, "vanplpick")) {   /* a test hook: would a Play question come up now (the interval, or 0)? */
        *got = van_pl_pick_semi() ? 1 : 0;
    } else if (!strcmp(what, "vanplcount")) {   /* a test hook: out of 40 asks on this level, how many would be a Play question (a chance, so between 3 and 25 is right) */
        uint32_t k, n = 0;
        for (k = 0; k < 40u; k++) {
            van_pl_prev = 0;
            n += van_pl_pick_semi() ? 1u : 0u;
        }
        *got = (n >= 3u && n <= 25u) ? 1 : 0;
    } else if (!strcmp(what, "vanscanjust")) {   /* a test hook: when due, he just changes the station (never asks first) */
        van_scan_just = 1;
        *got = 0;
    } else if (!strcmp(what, "vanserve")) {   /* a test hook: serve now (as after a point) */
        pg_serve(1);
        *got = 0;
    } else if (!strcmp(what, "vanbx")) {      /* 10-ISH: the ball's place along the field, in pixels */
        *got = pg_bx / 16;
    } else if (!strcmp(what, "vanballmoved")) {   /* 1 once the ball has left the middle */
        *got = pg_bx != PG_W * 8 ? 1 : 0;
    } else if (!strcmp(what, "vanballhide")) {   /* 1 while the ball is not on the field yet after a point */
        *got = plat_ms() < pg_hide_until ? 1 : 0;
    } else if (!strcmp(what, "vankeybright")) {   /* which keys are at full brightness right now, one bit per key */
        uint32_t b, m, d;
        van_key_levels(&b, &m, &d);
        *got = (int)b;
    } else if (!strcmp(what, "vankeymid")) {
        uint32_t b, m, d;
        van_key_levels(&b, &m, &d);
        *got = (int)m;
    } else if (!strcmp(what, "vanrootbright")) {   /* 1 if the root key (C4) is at full brightness right now */
        uint32_t b, m, d;
        van_key_levels(&b, &m, &d);
        *got = (int)((b >> ROOT_MIN) & 1u);
    } else if (!strcmp(what, "vanrootmid")) {
        uint32_t b, m, d;
        van_key_levels(&b, &m, &d);
        *got = (int)((m >> ROOT_MIN) & 1u);
    } else if (!strcmp(what, "vanvoicefx")) {   /* the voice the key you hold sounds in (0xFF: your own) */
        *got = (int)voice_fx;
    } else if (!strcmp(what, "vanhumdone"))   /* the static gag has played since power on */
        *got = van_hum_done;
    else if (!strcmp(what, "vanfishdone"))
        *got = van_fish_done;
    else if (!strcmp(what, "vanlen"))
        *got = (int)van_len();
    else if (!strcmp(what, "mvstage"))
        *got = mv_stage;
    else if (!strcmp(what, "text"))
        *got = (int)eo_text();
    else if (!strcmp(what, "pos"))
        *got = (int)ans_pos;
    else if (!strcmp(what, "len"))
        *got = (int)ans_len;
    else if (!strncmp(what, "ans", 3))      /* ansN: the round's Nth note, as its key */
        *got = ans[atoi(what + 3) % SIMON_MAX_LEN];
    else if (!strcmp(what, "dtwide")) {      /* the widest story line, in pixels (title cards are 214 wide inside the frame) */
        uint32_t a, b, c;
        int w = 0;
        for (a = 0; a < DOGTOR_LEVELS; a++)
            for (b = 0; b < 8u; b++)
                for (c = 0; c < 2u; c++)
                    if (text_w(&FONT_B, dt_story[a][b][c]) > w)
                        w = text_w(&FONT_B, dt_story[a][b][c]);
        for (a = 0; a < DOGTOR_LEVELS - 1u; a++)
            for (c = 0; c < 2u; c++)
                if (text_w(&FONT_B, dt_cliff[a][c]) > w)
                    w = text_w(&FONT_B, dt_cliff[a][c]);
        *got = w;
    } else if (!strcmp(what, "cups")) {
        *got = dt_cups;
    } else if (!strcmp(what, "dtkey"))
        *got = dt_key_now;
    else if (!strcmp(what, "dtq"))
        *got = dt_q_now;
    else if (!strcmp(what, "dtroot"))
        *got = dt_root_now;
    else if (!strcmp(what, "chord0"))
        *got = eo_chord_note[0];
    else if (!strcmp(what, "chord2"))
        *got = eo_chord_note[2];
    else if (!strcmp(what, "bright"))
        *got = (int)bright;
    else if (!strcmp(what, "mid"))
        *got = (int)mid;
    else if (!strcmp(what, "gap"))           /* the lapse's length (0: none this round), and which kind */
        *got = (int)sim_gap_len;
    else if (!strcmp(what, "gaprestart"))
        *got = (int)sim_gap_restart;
    else if (!strcmp(what, "gapat"))
        *got = (int)sim_gap_at;
    else if (!strcmp(what, "seqn"))
        *got = (int)seq_n;
    else if (!strncmp(what, "read", 4)) {    /* a test hook: readN turns the reading times on (1) or off (0) */
        sim_read_on = (uint8_t)atoi(what + 4);
        *got = sim_read_on;
    }
    else if (!strcmp(what, "fxforce"))       /* the effect forced now (0: chance and debuts, as on the device) */
        *got = sim_fx_force;
    else if (!strncmp(what, "fx", 2)) {      /* a test hook: fxN forces her effect N from now on (0: leave it to chance) */
        sim_fx_force = (uint8_t)atoi(what + 2);
        *got = sim_fx_force;
    }
    else if (!strcmp(what, "seqpos"))        /* ms into the sequence now */
        *got = (int)seq_pos;
    else if (!strcmp(what, "back"))          /* this round is played backwards */
        *got = (int)sim_back;
    else if (!strcmp(what, "wishes"))        /* the wishes left */
        *got = (int)sim_wishes;
    else if (!strcmp(what, "seen"))          /* the tricks shown so far this game, a bit each */
        *got = (int)sim_seen;
    else if (!strcmp(what, "crystal"))       /* this round is in the crystal ball */
        *got = (int)sim_crystal;
    else if (!strcmp(what, "stall"))         /* this round's lapse is a held note */
        *got = (int)sim_gap_stall;
    else if (!strcmp(what, "pre"))           /* Simone's pre-roll is on */
        *got = (int)sim_in_preroll();
    else if (!strcmp(what, "wave")) {        /* the movie's wave: the crest's key mask now */
        uint32_t wb = 0, wm = 0, wd = 0;
        movie_wave(&wb, &wm, &wd);
        *got = (int)wb;
    }
    else if (!strcmp(what, "ppscore"))       /* Pitch Please prototype: the score (0..100), the phase, the level, passed */
        *got = (int)(pp_score / 1000);
    else if (!strcmp(what, "ppphase"))
        *got = (int)pp_ph;
    else if (!strcmp(what, "pplvl"))
        *got = (int)pp_lvl;
    else if (!strcmp(what, "pppass"))
        *got = (int)pp_pass;
    else if (!strcmp(what, "pplit"))         /* the key that is lit (a bit mask), 0 = none */
        *got = (int)pp_lit;
    else if (!strcmp(what, "ppfill"))
        *got = pp_fill;
    else if (!strcmp(what, "ppcount"))
        *got = (int)pp_count();
    else if (!strcmp(what, "ppgon"))
        *got = pp_gon;
    else if (!strcmp(what, "pppre"))         /* 1 the splash, 2 the list of creators, 0 neither */
        *got = (int)pp_pre;
    else if (!strcmp(what, "ppcsel"))
        *got = (int)pp_csel;
    else if (!strcmp(what, "ppfx"))          /* her mode-7 effect: 0 none, 1 grooving, 2 trembling */
        *got = (int)pp_fx_mode();
    else if (!strcmp(what, "ppad"))          /* 0 no ad, 1 the gear ad, 2 the AI ad */
        *got = pp_ph == PP_AD ? 1 + (int)pp_ad_k : 0;
    else if (!strcmp(what, "ppbrk"))         /* 1 while the flashing ad-break notice is up */
        *got = pp_ph == PP_AD && plat_ms() - pp_ad_bt < PP_AD_BRK_MS;
    else if (!strcmp(what, "ppauto")) {      /* 1: a perfect test player holds the root of every scored bar */
        pp_auto = 1u;
        *got = 1;
    }
    else if (!strcmp(what, "pplegacy")) {    /* test only: Level 1 on the old 90 bpm grid */
        pp_legacy = 1u;
        *got = 1;
    }
    else if (!strcmp(what, "ppperf"))        /* 1 while the speed readout is on (REC) */
        *got = pp_perf;
    else if (!strcmp(what, "ppfkbs"))        /* Level 3: the bass notes struck so far */
        *got = (int)pp_fk_bs_n;
    else if (!strcmp(what, "ppfksl"))        /* and how many slid in */
        *got = (int)pp_fk_sl_n;
    else if (!strcmp(what, "ppfkcl"))        /* the clav chops */
        *got = (int)pp_fk_cl_n;
    else if (!strcmp(what, "ppfkbr"))        /* the brass stabs */
        *got = (int)pp_fk_br_n;
    else if (!strcmp(what, "ppfkhit"))       /* the ensemble hits (brass stabs struck as one) */
        *got = (int)pp_fk_hit_n;
    else if (!strcmp(what, "ppfkpd"))        /* the pad's chords */
        *got = (int)pp_fk_pd_n;
    else if (!strcmp(what, "ppsplit"))       /* audio blocks whose band was handed to the second core (0 on one core) */
        *got = (int)(rn_split > 1000000u ? 1000000u : rn_split);
    else if (!strcmp(what, "ppglidemode"))   /* the lead's glide setting now (0 plain; 2 and 3 slide and scoop) */
        *got = (int)eo_ppglide;
    else if (!strcmp(what, "pprgsk"))        /* Level 4: the skanks so far */
        *got = (int)pp_rg_sk_n;
    else if (!strcmp(what, "pprgog"))        /* Level 4: the organ bubble hits so far */
        *got = (int)pp_rg_og_n;
    else if (!strcmp(what, "pprkgt"))        /* Level 5: guitar plucks so far */
        *got = (int)pp_rk_gt_n;
    else if (!strcmp(what, "pprktap"))       /* Level 5: tapped runs so far */
        *got = (int)pp_rk_tap_n;
    else if (!strcmp(what, "pprksy"))        /* Level 5: synth riff notes so far */
        *got = (int)pp_rk_sy_n;
    else if (!strcmp(what, "ppnoknob")) {    /* leaves the knob step out of the sound check, for the tests that time a level from it */
        pp_noknob = 1u;
        *got = 1;
    }
    else if (!strcmp(what, "ppsoon"))        /* 1 in the bar where she says she is going to help */
        *got = pp_resc_soon;
    else if (!strcmp(what, "ppresc"))        /* 1 while the root is lit to help a lost player */
        *got = pp_resc;
    else if (!strcmp(what, "ppshades"))      /* 1 while she wears the sunglasses */
        *got = (int)pp_shades;
    else if (!strcmp(what, "ppwig"))         /* 1 while she wears the wig */
        *got = (int)pp_wig;
    else if (!strcmp(what, "ppmswn"))        /* the medley: switch lines said */
        *got = (int)pp_msw_n;
    else if (!strcmp(what, "ppneonn"))       /* Level 16: or a classical song: the running gag, lines said */
        *got = (int)pc_gag_n;
    else if (!strcmp(what, "ppdudeln"))      /* Level 4: times Van has cheered the siren */
        *got = (int)pp_dude_ln;
    else if (!strcmp(what, "ppsololn"))      /* Level 5: times she has announced her solo */
        *got = (int)pp_solo_ln;
    else if (!strcmp(what, "pprkso"))        /* Level 5: solo notes so far */
        *got = (int)pp_rk_so_n;
    else if (!strcmp(what, "pprkcr"))        /* Level 5: crashes so far */
        *got = (int)pp_rk_cr_n;
    else if (!strcmp(what, "pprghn"))        /* Level 4: the horn notes so far */
        *got = (int)pp_rg_hn_n;
    else if (!strcmp(what, "pprgspr"))       /* Level 4: the spring splashes so far */
        *got = (int)pp_rg_spr_n;
    else if (!strcmp(what, "pprgthr"))       /* Level 4: the dub throws so far */
        *got = (int)pp_rg_thr_n;
    else if (!strcmp(what, "ppfkex"))        /* Level 3: the extras so far (dive-bombs, handclaps, vocoder hits) */
        *got = (int)pp_fk_ex_n;
    else if (!strcmp(what, "ppmg"))          /* Level 3: the sustained synth lines so far */
        *got = (int)pp_mg_n;
    else if (!strcmp(what, "ppchant"))       /* Level 2: the "take a chance" chants so far */
        *got = (int)pp_chant_n;
    else if (!strcmp(what, "ppbngt"))        /* Level 9: guitar plucks so far */
        *got = (int)pp_bn_gt_n;
    else if (!strcmp(what, "ppbnfl"))        /* Level 9: flute notes so far */
        *got = (int)pp_bn_fl_n;
    else if (!strcmp(what, "ppbnrim"))       /* Level 9: rim clicks so far */
        *got = (int)pp_bn_rim_n;
    else if (!strcmp(what, "ppbnrich"))      /* Level 9: rich (extended) voicings struck so far */
        *got = (int)pp_bn_rich_n;
    else if (!strcmp(what, "ppbasekey"))     /* the surprise key now, in half steps from C (0: off) */
        *got = (int)pp_basekey;
    else if (!strcmp(what, "ppbqhp"))        /* Level 10: harpsichord plucks so far */
        *got = (int)pp_bq_hp_n;
    else if (!strcmp(what, "ppbqv1"))        /* Level 10: first-violin notes */
        *got = (int)pp_bq_v1_n;
    else if (!strcmp(what, "ppbqv3"))        /* Level 10: the string section's notes */
        *got = (int)pp_bq_v3_n;
    else if (!strcmp(what, "ppswbs"))        /* Level 16: bass sixteenths */
        *got = (int)pp_sw_bs_n;
    else if (!strcmp(what, "ppswld"))        /* Level 16: lead notes */
        *got = (int)pp_sw_ld_n;
    else if (!strcmp(what, "ppswdr"))        /* Level 16: drum hits */
        *got = (int)pp_sw_dr_n;
    else if (!strcmp(what, "ppmbbx"))        /* Level 15: music-box tines */
        *got = (int)pp_mb_bx_n;
    else if (!strcmp(what, "ppmbth"))        /* Level 15: theremin notes */
        *got = (int)pp_mb_th_n;
    else if (!strcmp(what, "ppmbdr"))        /* Level 15: drum hits */
        *got = (int)pp_mb_dr_n;
    else if (!strcmp(what, "pppra"))         /* Level 14: broken-chord notes */
        *got = (int)pp_pr_arp_n;
    else if (!strcmp(what, "ppprb"))         /* Level 14: bass notes */
        *got = (int)pp_pr_bs_n;
    else if (!strcmp(what, "ppprl"))         /* Level 14: tune notes */
        *got = (int)pp_pr_ld_n;
    else if (!strcmp(what, "ppvvmot"))       /* Level 13: motor strokes */
        *got = (int)pp_vv_mot_n;
    else if (!strcmp(what, "ppvvsolo"))      /* Level 13: solo-violin notes */
        *got = (int)pp_vv_solo_n;
    else if (!strcmp(what, "ppvvth"))        /* Level 13: theme notes */
        *got = (int)pp_vv_th_n;
    else if (!strcmp(what, "ppgsorg"))       /* Level 12: organ strikes */
        *got = (int)pp_gs_org_n;
    else if (!strcmp(what, "ppgspn"))        /* Level 12: piano chords */
        *got = (int)pp_gs_pn_n;
    else if (!strcmp(what, "ppgsrun"))       /* Level 12: church-run notes */
        *got = (int)pp_gs_run_n;
    else if (!strcmp(what, "ppgsld"))        /* Level 12: sung notes */
        *got = (int)pp_gs_ld_n;
    else if (!strcmp(what, "ppgsch"))        /* Level 12: choir entries */
        *got = (int)pp_gs_ch_n;
    else if (!strcmp(what, "ppgscl"))        /* Level 12: claps */
        *got = (int)pp_gs_cl_n;
    else if (!strcmp(what, "ppwzoom"))       /* Level 11: bass ooms */
        *got = (int)pp_wz_oom_n;
    else if (!strcmp(what, "ppwzpah"))       /* Level 11: brass pahs */
        *got = (int)pp_wz_pah_n;
    else if (!strcmp(what, "ppwzcl"))        /* Level 11: counter-line notes */
        *got = (int)pp_wz_cl_n;
    else if (!strcmp(what, "ppwzmel"))       /* Level 11: tune notes */
        *got = (int)pp_wz_mel_n;
    else if (!strcmp(what, "ppbqtr"))        /* Level 10: trills */
        *got = (int)pp_bq_tr_n;
    else if (!strcmp(what, "ppbqbr"))        /* Level 10: brass chords */
        *got = (int)pp_bq_br_n;
    else if (!strcmp(what, "ppbqv2"))        /* Level 10: second-violin notes (the round) */
        *got = (int)pp_bq_v2_n;
    else if (!strcmp(what, "ppkeymode"))     /* knob 3: 0 off, 1 surprise, 2 very hard */
        *got = (int)pp_keymode;
    else if (!strcmp(what, "ppbvol"))        /* knob 2: your bass volume, in tenths */
        *got = (int)(eo_ppbvol * 10.0f + 0.5f);
    else if (!strcmp(what, "pptwfig"))       /* Level 18: the figure this bar plays */
        *got = (int)eo_tw_fig;
    else if (!strcmp(what, "ppbossq"))       /* the finale: how much of the fire the chip is being given (0 all of it, 3 the bare minimum) */
        *got = (int)bx_q;
    else if (!strcmp(what, "ppbossus"))      /* the finale: microseconds spent drawing fire (all bands, so far) */
        *got = (int)pp_boss_us;
    else if (!strcmp(what, "ppbossn"))       /* the finale: frames of fire drawn so far */
        *got = (int)pp_boss_n;
    else if (!strcmp(what, "ppbossp"))       /* the finale: how hot she is, percent */
        *got = (int)pp_boss_pc;
    else if (!strcmp(what, "ppeolvl"))
        *got = (int)eo_pplvl;
    else if (!strcmp(what, "pptwnotes"))
        *got = (int)pp_tw_note_n;
    else if (!strcmp(what, "pptwrun"))
        *got = (int)(pp_tw_run_n / 1000u);
    else if (!strcmp(what, "pptwbs"))        /* and its bass notes so far */
        *got = (int)pp_tw_bs_n;
    else if (!strcmp(what, "ppkey"))         /* the band's key now, in half steps above C */
        *got = (int)pp_keysemi;
    else if (!strcmp(what, "ppband"))        /* the band that plays (the medley: each song's level; 16 in a join) */
        *got = (int)pp_band;
    else if (!strcmp(what, "ppmhold"))       /* the medley: 1 in a join, 2 the last chord */
        *got = (int)pp_mhold;
    else if (!strcmp(what, "ppmjoin"))       /* the medley: joins and last chords so far */
        *got = (int)pp_md_join_n;
    else if (!strcmp(what, "pppern"))        /* an eighth now, in ms */
        *got = (int)pp_beat_per;
    else if (!strcmp(what, "ppkeyn"))        /* key changes so far */
        *got = (int)pp_key_n;
    else if (!strcmp(what, "ppdsbs"))        /* Level 8: bass sixteenths so far */
        *got = (int)pp_ds_bs_n;
    else if (!strcmp(what, "ppdsar"))        /* Level 8: arpeggio notes so far */
        *got = (int)pp_ds_ar_n;
    else if (!strcmp(what, "ppdshh"))        /* Level 8: hats so far */
        *got = (int)pp_ds_hh_n;
    else if (!strcmp(what, "ppstrh"))        /* Level 7: Rhodes chords so far */
        *got = (int)pp_st_rh_n;
    else if (!strcmp(what, "ppstso"))        /* Level 7: Rhodes solo notes so far */
        *got = (int)pp_st_so_n;
    else if (!strcmp(what, "ppstth"))        /* Level 7: thunderclaps so far */
        *got = (int)pp_st_th_n;
    else if (!strcmp(what, "ppdrsol"))       /* Level 6: the bridge Solina's chords so far */
        *got = (int)pp_dr_sol_n;
    else if (!strcmp(what, "ppharp"))        /* Level 2: the harp glissandos so far */
        *got = (int)pp_harp_n;
    else if (!strcmp(what, "pppopoct"))      /* Level 2: 1 while the lead doubles an octave up */
        *got = (int)eo_pop_oct;
    else if (!strcmp(what, "pppopstr"))      /* Level 2: the string chords so far */
        *got = (int)pp_pop_str_n;
    else if (!strcmp(what, "ppglide"))       /* the melody notes that slid into place so far */
        *got = (int)pp_glide_n;
    else if (!strcmp(what, "ppbuild"))       /* Level 2: 0, or 1 and 2 in the two bars of the build into the repeat */
        *got = pp_build;
    else if (!strcmp(what, "ppstab"))        /* the chord stabs struck so far */
        *got = (int)pp_stab_n;
    else if (!strcmp(what, "ppwsh"))         /* how many times the opening whoosh has played */
        *got = (int)eo_wsh_trig;
    else if (!strcmp(what, "ppper"))         /* an eighth in ms (375 on Level 1) */
        *got = (int)pp_beat_per;
    else if (!strcmp(what, "pplag"))         /* the last kick's lateness on Level 1, in ms */
        *got = (int)pp_lag_last;
    else if (!strcmp(what, "ppxn"))          /* how many jazz colour notes sound over the chord now */
        *got = (eo_xnote[0] >= 0) + (eo_xnote[1] >= 0) + (eo_xnote[2] >= 0);
    else if (!strcmp(what, "pppadn"))        /* how many notes the floating pad holds */
        *got = (eo_padnote[0] >= 0) + (eo_padnote[1] >= 0) + (eo_padnote[2] >= 0);
    else if (!strcmp(what, "ppvv"))          /* your note's loudness, in thousandths (0.224 now: 30% under the old 0.32) */
        *got = (int)(voice_vel * 1000.0f + 0.5f);
    else if (!strcmp(what, "ppadg"))         /* the music's level in percent: 70 during an ad break, 100 otherwise */
        *got = (int)(eo_ad_gain * 100.0f + 0.5f);
    else if (!strcmp(what, "ppprem"))        /* 1 while the Premium card is up */
        *got = pp_ph == PP_AD && pp_ad_pf;
    else if (!strcmp(what, "ppadcard"))      /* which card of the ad: 1 the thumbnail, 2 the call to action */
        *got = pp_ph == PP_AD ? (pp_ad_el >= PP_AD_CARD_MS ? 2 : 1) : 0;
    else if (!strncmp(what, "pptopset", 8)) {  /* "pptopsetN": the levels passed so far are N (a test starts on a later level without playing the earlier ones) */
        PP_TOP = (uint8_t)(what[9] ? (what[8] - '0') * 10 + (what[9] - '0') : what[8] - '0');
        *got = (int)PP_TOP;
    }
    else if (!strncmp(what, "ppadseq", 7)) {   /* "ppadseqN": the next ad is number N (0 and 1 the thumbnails, 2 to 6 the pool); the test names it */
        pp_ad_init = 1u;
        pp_ad_seq = (uint8_t)(what[8] ? (what[7] - '0') * 10 + (what[8] - '0') : what[7] - '0');
        *got = (int)pp_ad_seq;
    }
    else if (!strncmp(what, "ppadshow", 8)) {  /* "ppadshowN": swap the ad on screen for number N and start it again (the screenshots of each ad) */
        pp_ad_k = (uint8_t)(what[9] ? (what[8] - '0') * 10 + (what[9] - '0') : what[8] - '0');
        pp_ad_t0 = plat_ms();
        pp_ad_el = 0u;
        *got = (int)pp_ad_k;
    }
    else if (!strcmp(what, "pppluck"))       /* the groove's bass notes struck so far */
        *got = (int)pp_pluck_n;
    else if (!strcmp(what, "ppmel"))         /* melody notes since the level began */
        *got = (int)pp_mel_n;
    else if (!strcmp(what, "ppvox"))         /* syllables of the ad's voice so far */
        *got = (int)pp_vox_n;
    else if (!strcmp(what, "ppjam"))         /* steps of the ad's jingle so far */
        *got = (int)pp_jam_n;
    else if (!strcmp(what, "ppsnr"))         /* snare hits so far */
        *got = (int)eo_snare_trig;
    else if (!strcmp(what, "ppbed"))         /* notes of the sound check's bed so far */
        *got = (int)pp_bed_n;
    else if (!strcmp(what, "ppsys"))         /* system lines posted this level (the bot, the kicks) */
        *got = pc_nsys;
    else if (!strcmp(what, "ppconv"))        /* lines chatters have said to each other this level */
        *got = pc_ncv;
    else if (!strcmp(what, "ppnudge"))       /* the help ladder's chatter nudges */
        *got = pc_nnudge;
    else if (!strcmp(what, "ppthin"))        /* bars the help ladder has thinned */
        *got = pp_thin_n;
    else if (!strcmp(what, "ppoffmin"))      /* the soonest a delayed chat line came after its bar began (ms) */
        *got = (int)pc_offmin;
    else if (!strcmp(what, "ppoffmax"))      /* the latest (ms) */
        *got = (int)pc_offmax;
    else if (!strcmp(what, "ppoffn"))        /* how many delayed lines came */
        *got = (int)pc_offn;
    else if (!strcmp(what, "ppadnext"))      /* the test takes the next ad in the round (and so uses it up) */
        *got = (int)pp_ad_pick();
    else if (!strcmp(what, "ppevt"))         /* surprise events said this level */
        *got = pc_nevt;
    else if (!strcmp(what, "pplast"))        /* how the last round went: 0 none, 1 missed, 2 passed, 3 great */
        *got = pc_last;
    else if (!strcmp(what, "ppvpeak"))       /* the peak viewers of this stream */
        *got = (int)pp_vpeak;
    else if (!strcmp(what, "ppfree"))        /* free chat lines this level */
        *got = pc_nfree;
    else if (!strcmp(what, "pplate"))        /* late arrivals */
        *got = pc_nlate;
    else if (!strcmp(what, "ppecho"))        /* lines repeated by someone else */
        *got = pc_necho;
    else if (!strcmp(what, "ppcb"))          /* the kick callback said (0 or 1) */
        *got = pc_cb_done;
    else if (!strcmp(what, "ppwash"))        /* the colour wash: 0 off, else 1 plus the colour */
        *got = pp_won ? 1 + (int)pp_wk : 0;
    else if (!strcmp(what, "ppcrick"))       /* cricket chirps in the dark room */
        *got = pp_crk_n;
    else if (!strcmp(what, "ppping"))        /* the chat pings in her opening */
        *got = pp_ping_n;
    else if (!strcmp(what, "pptype"))        /* her keyboard clicks in the opening */
        *got = pp_type_n;
    else if (!strcmp(what, "ppface"))        /* her face (0 idle, 1 playing, 2 surprised, 3 grooving, 4 excited, 5 cringe) */
        *got = (int)look_face;
    else if (!strcmp(what, "ppcur"))         /* the mouse pointer's x (-99: none) */
        *got = (int)pp_cur_x;
    else if (!strcmp(what, "ppstory"))       /* lines of her story said this level */
        *got = pc_nstory;
    else if (!strcmp(what, "ppvan"))         /* lines Van has said this level */
        *got = pc_nvan;
    else if (!strcmp(what, "pplight"))       /* lighting zones on her stage */
        *got = pp_light_n;
    else if (!strcmp(what, "ppprank"))       /* pranks this level */
        *got = pc_npr;
    else if (!strcmp(what, "pptout"))        /* pranksters timed out this level */
        *got = pc_tout;
    else if (!strcmp(what, "ppkick"))        /* pranksters the mod has kicked this level */
        *got = pc_kicked;
    else if (!strcmp(what, "ppmsg"))         /* chat messages posted this level */
        *got = (int)pc_nmsg;
    else if (!strcmp(what, "pphint"))        /* of those, the Helper's hints */
        *got = (int)pc_nhint;
    else if (!strcmp(what, "ppview"))
        *got = (int)pp_view;
    else if (!strcmp(what, "pphearts"))
        *got = (int)pp_hearts;
    else if (!strcmp(what, "pptop"))
        *got = (int)PP_TOP;
    else if (!strcmp(what, "ppgroove"))
        *got = (int)pp_groove;
    else if (!strcmp(what, "ppemb"))
        *got = pp_emb;
    else if (!strcmp(what, "ppsec"))
        *got = pp_sec;
    else if (!strcmp(what, "ppbar"))
        *got = pp_bar;
    else if (!strcmp(what, "pppz"))          /* the pause: 0 playing, 1 paused, 2 the count-in */
        *got = pp_pz;
    else if (!strcmp(what, "pppzn"))         /* pauses so far */
        *got = (int)pp_pz_n_total;
    else if (!strcmp(what, "pppzclk"))       /* count-in clicks so far */
        *got = (int)pp_pz_clicks;
    else if (!strcmp(what, "pppoff"))        /* the ms the stream has spent paused (rounded to 100 ms) */
        *got = (int)(pp_poff / 100u);
    else if (!strcmp(what, "pppzsame"))      /* 1 if the beat is in the bar it was in when the pause began */
        *got = pp_tbar == pp_pz_bar;
    else if (!strcmp(what, "pprootpc"))      /* the root the band plays this bar, 0 C to 11 B, in the key it sounds in */
        *got = pp_ch_now < PP_NCH ? (int)(((int32_t)PP_CH[pp_ch_now][0] + pp_keysemi + 24) % 12) : -1;
    else if (!strcmp(what, "pptbar"))        /* the bar the beat is in */
        *got = pp_tbar;
    else if (!strcmp(what, "ppbeat"))        /* 1 while the band plays */
        *got = pp_beat_on;
    else if (!strcmp(what, "ppchkpad"))      /* 1 while the sound check plays its own organ pad (not the level's instruments) */
        *got = (int)eo_ppchk;
    else if (!strcmp(what, "pphome"))        /* how many of her "home" lines (after the chord step) have posted */
        *got = (int)pp_home_n;
    else if (!strcmp(what, "ppchk3"))        /* the sound check's third chord voice now (-1 none; step 2 puts the G of the C chord there) */
        *got = (int)eo_chord_note[2];
    else if (!strcmp(what, "ppstep"))        /* the sound check's step (0, 1) */
        *got = (int)pp_pro_step;
    else if (!strcmp(what, "ppon"))
        *got = (int)pp_on;
    else if (!strcmp(what, "wnph"))          /* Wrong Note: the phase (0 title, 1 listen, 2 spot, 4 right, 5 teach, 6 he talks before a melody, 7 level up, 8 done, 9 a question) */
        *got = (int)wn.ph;
    else if (!strcmp(what, "wnlvl"))
        *got = (int)wn.lvl;
    else if (!strcmp(what, "wnprog"))        /* rounds found first try at this level */
        *got = (int)wn.prog;
    else if (!strcmp(what, "wntop"))         /* levels passed (saved) */
        *got = (int)WN_TOP;
    else if (!strcmp(what, "wnmet"))         /* 1: he has introduced himself (saved) */
        *got = (WN_SAVE & WN_MET) != 0;
    else if (!strcmp(what, "wnboxes"))       /* the numbered boxes, and whether they are bars */
        *got = (int)wn.p.nbox;
    else if (!strcmp(what, "wnbybar"))
        *got = (int)wn.p.bybar;
    else if (!strcmp(what, "wnleft"))        /* how many wrong ones are still to find */
        *got = (int)wn_count(wn.p.bad & ~wn.found);
    else if (!strcmp(what, "wntalk"))        /* which of his cards before a melody (0-based) */
        *got = (int)wn.card - (int)wn.run;
    else if (!strcmp(what, "wnopen"))        /* Wrong Note: 1: you may answer now */
        *got = (int)wn.open;
    else if (!strcmp(what, "wnchord"))       /* the pad's chord, as a degree of the scale (0 to 6; -1: none) */
        *got = (int)wnc_now;
    else if (!strcmp(what, "wnchordok")) {   /* 1: a melody plays and the chord is this bar's */
        uint32_t bar = 8u * wnb_per, t = seq_pos - wn.one_at;
        if (seq_pos >= wn.two_at) {
            t = seq_pos - wn.two_at;
            t -= wn.p.root1 != wn.p.root2 ? t < bar / 2u ? t : bar / 2u : 0u;   /* (the new root alone first) */
        }
        *got = seq_on && seq_pos >= wn.one_at && wnc_bars && wnc_now == (int32_t)wnc_ch[t / bar < wnc_bars ? t / bar : wnc_bars - 1u];
    } else if (!strcmp(what, "wnquiet"))       /* 1: a quiet moment */
        *got = (int)wn.quiet;
    else if (!strcmp(what, "wnhush"))        /* 1: the music has stopped for a joke */
        *got = (int)wn.hush;
    else if (!strcmp(what, "wntold"))        /* 1: he has told you who plays the wrong notes */
        *got = (int)wn_told();
    else if (!strcmp(what, "wnlive"))        /* 1: this round has not been heard to the end yet, nor replayed */
        *got = (int)wn.live;
    else if (!strcmp(what, "wnbeat"))        /* the office beat: 0 off, else how many parts (1 to 5) */
        *got = wnb_on ? (int)wnb_lay : 0;
    else if (!strcmp(what, "wnrest"))        /* 1: the beat has dropped out */
        *got = wnb_rest != 0;
    else if (!strcmp(what, "wnontime"))      /* 1: both plays start on one of the beat's half bars */
        *got = seq_on && (wnb_pos + 80u * wnb_per + wn.one_at - seq_pos) % (4u * wnb_per) == 0u && (wn.two_at - wn.one_at) % (4u * wnb_per) == 0u;
    else if (!strcmp(what, "wnbasskey"))     /* the root the bass is on, as a key */
        *got = (int)wns_root - KEY_NOTE0;
    else if (!strcmp(what, "wnbassmoved"))   /* 1: the beat and the pads are on the second root */
        *got = wns_root == KEY_NOTE0 + (int32_t)wn.p.root2;
    else if (!strcmp(what, "wnrootnow"))     /* and the root of the play that is sounding */
        *got = (int)(wnb_turn <= seq_pos ? wn.p.root2 : wn.p.root1);
    else if (!strncmp(what, "wntopset", 8)) {   /* "wntopsetN": the levels passed are N, and he has introduced himself (a test starts on a later level) */
        WN_SAVE = (uint8_t)((what[9] ? (what[8] - '0') * 10 + (what[9] - '0') : what[8] - '0') | WN_MET);
        *got = (int)WN_TOP;
    } else if (!strncmp(what, "wnoldsave", 9)) {   /* "wnoldsaveN": as saved before 0.55.298: N levels, no introduction */
        WN_SAVE = (uint8_t)(what[9] - '0');
        *got = (int)WN_TOP;
    } else if (!strncmp(what, "wnprogset", 9)) {   /* "wnprogsetN": N rounds already found at this level */
        wn.prog = (uint8_t)(what[9] - '0');
        wn_layers();
        *got = (int)wn.prog;
    } else if (!strncmp(what, "wnclear", 7)) {   /* "wnclear1": this round has nothing wrong; "wnclear0": box 2 is wrong (only what the answer is, not the notes) */
        wn.p.bad = what[7] == '1' ? 0u : 2u;
        *got = 1;
    } else if (!strcmp(what, "wnrootmoved"))     /* 1: the two plays have different roots */
        *got = wn.p.root1 != wn.p.root2;
    else if (!strcmp(what, "wnhitright")) {  /* test hooks, as a key pressed: a wrong box not found yet (or ALL CLEAR), and a box that is not an answer */
        uint32_t k = 0, left = wn.p.bad & ~wn.found & 0xFFu;
        while (left && !(left >> k & 1u))
            k++;
        wn_press(1u << WN_POS_KEY[left ? k : wn.p.nbox], 0);
        *got = 1;
    } else if (!strcmp(what, "wnhitlast")) {   /* the second one, when the round has two (nothing otherwise) */
        uint32_t k = 0, left = wn.p.bad & ~wn.found & 0xFFu;
        while (left && !(left >> k & 1u))
            k++;
        if ((wn.ph == WN_SPOT || wn.ph == WN_LISTEN) && left)
            wn_press(1u << WN_POS_KEY[k], 0);
        *got = 1;
    } else if (!strcmp(what, "wnhitwrong")) {
        uint32_t k = 0;
        while (wn.p.bad >> k & 1u)
            k++;
        wn_press(1u << WN_POS_KEY[k], 0);
        *got = 1;
    } else if (!strcmp(what, "wnhitclear")) {
        wn_press(1u << WN_POS_KEY[wn.p.nbox], 0);
        *got = 1;
    } else if (!strncmp(what, "wnshotset", 9)) {   /* "wnshotsetN": the next right answer's camera shot */
        wn_force_shot = (uint8_t)(what[10] ? (what[9] - '0') * 10 + (what[10] - '0') : what[9] - '0');
        *got = (int)wn_force_shot;
    } else if (!strcmp(what, "wncard"))      /* the story card showing (255: none) */
        *got = (int)wn.card;
    else if (!strcmp(what, "wnshot"))
        *got = (int)wn.shot;
    else if (!strcmp(what, "wnlitok")) {   /* 1: a melody note is sounding and its answer key (its own number, or its bar's), and only that, is brightly lit */
        uint32_t pl = 0;
        int32_t sn = wn_sounding(&pl);
        *got = sn >= 0 && WN_MEL(pl) && bright == 1u << WN_POS_KEY[wn.sq_box[sn]];
    } else if (!strcmp(what, "wnplay")) {    /* which play is sounding now: 1 or 2 (0: the root, or nothing) */
        uint32_t pl = 0;
        *got = wn_sounding(&pl) >= 0 && WN_MEL(pl) ? (int)pl : 0;
    } else if (!strcmp(what, "wnsaid"))      /* how many lines he has said this visit */
        *got = (int)wn.said_n;
    else if (!strcmp(what, "tefit"))         /* Transpose Echo: 1 when every line of his fits his box */
        *got = (int)te_fit();
    else if (!strcmp(what, "teph"))          /* Transpose Echo: the phase (0 title, 1 listen, 2 spot, 3 finish, 4 right, 5 miss, 6 memo, 7 level up, 8 done) */
        *got = (int)te.ph;
    else if (!strcmp(what, "telvl"))
        *got = (int)te.lvl;
    else if (!strcmp(what, "teprog"))        /* rounds right at this level */
        *got = (int)te.prog;
    else if (!strcmp(what, "tetop"))         /* levels passed (saved) */
        *got = (int)TE_TOP;
    else if (!strcmp(what, "telen"))
        *got = (int)te.r.n;
    else if (!strcmp(what, "teat"))          /* the note he strains on */
        *got = (int)te.r.at;
    else if (!strcmp(what, "tecur"))         /* the note you play next */
        *got = (int)te.cur;
    else if (!strcmp(what, "teend"))         /* you play up to here */
        *got = (int)te.end;
    else if (!strcmp(what, "tewant"))        /* the key you should play next */
        *got = (int)te_echo_key(&te.r, te.cur);
    else if (!strcmp(what, "testrain"))      /* the key he strains on */
        *got = (int)te.r.strain;
    else if (!strcmp(what, "tewrong"))       /* how he got it wrong (0: he got it right) */
        *got = (int)te.r.wrong;
    else if (!strcmp(what, "teiv"))          /* the interval (5: up a fourth) */
        *got = (int)te.r.iv;
    else if (!strcmp(what, "tehup"))         /* 1: the root has jumped */
        *got = (int)te.hup;
    else if (!strcmp(what, "tedrone"))       /* the drone's key (-1: off) */
        *got = eo_drone_note >= 0 ? eo_drone_note - KEY_NOTE0 : -1;
    else if (!strcmp(what, "teage"))         /* his vocal age */
        *got = (int)te_age;
    else if (!strcmp(what, "testreak"))
        *got = (int)te.streak;
    else if (!strcmp(what, "teextra"))       /* notes he added for the streak */
        *got = (int)te.extra;
    else if (!strcmp(what, "testep"))
        *got = (int)te.step;
    else if (!strcmp(what, "tesaid"))
        *got = (int)te.said_n;
    else if (!strcmp(what, "tevol"))         /* the sequence's loudness now (percent; 0 the usual) */
        *got = (int)seq_vol;
    else if (!strcmp(what, "telit")) {       /* the bright keys now, without the ones held */
        uint32_t b, m, d;
        te_key_levels(&b, &m, &d);
        *got = (int)(b & ~ui.keys);
    } else if (!strcmp(what, "telitsong")) {   /* the kind of note sounding now (te's TQ_*: 2 his, 6 the echo), when its key is lit (0: none lit) */
        uint32_t b, m, d;
        int32_t sn = te_sounding();
        te_key_levels(&b, &m, &d);
        *got = sn >= 0 && (b & (1u << seq_key[sn])) ? (int)te.sq_tag[sn] : 0;
    } else if (!strcmp(what, "temid")) {     /* the root's key lit (mid) now (-1: none) */
        uint32_t b, m, d, k2;
        te_key_levels(&b, &m, &d);
        *got = -1;
        for (k2 = 0; k2 < 27u; k2++)
            if (m == 1u << k2)
                *got = (int)k2;
    } else if (!strcmp(what, "tetrust")) {   /* test hooks: the next round he gets the note right / wrong; with / without confusion */
        te_force_trust = 1;
        *got = 1;
    } else if (!strcmp(what, "tenotrust")) {
        te_force_trust = 2;
        *got = 1;
    } else if (!strcmp(what, "teconf")) {
        te_force_conf = 1;
        *got = 1;
    } else if (!strcmp(what, "tenoconf")) {
        te_force_conf = 2;
        *got = 1;
    } else if (!strcmp(what, "tehitright")) {   /* as a key pressed: the note to play, or the one a half step above it */
        te_press(1u << te_echo_key(&te.r, te.cur), 0);
        *got = 1;
    } else if (!strcmp(what, "tehitwrong")) {
        te_press(1u << (te_echo_key(&te.r, te.cur) + 1u), 0);
        *got = 1;
    } else if (!strcmp(what, "tehitstrain")) {  /* the key he strains on (right on a trust round, wrong otherwise) */
        te_press(1u << te.r.strain, 0);
        *got = 1;
    } else if (!strcmp(what, "terepall")) {     /* every note you play, right */
        while ((te.ph == TE_SPOT || te.ph == TE_LISTEN) && te.cur < te.end)
            te_press(1u << te_echo_key(&te.r, te.cur), 0);
        *got = 1;
    } else if (!strcmp(what, "teoldsave")) {    /* the settings saved as the record from before gx2 (56 bytes) */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_V7_SIZE);
    } else if (!strncmp(what, "tetopset", 8)) {   /* "tetopsetN": the levels passed are N */
        TE_TOP = (uint8_t)(what[9] ? (what[8] - '0') * 10 + (what[9] - '0') : what[8] - '0');
        *got = (int)TE_TOP;
    } else if (!strncmp(what, "teprogset", 9)) {  /* "teprogsetN": N rounds already right at this level */
        te.prog = (uint8_t)(what[9] - '0');
        *got = (int)te.prog;
    } else if (!strncmp(what, "teageset", 8)) {   /* "teagesetNN": his vocal age */
        te_age = (uint8_t)((what[8] - '0') * 10 + (what[9] - '0'));
        *got = (int)te_age;
    }
    else if (!strcmp(what, "tsph"))          /* Tweet Sheet: the phase (0 title, 1 root, 2 read, 3 teach, 4 sing, 5 their line, 6 memo, 7 level up, 8 done) */
        *got = (int)ts.ph;
    else if (!strcmp(what, "tslvl"))
        *got = (int)ts.lvl;
    else if (!strcmp(what, "tsprog"))        /* phrases read clean at this level */
        *got = (int)ts.prog;
    else if (!strcmp(what, "tstop"))         /* levels passed (saved) */
        *got = (int)TS_TOP;
    else if (!strcmp(what, "tslen"))
        *got = (int)ts.p.n;
    else if (!strcmp(what, "tscur"))         /* the note to play next (0-based) */
        *got = (int)ts.cur;
    else if (!strcmp(what, "tsmiss"))        /* misses in this phrase */
        *got = (int)ts.miss;
    else if (!strcmp(what, "tskey"))         /* the phrase's key: 0 C, 1 G, 2 F, 3 D */
        *got = (int)ts.p.key;
    else if (!strcmp(what, "tswant"))        /* the keyboard key of the note to play */
        *got = ts.cur < ts.p.n ? (int)ts_note_key(ts.cur) : -1;
    else if (!strcmp(what, "tscard"))        /* the quiet card showing (255: none) */
        *got = (int)ts.card;
    else if (!strcmp(what, "tssag"))         /* the wire's sag now, in pixels */
        *got = (int)ts_sag_amt(plat_ms());
    else if (!strcmp(what, "tssaid"))
        *got = (int)ts.said_n;
    else if (!strcmp(what, "tshint"))        /* 1: the right key glows (after a miss) */
        *got = (int)ts.hint;
    else if (!strcmp(what, "tsdimok"))       /* 1: the only dim key is the note to play */
        *got = ts.cur < ts.p.n && dim == 1u << ts_note_key(ts.cur);
    else if (!strcmp(what, "tsnocard")) {    /* a test hook: clean rounds show no quiet card */
        ts_force_card = 1;
        *got = 1;
    } else if (!strcmp(what, "tshitright")) {   /* test hooks, as a key pressed: the note to play, or the key above it */
        ts_press(1u << ts_note_key(ts.cur), 0);
        *got = 1;
    } else if (!strcmp(what, "tshitwrong")) {
        ts_press(1u << (ts_note_key(ts.cur) + 1u), 0);
        *got = 1;
    } else if (!strcmp(what, "tsreadall")) {    /* every note of the phrase, right */
        while (ts.ph == TW_READ && ts.cur < ts.p.n)
            ts_key_hit(ts_note_key(ts.cur));   /* (straight to the reading: a seat swap's flight does not hold it up) */
        *got = 1;
    } else if (!strcmp(what, "tspigeon")) {    /* a test hook: the next phrase has the pigeon in it */
        ts_force_pg = 1;
        *got = 1;
    } else if (!strcmp(what, "tsswapnext")) {  /* a test hook: the next phrase has a seat swap */
        ts_force_swap = 1;
        *got = 1;
    } else if (!strcmp(what, "tshaspg")) {     /* 1: the pigeon is in this phrase */
        uint32_t i, h = 0;
        for (i = 0; i < ts.p.n; i++)
            h |= ts.p.bird[i] == TB_PIGEON;
        *got = (int)h;
    } else if (!strcmp(what, "tspgn"))         /* the pigeon's visits so far */
        *got = (int)ts.pg_n;
    else if (!strcmp(what, "tsswapat"))        /* the seat swap comes after this many notes (0: none this phrase) */
        *got = (int)ts.swap_at;
    else if (!strcmp(what, "tsswaps"))         /* seat swaps so far this visit */
        *got = (int)ts.swaps;
    else if (!strcmp(what, "tshop"))           /* 1: a bird is on your wrong wire right now */
        *got = ts.ph == TW_TEACH && plat_ms() - ts.miss_t0 >= TS_HOP_TO && plat_ms() - ts.miss_t0 < TS_HOP_BACK;
    else if (!strcmp(what, "tshopbird"))       /* the bird that hopped (0 dog, 1 fish, 2 horse, 3 pigeon) */
        *got = (int)ts.hop_bird;
    else if (!strncmp(what, "tstopset", 8)) {   /* "tstopsetN": the levels passed are N */
        TS_TOP = (uint8_t)(what[9] ? (what[8] - '0') * 10 + (what[9] - '0') : what[8] - '0');
        *got = (int)TS_TOP;
    } else if (!strncmp(what, "tsprogset", 9)) {  /* "tsprogsetN": N phrases already read clean at this level */
        ts.prog = (uint8_t)(what[9] - '0');
        *got = (int)ts.prog;
    }
    else if (!strcmp(what, "cdph"))          /* Chord Detective: the phase (0 title, 1 brief, 2 listen, 3 lineup, 4 solved, 5 arrest, 6 teach, 7 memo, 8 level up, 9 done) */
        *got = (int)cd.ph;
    else if (!strcmp(what, "cdlvl"))
        *got = (int)cd.lvl;
    else if (!strcmp(what, "cdprog"))        /* cases solved first try at this level */
        *got = (int)cd.prog;
    else if (!strcmp(what, "cdtop"))         /* levels passed (saved) */
        *got = (int)CD_TOP;
    else if (!strcmp(what, "cdlen"))
        *got = (int)cd.p.n;
    else if (!strcmp(what, "cdnopt"))        /* suspects in the lineup */
        *got = (int)cd.p.nopt;
    else if (!strcmp(what, "cdcase"))
        *got = (int)cd.p.cs;
    else if (!strcmp(what, "cdhome"))        /* home, as semitones from C */
        *got = (int)cd.p.home;
    else if (!strcmp(what, "cdmoved"))       /* 1: home is not C */
        *got = cd.p.home != 0;
    else if (!strcmp(what, "cdfx"))          /* the effect on screen: 0 none, 1 the smash zoom, 2 the whip */
        *got = (int)cd.fx;
    else if (!strcmp(what, "cdsmash")) {     /* a test hook: he says the "slop" outburst now (it smashes in on his face) */
        cd.smash_t = plat_ms() - 10000u;
        cd_say(CD_L_ASIDE2[4], "", 0);
        *got = (int)cd.fx;
    } else if (!strcmp(what, "cdmutter"))
        *got = (int)cd.mutter;
    else if (!strcmp(what, "cdsaid"))
        *got = (int)cd.said_n;
    else if (!strcmp(what, "cdfit"))         /* the tallest of his lines in the words' box (pixels) */
        *got = (int)cd_fit_max();
    else if (!strcmp(what, "cdfitok"))       /* 1: every line fits the words' box above the key hint (72 pixels) */
        *got = cd_fit_max() <= 72;
    else if (!strcmp(what, "cdchord"))       /* the chord voices sounding now: how many */
        *got = (eo_chord_note[0] >= 0) + (eo_chord_note[1] >= 0) + (eo_chord_note[2] >= 0);
    else if (!strcmp(what, "cdrev"))         /* how many slots show their numeral */
        *got = (cd.rev[0] != 0xFFu) + (cd.rev[1] != 0xFFu) + (cd.rev[2] != 0xFFu) + (cd.rev[3] != 0xFFu) + (cd.rev[4] != 0xFFu);
    else if (!strcmp(what, "cdrevall"))      /* 1: every slot shows its numeral */
        *got = (cd.rev[0] != 0xFFu) + (cd.rev[1] != 0xFFu) + (cd.rev[2] != 0xFFu) + (cd.rev[3] != 0xFFu) + (cd.rev[4] != 0xFFu) == cd.p.n;
    else if (!strcmp(what, "cdrightkey"))    /* the culprit's key */
        *got = (int)CD_OPT_KEY[cd.p.ans];
    else if (!strcmp(what, "cdkind"))        /* the case's kind: 0 you solve, 1 he accuses one first, 2 a planted light */
        *got = (int)cd.kind;
    else if (!strncmp(what, "cdkindset", 9)) {   /* "cdkindsetN": the next case is of kind N */
        cd.force_kind = (uint8_t)(what[9] - '0');
        *got = (int)cd.force_kind;
    } else if (!strcmp(what, "cdtrickkey"))  /* the key of the suspect he accuses, or of the planted light */
        *got = (int)CD_OPT_KEY[cd.trick];
    else if (!strcmp(what, "cdtrickright"))  /* 1: his accused suspect is the culprit */
        *got = cd.trick == cd.p.ans;
    else if (!strcmp(what, "cdtrickwrong")) {   /* a test hook: make his accused suspect (or the planted one) an innocent one */
        if (cd.trick == cd.p.ans)
            cd.trick = (uint8_t)((cd.p.ans + 1u) % cd.p.nopt);
        *got = 1;
    } else if (!strcmp(what, "cdlit")) {     /* the keys lit bright now, as a bit per key */
        uint32_t b2 = 0, m2 = 0, d2 = 0;
        cd_key_levels(&b2, &m2, &d2);
        *got = (int)b2;
    } else if (!strcmp(what, "cdtricklit")) {   /* 1: the trick suspect's key is lit bright now (the planted light) */
        uint32_t b2 = 0, m2 = 0, d2 = 0;
        cd_key_levels(&b2, &m2, &d2);
        *got = (b2 >> CD_OPT_KEY[cd.trick]) & 1u;
    } else if (!strcmp(what, "cdmid")) {     /* the keys lit half now */
        uint32_t b2 = 0, m2 = 0, d2 = 0;
        cd_key_levels(&b2, &m2, &d2);
        *got = (int)m2;
    } else if (!strcmp(what, "cdaside")) {   /* a test hook: the next solved case gets an aside */
        cd_force_aside = 1;
        *got = 1;
    } else if (!strncmp(what, "cdtopset", 8)) {   /* "cdtopsetN": the levels passed are N */
        CD_TOP = (uint8_t)(what[8] - '0');
        *got = (int)CD_TOP;
    } else if (!strncmp(what, "cdprogset", 9)) {  /* "cdprogsetN": N cases already solved at this level */
        cd.prog = (uint8_t)(what[9] - '0');
        *got = (int)cd.prog;
    } else if (!strcmp(what, "cdhitright")) {   /* test hooks, as a key pressed: the culprit; the trick one (his accused, or the planted); another innocent one */
        cd_press(1u << CD_OPT_KEY[cd.p.ans], 0);
        *got = (int)cd.ph;
    } else if (!strcmp(what, "cdhittrick")) {
        cd_press(1u << CD_OPT_KEY[cd.trick], 0);
        *got = (int)cd.ph;
    } else if (!strcmp(what, "cdhitwrong")) {
        uint32_t w = (cd.p.ans + 1u) % cd.p.nopt;
        if (w == cd.trick && cd.p.nopt > 2u)
            w = (w + 1u) % cd.p.nopt;
        if (w == cd.p.ans)
            w = (w + 1u) % cd.p.nopt;
        cd_press(1u << CD_OPT_KEY[w], 0);
        *got = (int)cd.ph;
    } else if (!strcmp(what, "ttph"))        /* Tuna Tuner: the phase (0 title, 1 tune, 2 right, 3 teach, 4 memo, 5 level up, 6 done) */
        *got = (int)tt.ph;
    else if (!strcmp(what, "ttlvl"))
        *got = (int)tt.lvl;
    else if (!strcmp(what, "ttprog"))
        *got = (int)tt.prog;
    else if (!strcmp(what, "tttop"))         /* levels passed (saved) */
        *got = (int)TT_TOP;
    else if (!strcmp(what, "ttlines"))
        *got = (int)tt.r.lines;
    else if (!strcmp(what, "ttstep"))        /* the lesson: 0 as it should be, 1 as you left it, 2 quiet */
        *got = (int)tt.step;
    else if (!strcmp(what, "ttsaid"))
        *got = (int)tt.said_n;
    else if (!strncmp(what, "ttc", 3) && what[3] >= '1' && what[3] <= '4' && !what[4])   /* "ttcN": line N's cents from its target now */
        *got = (int)tt.c[what[3] - '1'];
    else if (!strcmp(what, "ttsound"))       /* the strings sounding now (a bit each: 1 the root, 2 line 1, ...) */
    {
        uint32_t v, m = 0;
        for (v = 0; v < TT_V; v++)
            m |= (eo_tt_amp[v] > 0.01f ? 1u : 0u) << v;
        *got = (int)m;
    } else if (!strcmp(what, "ttbeatok")) { /* the strings are where they should be: line 1's pitch over the root's, as the voices play them, in cents from the target (rounded) */
        float r = eo_tt_inc[1] / eo_tt_inc[0], c = 1200.0f * fm_log2f(r) - 100.0f * (float)tt.r.iv[0];
        *got = (int)(c < 0.0f ? c - 0.5f : c + 0.5f);
    } else if (!strcmp(what, "tttune")) {    /* a test hook: every line on its target, as if tuned by hand */
        uint32_t k;
        for (k = 0; k < tt.r.lines; k++)
            tt.c[k] = (int16_t)(k == 0u ? 3 : -2);
        *got = 1;
    } else if (!strcmp(what, "ttmistune")) { /* a test hook: line 1 left 30 cents sharp (the others in tune) */
        uint32_t k;
        for (k = 0; k < tt.r.lines; k++)
            tt.c[k] = (int16_t)(k == 0u ? 30 : 0);
        *got = 1;
    } else if (!strcmp(what, "ttoldsave")) { /* a test hook: the settings saved as the record from before the newer games' bytes (52 bytes) */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_V6_SIZE);
    } else if (!strcmp(what, "tttrust")) {   /* a test hook: the next round is a trust round (he tuned it right) */
        tt_force_trust = 1;
        *got = 1;
    } else if (!strcmp(what, "ttnotrust")) { /* a test hook: the next round is not one */
        tt_force_trust = 2;
        *got = 1;
    } else if (!strcmp(what, "tttrustnow"))  /* 1: this round is a trust round */
        *got = (int)tt.trust;
    else if (!strcmp(what, "ttturned"))      /* 1: a knob was turned this round */
        *got = (int)tt.turned;
    else if (!strcmp(what, "ttface"))        /* the tuna: 0 under water, 1 happy, 2 wincing, 3 fins over its ears, 4 fainted, 5 relieved */
        *got = (int)tt_face(plat_ms());
    else if (!strcmp(what, "ttmistune80")) { /* a test hook: line 1 left 80 cents flat */
        tt.c[0] = -80;
        *got = 1;
    } else if (!strcmp(what, "ttmistune15")) {   /* a test hook: line 1 left 15 cents sharp (past level 2's window) */
        tt.c[0] = 15;
        *got = 1;
    } else if (!strcmp(what, "ttslip")) {    /* a test hook: the next right answer is a slip */
        tt_force_slip = 1;
        *got = 1;
    } else if (!strncmp(what, "tttopset", 8)) {   /* "tttopsetN": the levels passed are N (0 to 9) */
        TT_TOP = (uint8_t)(what[8] - '0');
        *got = (int)TT_TOP;
    } else if (!strncmp(what, "ttprogset", 9)) {  /* "ttprogsetN": N rounds already passed at this level */
        tt.prog = (uint8_t)(what[9] - '0');
        *got = (int)tt.prog;
    } else if (bs_expect(what, got))   /* Beep Sweep's checks and test hooks: eo_bs_game.h */
        ;
    else if (!strcmp(what, "dim"))
        *got = (int)dim;
    else
        return 0;
    return 1;
}
#endif
