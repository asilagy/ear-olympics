/* The win and the hard mode (Name That Interval). Finishing the last fixed level (all twelve, six right) wins the game: Van says so, and offers a hard mode if you want
 * to keep playing: level 9, where the root moves with every question and the intervals are the 9ths, 11ths and 13ths. "Just vibes" keeps the fixed levels going. The
 * lines are drafts for review (the dialogue sheet, VAN-807 onward). (Included by eo_van_game.h, before van_key.) */
#define VAN_HARDQ 251u                   /* the beat number of the hard-mode offer (it is not in the beat table) */
#define VAN_WIN_WON 1u                   /* set.van_win bit 0: the game is won */
#define VAN_WIN_INTRO 2u                 /* bit 1: the hard mode has been explained */
#define VAN_WIN_MASTER 4u                /* bit 2: "interval master" has been said */
static const van_beat_t van_hard_beat = {{"...", 0, 0, 0}, K_ASK, P_LOUNGE, {"Hard mode", "Just vibes", 0}, {0, 0, 0}, 0, 0};
static const van_beat_t van_hard_beat2 = {{"...", 0, 0, 0}, K_ASK, P_LOUNGE, {"Hard mode", "Not yet", 0}, {0, 0, 0}, 0, 0};
static uint8_t van_hard_due, van_hard_n, van_hard_again;   /* the question count for the next offer (0: none), the offers turned down this visit, and the offer on screen is a later one */
static const char *const van_win_say[4] = {   /* after the answer card (VAN-807 to 810); the fourth is the way into the offer */
    "That's six right. On all twelve.",
    "That's every gap I've got. ...You did the whole tape.",
    "You beat the game, dude. So. Here's the hard one.",
    0};
static const char *const van_hard_ask = "Everything's relative. The root moves. Expert mode. Wanna try?";   /* VAN-811, the question */
static const char *const van_hard_ask2[2] = {"Hey. Still got that hard mode. Wanna?", "Offer's still open. The hard one. Wanna?"};   /* VAN-812, 813: later offers */
static const char *const van_hard_nah[2] = {"Vibes it is. Nothing but vibes, dude.", "Totally fair. The offer stands."};   /* VAN-814, 815 */
static const char *const van_hard_in[4] = {   /* VAN-816 to 819: the hard mode, explained once */
    "Okay. This is it. No more training wheels.",
    "*New on the tape: 9THS, 11THS, 13THS.",
    "A 9th is a 2nd with an octave on top. 11ths are 4ths. 13ths are 6ths. Same names, more room.",
    "And the root moves now. It's not always the C. Everything's relative, dude."};
static const char *const van_hard_master[3] = {   /* VAN-820 to 822: six hard ones right */
    "That's six of the hard ones.",
    "You're the interval master now, dude.",
    "I don't have anything harder. ...I checked."};
static const van_beat_t *van_cur_beat(void)   /* the question beat on screen: one of the table, or one of the special ones */
{
    return van_cur == VAN_JAMQ ? &van_jam_beat : van_cur == VAN_HARDQ ? (van_hard_again ? &van_hard_beat2 : &van_hard_beat) : &van_beat[van_cur];
}
static void van_hard_win(void)           /* the last fixed level is done: you beat the game, and he goes straight on into the hard mode (the answer card is already in van_nbuf[0]) */
{
    set.van_win |= (uint8_t)(VAN_WIN_WON | VAN_WIN_INTRO);
    set.van_lvl = (uint8_t)VAN_LEVELS;
    set.van_prog = 0;
    if (set.van_top < VAN_FIXED)
        set.van_top = VAN_FIXED;
    set_dirty = 1;
    van_hard_again = 0;
    van_pl_told = 1;                     /* (the full Play set-up was told on the way up, and it talks about the C) */
    van_lock_names = 1;
    van_say(P_LAUGH, VN_BEAT, van_nbuf[0], van_win_say[0], van_win_say[1], van_win_say[2]);
    van_cd[van_cn++] = van_hard_in[0];
    van_cd[van_cn++] = van_hard_in[1];
    van_cd[van_cn++] = van_hard_in[2];
    van_cd[van_cn++] = van_hard_in[3];
}
static void van_hard_offer_again(void)   /* a later offer, after a no (the same chips, a different question) */
{
    van_hard_again = 1;
    van_cur = (uint8_t)VAN_HARDQ;
    van_lock_req = 1;
    van_say(P_LOUNGE, VN_CHOICE, van_hard_ask2[van_rnd(2u)], 0, 0, 0);
}
static void van_hard_intro(void)         /* the first time on the hard level: what is new, and that the root moves */
{
    set.van_win |= (uint8_t)VAN_WIN_INTRO;
    set_dirty = 1;
    van_lock_names = 1;
    van_pl_told = 1;                     /* (the full Play set-up was told on the way up, and it talks about the C) */
    van_say(P_TALK, VN_BEAT, van_hard_in[0], van_hard_in[1], van_hard_in[2], van_hard_in[3]);
}
static void van_hard_pick(uint32_t ix)   /* the chips: hard mode or not */
{
    van_lock_req = 1;
    if (ix == 0u) {
        set.van_lvl = (uint8_t)VAN_LEVELS;
        set.van_prog = 0;
        if (set.van_top < VAN_FIXED)
            set.van_top = VAN_FIXED;
        set_dirty = 1;
        van_hard_intro();
    } else {
        if (van_hard_n < 2u)
            van_hard_due = (uint8_t)(van_qs + 12u);
        van_hard_n++;
        van_say(P_LOUNGE, VN_BEAT, van_hard_nah[van_rnd(2u)], 0, 0, 0);
    }
}
