/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 asilagy */
/* Pitch Please's fake ads. Part of app.c, in its own file so that its words are kept in the resource region (gen_text.py, docs/RESOURCE-REGION.md). */
#pragma once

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
