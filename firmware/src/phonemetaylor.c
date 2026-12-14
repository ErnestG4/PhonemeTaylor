/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* PhonemeTaylor: a Speak & Spell scat machine. Recorded syllables as LPC frames, sung on any note, walked into a rhyming phrase by
 * which syllables follow which, and cut up live by Audiothurgist's Classic chop grammar, after PocketDynamo's BREAK.
 * Built on Dinghy's platform (platform.c and below: GPL-3.0-only, with the notices they carry). Split from DemBoids, which keeps the birds.
 *
 *   keys       sing the phrase on that note, up to 4 at once
 *   KNOB 1     chop: as phrased, then DJ edit, chops, rolls and micro bursts
 *   KNOB 2     arrangement: 32 cut-ups of the same chop
 *   KNOB 3     gate: how much of each cut sounds
 *   KNOB 4     tempo
 *   ALGORITHM  wild: how far the phrase strays from what usually follows
 *   PRESETS    a new phrase
 *   HOME       hold: notes keep singing after the keys go up
 *   SEQ        in KEYS, held: presses repeat the syllable. In KEYS the title shows the syllable sung, or ">" and a syllable in pink while
 *              a rhyme to it is due: a press then rhymes
 *   EDIT       the voice's knobs (KNOB 1 tone depth, 2 vocal tract, 3 how scat-like, 4 tuning; ALGORITHM smooth or stepped; PRESETS
 *              the language), then the words' (KNOB 1 poetry, 2 flow: scat, rap, or keys (each press the next syllable, held while the
 *              key is), or split (white keys F to F run the rapper on the clock at that key's pitch, G to G tap as in keys; the
 *              black keys below are breath, land it, double time, lay back and scat, those above the rhyme vowels AH EE OO OH AY EYE:
 *              press for a new rhyme on it, hold to rhyme everything on it), 3 the beat's level, 4 its pattern; ALGORITHM the
 *              vocabulary: the voice's own words or a rapper's; PRESETS a new phrase), then the style's (KNOB 1 the rhyme style: the
 *              words' own, or a point on a ring of styles, blending between them; 2 an LFO's depth around it; 3 its rate, 1 to 32
 *              bars a cycle; 4 rarity: common words, or more and more of the rarely said; ALGORITHM scat to rap: toward scat, open
 *              syllables, fewer rhymes and swung eighths; PRESETS a new phrase), then back
 *   FX         the knobs become: KNOB 1 echo time (in sixteenths), 2 echo feedback, 3 echo level, 4 reverb level; ALGORITHM reverb decay
 *   PLAY       the transport: the phrase runs from the top of the bar and keeps time, keys or not, and the beat plays
 *   OCT- OCT+  the octave
 *   MASTER     the volume (platform.c)
 *   MIDI in    notes sing (velocity is loudness); pitch bend, +-2 semitones; START, STOP and CONTINUE run the transport;
 *              a MIDI clock sets the tempo and holds the phrase's sixteenths to it (the screen shows the tempo, and EXT)
 *
 * The audio interrupt owns the voice: the main loop only posts it requests. Settings are written only when silent (a flash erase
 * stalls the sound). The screen shows the load on the audio deadline. */
#define APP_NAME "PHONEMETAYLOR"
#define STORE_MAGIC 0x50485459u                 /* "PHTY" */
static void app_idle(void);
#define LCD_IDLE app_idle
#include "platform.c"
#include "../voice/dem_fx.h"
#include "../voice/scat.h"

#define DEADLINE_TICKS (HALF_FRAMES * 544u)     /* one half buffer, at 24 MHz */
#define OUTPUT_RATE 44100u
#define SCAT_LEVEL 380                          /* a note's level, per unit of velocity, Q15 */
#define SCAT_SEND 110                           /* Q8, into the effects */

/* the voice and the effects are in RAM, out of a direct branch's reach from flash */
static void (*volatile fx_fn)(const int32_t *, int32_t *, uint32_t) = dem_fx_process;
static void (*volatile scat_fn)(int32_t *, uint32_t) = scat_render;

/* ---- requests from the main loop, one way, first in first out */
enum { REQ_SCAT_ON, REQ_SCAT_OFF };
static struct { uint8_t type, note, vel; int16_t d8; } req[32];
static volatile uint32_t req_in, req_out;
static void request(uint32_t type, uint32_t note, uint32_t vel, int32_t d8)
{
    uint32_t at = req_in;
    if (at - req_out >= 32u) return;            /* (full: the note is dropped, the sound goes on) */
    req[at & 31u].type = (uint8_t)type; req[at & 31u].note = (uint8_t)note; req[at & 31u].vel = (uint8_t)vel; req[at & 31u].d8 = (int16_t)d8;
    req_in = at + 1u;
}

/* ---- the audio interrupt's own: no flash writes, no screen */
static int32_t mono[HALF_FRAMES], send_bus[HALF_FRAMES];
static volatile uint32_t run_on;                /* the transport */
static uint32_t running;
static volatile uint32_t restart_req;           /* MIDI START while already running: from the top again */
static volatile uint32_t sync_new, sync_step, sync_t;   /* MIDI clock: sixteenth sync_step began at fm1_ticks() sync_t */
static volatile uint32_t load_now, load_peak, load_most;   /* load_most: the worst since power-on, for the tests */
static volatile uint32_t build_most;            /* the longest phrase build in the main loop, in 24 MHz ticks, for the tests */
static volatile uint32_t sync_n, sync_err_most; /* MIDI clock, for the tests: sixteenths synced, and the worst error after the first 16 */
static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t t0 = fm1_ticks(), i;
    while (req_out != req_in) {
        uint32_t at = req_out & 31u;
        if (req[at].type == REQ_SCAT_ON) {
            if (!run_on && !scat_sounding()) scat_restart();   /* free running, a phrase starts from the top */
            scat_on(req[at].note, req[at].d8, (int32_t)req[at].vel * SCAT_LEVEL);
        } else {
            scat_off(req[at].note);
        }
        req_out++;
    }
    if ((run_on && !running) || restart_req) { restart_req = 0; scat_restart(); }   /* the transport starts the bar */
    running = run_on;
    if (sync_new) {                             /* frames since that sixteenth began: ticks at 24 MHz, Q24 */
        sync_new = 0;
        int32_t err = scat_sync(sync_step, (uint32_t)(((uint64_t)(t0 - sync_t) * (((uint64_t)OUTPUT_RATE << 24) / (FM1_TICKS_PER_US * 1000000u))) >> 24));
        uint32_t a = (uint32_t)(err < 0 ? -err : err);
        if (++sync_n > 16u && a > sync_err_most) sync_err_most = a;
    }
    for (i = 0; i < n; i++) mono[i] = 0;
    scat_keys_block(n);                         /* SPLIT: the run's next sixteenth, if it falls in this block */
    scat_fn(mono, n);
    for (i = 0; i < n; i++) send_bus[i] = (mono[i] * SCAT_SEND) >> 8;
    for (i = 0; i < n; i++) {                   /* gently round off what would clip */
        int32_t x = mono[i];
        if (x > 20000) x = 20000 + ((x - 20000) >> 1);
        else if (x < -20000) x = -20000 + ((x + 20000) >> 1);
        out[2u * i] = x;
        out[2u * i + 1u] = x;
    }
    fx_fn(send_bus, out, n);
    {
        uint32_t d = fm1_ticks() - t0;
        load_now = d;
        if (d > load_peak) load_peak = d;
        if (d > load_most) load_most = d;
    }
}

/* ---- what survives a power-off */
#define ECHO_MAX_STEPS 16u
#define FX_MAX 20u                              /* a knob's steps for the effects */
#define SC_MAX 20u                              /* a knob's steps for the amounts */
#define SC_TRACT_MAX 18                         /* semitones */
static struct { uint8_t oct; int8_t tune; uint8_t bpm, echo_steps, echo_feed, echo_mix, verb_mix, verb_decay;
                uint8_t sc_chop, sc_arr, sc_gate, sc_phrase, sc_wild, sc_tone, sc_scatty, sc_grit; int8_t sc_tract; uint8_t sc_lang, sc_poetry, sc_flow, sc_beat, sc_pattern, sc_vocab, sc_style, sc_lfo_depth, sc_lfo_rate, sc_rarity, sc_rap; } set;
static const uint8_t LFO_BARS[6] = {1, 2, 4, 8, 16, 32};   /* the style LFO's rates, bars a cycle */
static void set_defaults(void)
{
    set.oct = 0; set.tune = 0; set.bpm = 92;
    set.echo_steps = 3; set.echo_feed = 8; set.echo_mix = 5; set.verb_mix = 5; set.verb_decay = 3;
    set.sc_chop = 6; set.sc_arr = 0; set.sc_gate = 18; set.sc_phrase = 0; set.sc_wild = 3; set.sc_tone = 14; set.sc_scatty = 8; set.sc_grit = 0;
    set.sc_tract = 0; set.sc_lang = 0; set.sc_poetry = 14; set.sc_flow = SCAT_FLOW_SCAT; set.sc_beat = 10; set.sc_pattern = 0;
    set.sc_vocab = 0;
    set.sc_style = 0; set.sc_lfo_depth = 0; set.sc_lfo_rate = 3;   /* the words' own style; the LFO still, 8 bars a cycle */
    set.sc_rarity = 0; set.sc_rap = SC_MAX;     /* plain words; all rap */
}
static void style_apply(void)
{
    scat_keys_style(set.sc_style, set.sc_lfo_depth, LFO_BARS[set.sc_lfo_rate < 6u ? set.sc_lfo_rate : 3u]);
    scat_rarity(set.sc_rarity);
    scat_keys_rap(set.sc_rap);
}

/* ---- MIDI clock: 24 pulses a beat. The tempo is the pulses' spacing over the last two beats (the platform stamps each pulse in its
 * timer, so a slow main loop doesn't jitter it); every sixth pulse is a sixteenth, which the phrase clock is held to. After START the
 * first pulse is the downbeat; a clock that was already running only sets the sixteenths. Half a second without a pulse: our own tempo. */
#define CLK_WIN 48u
#define CLK_GONE_MS 500u
static uint32_t clk_t[CLK_WIN], clk_k, clk_from, clk_pos, clk_seen, clk_have_pos, clk_start_ms, clk_bpm10, clk_tick_q8;
static uint32_t clk_follow;                     /* a clock is coming in */
static uint32_t bpm_now(void) { return clk_follow ? (clk_bpm10 + 5u) / 10u : set.bpm; }

/* The phrase and chop: built in the main loop, in whichever take isn't sounding. */
static scat_take takes[2];
static uint32_t take_on;
static void scat_build(uint32_t new_phrase)
{
    scat_take *t = &takes[!take_on];
    if (new_phrase) scat_phrase(t, set.sc_lang, (uint32_t)set.sc_phrase * 7u + 1u, bpm_now(), set.sc_wild, set.sc_scatty, set.sc_poetry, set.sc_flow, OUTPUT_RATE);
    else *t = takes[take_on];
    scat_chop(t, set.sc_chop, set.sc_arr);
    scat_use(t);
    take_on = !take_on;
    scat_keys(set.sc_flow == SCAT_FLOW_KEYS || set.sc_flow == SCAT_FLOW_SPLIT);
    scat_keys_config(set.sc_lang, (uint32_t)set.sc_phrase * 7u + 1u, set.sc_wild, set.sc_scatty, set.sc_poetry);
    if (new_phrase) scat_keys_reset();          /* KEYS: a new phrase forgets the lines and their rhymes */
}
static void scat_apply_shape(void)
{
    uint32_t gate = 38u + ((uint32_t)set.sc_gate * 217u) / SC_MAX;   /* 15% .. 100% of the cell, as in BREAK */
    scat_shape(gate, ((uint32_t)set.sc_tone * 256u) / SC_MAX, (int32_t)set.sc_tract * 8, set.sc_grit);
}
static void fx_apply(void)
{
    uint32_t sixteenth = (OUTPUT_RATE * 15u) / bpm_now();   /* frames a sixteenth */
    dem_fx_echo(sixteenth * set.echo_steps, (int32_t)set.echo_feed * 1500, (int32_t)set.echo_mix * 1638);
    dem_fx_reverb(set.verb_decay, (int32_t)set.verb_mix * 1638);
}
enum { PAGE_CHOP, PAGE_VOICE, PAGE_WORDS, PAGE_STYLE, PAGES };
static uint32_t page, hold;
static void play(uint32_t note, uint32_t vel) { request(REQ_SCAT_ON, note, vel, (int32_t)set.tune * 8); }
static void stop(uint32_t note) { if (!hold) request(REQ_SCAT_OFF, note, 0, 0); }

/* ---- the screen */
#define C_ACC RGB(255, 120, 190)                /* a lipstick pink */
#define C_KEY RGB(210, 210, 210)
#define C_SOFT RGB(120, 120, 120)
#define C_RUN RGB(140, 185, 255)                /* SPLIT: run keys, a pale blue */
#define C_CTRL RGB(230, 160, 40)                /* the flow's controls, amber */
#define C_VOW RGB(70, 190, 110)                 /* the rhyme vowels, green */
#define KEY0 53u                                /* key 0 = F3 */
static int black(uint32_t note) { return (0x54Au >> (note % 12u)) & 1u; }
static char *put_text(char *p, const char *a) { while (*a) *p++ = *a++; return p; }
static char *put_int(char *p, int32_t v)
{
    char t[10];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *p++ = '-';
    do { t[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *p++ = t[--n];
    return p;
}
static char *put_signed(char *p, int32_t v) { if (v >= 0) *p++ = '+'; return put_int(p, v); }
static void line(uint32_t y, const char *s, uint16_t colour) { draw_text_box(0, y, 240, &FONT_S, s, colour, 1); }
/* The keys on screen; in SPLIT tinted by what each does: run keys pale blue, tap keys white, the flow's controls amber, the vowels green
 * (lit: pink). The FM-1's own key lights are only on or off. */
static uint32_t keys_split_drawn;
static uint16_t key_colour(uint32_t k, uint32_t is_lit)
{
    uint32_t role = scat_split_role((int32_t)k);
    if (is_lit) return C_ACC;
    if (!keys_split_drawn) return black(KEY0 + k) ? C_BLACK : C_KEY;
    return role == SCAT_ROLE_RUN ? C_RUN : role == SCAT_ROLE_TAP ? C_KEY : role >= SCAT_ROLE_AH ? C_VOW : C_CTRL;
}
static void draw_keys(uint32_t lit)
{
    uint32_t k, w = 0;
    cv_begin(240, 48, C_BLACK);
    for (k = 0; k < 27u; k++)
        if (!black(KEY0 + k)) {
            cv_rect(8 + (int32_t)w * 14, 0, 13, 48, key_colour(k, lit >> k & 1u));
            w++;
        }
    for (k = 0, w = 0; k < 27u; k++)
        if (black(KEY0 + k))
            cv_rect(8 + (int32_t)w * 14 - 5, 0, 9, 28, key_colour(k, lit >> k & 1u));
        else
            w++;
    cv_blit(0, 150);
}
static const char *const BEAT_NAME[SCAT_BEATS] = {"BOOM", "HALF", "BUSY", "SPARSE"};
static void draw_page(void)
{
    static const char *const TITLE[PAGES] = {"SCAT  ", "VOICE  ", "WORDS  ", "STYLE  "};
    char s[40], *p;
    p = put_text(s, TITLE[page]);
    p = put_text(p, page == PAGE_WORDS ? scat_vocab_name(set.sc_lang, set.sc_vocab) : scat_language_name(set.sc_lang));   /* whose words */
    *p = 0;
    line(42, s, C_ACC);
    if (page == PAGE_VOICE) {
        p = put_text(s, "TONE ");
        p = put_int(p, set.sc_tone);
        p = put_text(p, "  TRACT ");
        p = put_signed(p, set.sc_tract);
        *p = 0;
        line(64, s, C_WHITE);
        p = put_text(s, "SCATTY ");
        p = put_int(p, set.sc_scatty);
        p = put_text(p, set.sc_grit ? "  STEPPED" : "  SMOOTH");
        *p = 0;
        line(84, s, C_SOFT);
    } else if (page == PAGE_STYLE) {
        char nb[24];
        p = put_text(s, scat_style_name(set.sc_style, nb));
        p = put_text(p, set.sc_rap == SC_MAX ? "  RAP" : set.sc_rap == 0u ? "  SCAT" : "  RAP ");
        if (set.sc_rap && set.sc_rap < SC_MAX) p = put_int(p, set.sc_rap);
        *p = 0;
        line(64, s, C_WHITE);
        p = put_text(s, "LFO ");
        p = put_int(p, set.sc_lfo_depth);
        p = put_text(p, "  ");
        p = put_int(p, LFO_BARS[set.sc_lfo_rate < 6u ? set.sc_lfo_rate : 3u]);
        p = put_text(p, LFO_BARS[set.sc_lfo_rate < 6u ? set.sc_lfo_rate : 3u] == 1u ? " BAR" : " BARS");
        p = put_text(p, "  RARE ");
        p = put_int(p, set.sc_rarity);
        *p = 0;
        line(84, s, C_SOFT);
    } else if (page == PAGE_WORDS) {
        p = put_text(s, "POETRY ");
        p = put_int(p, set.sc_poetry);
        p = put_text(p, set.sc_flow == SCAT_FLOW_SPLIT ? "  FLOW SPLIT" : set.sc_flow == SCAT_FLOW_KEYS ? "  FLOW KEYS" :
                        set.sc_flow == SCAT_FLOW_RAP_ON ? "  FLOW RAP" : "  FLOW SCAT");
        *p = 0;
        line(64, s, C_WHITE);
        p = put_text(s, "BEAT ");
        p = put_int(p, set.sc_beat);
        *p++ = ' ';
        p = put_text(p, BEAT_NAME[set.sc_pattern < SCAT_BEATS ? set.sc_pattern : 0]);
        p = put_text(p, "  PHR ");
        p = put_int(p, (int32_t)set.sc_phrase + 1);
        *p = 0;
        line(84, s, C_SOFT);
    } else {
        p = put_text(s, "CHOP ");
        p = put_int(p, set.sc_chop);
        p = put_text(p, "  ARR ");
        p = put_int(p, (int32_t)set.sc_arr + 1);
        *p = 0;
        line(64, s, C_WHITE);
        p = put_text(s, "GATE ");
        p = put_int(p, set.sc_gate);
        p = put_text(p, "  WILD ");
        p = put_int(p, set.sc_wild);
        p = put_text(p, "  PHR ");
        p = put_int(p, (int32_t)set.sc_phrase + 1);
        *p = 0;
        line(84, s, C_SOFT);
    }
    p = put_text(s, "TUNE ");
    p = put_signed(p, set.tune);
    p = put_text(p, "  OCT ");
    p = put_signed(p, (int8_t)set.oct);
    if (hold) p = put_text(p, "  HOLD");
    *p = 0;
    line(104, s, hold ? C_ACC : C_SOFT);
}
/* The top line: the name, or in KEYS the syllable the next press will sing. */
static void draw_title(uint32_t next)
{
    char s[24], *p;
    if (next == 0xFFFFFFFFu) { draw_text_box(0, 6, 240, &FONT_L, APP_NAME, C_ACC, 1); return; }
    /* KEYS: the syllable sung, or while a rhyme is due, ">" and the syllable a press now would rhyme with, in pink (FONT_L has no ~) */
    p = put_text(s, next & SCAT_KEYS_DUE ? "> " : "");
    p = put_text(p, (next & 0xFFFFu) == SCAT_REST ? "..." : scat_syllable_name(&takes[take_on], next & 0xFFFFu));
    *p = 0;
    draw_text_box(0, 6, 240, &FONT_L, s, next & SCAT_KEYS_DUE ? C_ACC : C_WHITE, 1);
}
static void draw_fx(void)
{
    char s[40], *p = put_text(s, "ECHO ");
    p = put_int(p, set.echo_steps);
    p = put_text(p, "/16 FB ");
    p = put_int(p, set.echo_feed);
    p = put_text(p, " LVL ");
    p = put_int(p, set.echo_mix);
    *p = 0;
    line(84, s, C_ACC);
    p = put_text(s, "VERB LVL ");
    p = put_int(p, set.verb_mix);
    p = put_text(p, " DECAY ");
    p = put_int(p, (int32_t)set.verb_decay + 1);
    *p = 0;
    line(104, s, C_ACC);
}
static void draw_run(uint32_t on)
{
    char s[32], *p = put_text(s, on ? "RUNNING  " : "FREE  ");
    if (clk_follow) {
        p = put_int(p, (int32_t)(clk_bpm10 / 10u));
        *p++ = '.';
        p = put_int(p, (int32_t)(clk_bpm10 % 10u));
        p = put_text(p, " BPM EXT");
    } else {
        p = put_int(p, set.bpm);
        p = put_text(p, " BPM");
    }
    *p = 0;
    line(124, s, on ? C_ACC : C_SOFT);
}
static void draw_load(uint32_t now, uint32_t peak, uint32_t sounding)
{
    char s[32], *p = put_text(s, "CPU ");
    p = put_int(p, (int32_t)(now * 100u / DEADLINE_TICKS));
    p = put_text(p, "%  PEAK ");
    p = put_int(p, (int32_t)(peak * 100u / DEADLINE_TICKS));
    p = put_text(p, "%  V");
    p = put_int(p, (int32_t)sounding);
    *p = 0;
    line(212, s, C_SOFT);
}

/* ---- MIDI in */
static uint32_t idle_ok;
static void clock_pulse(uint32_t t)
{
    uint32_t n, per;
    if (!clk_k || fm1_ms - clk_seen > CLK_GONE_MS) {   /* a clock again: a fresh window, and a place in the bar only if START just came */
        clk_k = clk_from = 0;
        clk_follow = 0;
        if (fm1_ms - clk_start_ms > CLK_GONE_MS) clk_have_pos = 0;
    }
    clk_seen = fm1_ms;
    clk_t[clk_k % CLK_WIN] = t;
    clk_k++;
    n = clk_k - 1u - clk_from < CLK_WIN - 1u ? clk_k - 1u - clk_from : CLK_WIN - 1u;
    if (n >= 6u) {                              /* a quarter beat's pulses at least, then the last two beats */
        uint32_t per6 = (t - clk_t[(clk_k - 7u) % CLK_WIN]) / 6u;
        per = (t - clk_t[(clk_k - 1u - n) % CLK_WIN]) / n;   /* ticks a pulse */
        if (n > 12u && (per6 > per + per / 33u || per6 + per / 33u < per)) {   /* the last sixteenth 3% off: a new tempo, a new window */
            clk_from = clk_k - 7u;
            per = per6;
        }
        if (per) {
            clk_bpm10 = (25000000u * FM1_TICKS_PER_US + per / 2u) / per;   /* 60 s / (24 pulses x per), to the nearest 0.1 */
            if (clk_bpm10 < 400u || clk_bpm10 > 2500u) {   /* (40 to 250 BPM) */
                clk_bpm10 = clk_bpm10 < 400u ? 400u : 2500u;
                per = (25000000u * FM1_TICKS_PER_US) / clk_bpm10;
            }
            clk_follow = 1;
            clk_tick_q8 = (uint32_t)(((uint64_t)per * (uint64_t)((3ull * OUTPUT_RATE * 256ull << 16) / (FM1_TICKS_PER_US * 1000000ull))) >> 16);
        }
    }
    if (clk_pos % 6u == 0u && n >= 6u) {        /* a sixteenth: the tempo, then where it falls */
        scat_tempo_q8(clk_tick_q8);
        sync_step = clk_have_pos ? (clk_pos / 6u) % SCAT_STEPS : SCAT_ANY;
        sync_t = t;
        sync_new = 1;
    }
    clk_pos++;
}
static void midi_in(void)
{
    uint8_t st, d1, d2;
    while (midi_get(&st, &d1, &d2)) {
        uint32_t ty = st & 0xF0u;
        if (st == 0xF8u) { clock_pulse(midi_got_t); continue; }
        if (st == 0xFAu) { clk_pos = 0; clk_have_pos = 1; clk_start_ms = fm1_ms; sync_n = 0; if (run_on) restart_req = 1; run_on = 1; continue; }   /* the next pulse is the downbeat */
        if (st == 0xFBu) { run_on = 1; continue; }   /* CONTINUE: on from where the clock count is */
        if (st == 0xFCu) { run_on = 0; continue; }
        if (st >= 0xF0u) continue;
        if (ty == 0xE0u) { scat_bend(((((int32_t)d2 << 7) | d1) - 8192) * 16 / 8192); continue; }   /* +-2 semitones */
        if (ty == 0x90u && d2) play(d1, d2);
        else if (ty == 0x80u || ty == 0x90u) stop(d1);
    }
}
static void app_idle(void)
{
    if (idle_ok) midi_in();
}

static int32_t wrap(int32_t v, int32_t n) { v %= n; return v < 0 ? v + n : v; }
static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static void app_main(void)
{
    uint32_t beat_dirty = 1, beat_was = 0, next_drawn = 0xFFFFFFFEu, laid_bpm10 = 0, label_role = SCAT_ROLES, label_at = 0, label_shown = 0;
    uint32_t prev = 0, k, t_change = 0, dirty = 0, page_drawn = 1, lit_drawn = ~0u, run_drawn = ~0u, load_at = 0, fx_page = 0, phrase_dirty = 0, chop_dirty = 0;
    uint8_t held[27] = {0};
    uint32_t held_note[4] = {0, 0, 0, 0};       /* every note hold may still be sounding */
    if (settings_load(&set, sizeof set) ||
        (int8_t)set.oct < -2 || (int8_t)set.oct > 2 || set.tune < -24 || set.tune > 24 || set.bpm < 60u || set.bpm > 200u ||
        !set.echo_steps || set.echo_steps > ECHO_MAX_STEPS || set.echo_feed > FX_MAX || set.echo_mix > FX_MAX || set.verb_mix > FX_MAX || set.verb_decay >= DEM_DECAYS ||
        set.sc_chop > 32u || set.sc_arr > 31u || set.sc_gate > SC_MAX || set.sc_wild > SC_MAX || set.sc_tone > SC_MAX || set.sc_scatty > SC_MAX || set.sc_grit > 1u ||
        set.sc_tract < -SC_TRACT_MAX || set.sc_tract > SC_TRACT_MAX || set.sc_lang >= SCAT_LANGUAGES || set.sc_poetry > SC_MAX || set.sc_phrase >= 200u || set.sc_flow >= SCAT_FLOWS || set.sc_beat > SC_MAX || set.sc_pattern >= SCAT_BEATS ||
        set.sc_style > 8u * scat_style_ring() || set.sc_lfo_depth > SC_MAX || set.sc_lfo_rate >= 6u || set.sc_rarity > SC_MAX || set.sc_rap > SC_MAX)
        set_defaults();
    if (set.sc_vocab >= scat_vocab_count(set.sc_lang)) set.sc_vocab = 0;   /* (a build without that vocabulary) */
    scat_use_vocab(set.sc_vocab);
    style_apply();
    scat_init(OUTPUT_RATE);
    scat_tempo(set.bpm);
    scat_apply_shape();
    scat_build(1);
    laid_bpm10 = set.bpm * 10u;
    scat_beat_kit(set.sc_lang);
    dem_fx_clear();
    fx_apply();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_title(0xFFFFFFFFu);

    for (;;) {
        uint32_t keys, down, up, b, rel, lit = 0, base;
        int32_t e;
        platform_poll();
        base = (uint32_t)((int32_t)KEY0 + 12 * (int8_t)set.oct);
        keys = fm1_in.notes;
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
        {
            uint32_t pass;                      /* SPLIT: the control keys first, so a chord's vowel or control shapes its syllable */
            for (pass = 0; pass < 2u; pass++)
                for (k = 0; k < 27u; k++) {
                    uint32_t ctl = set.sc_flow == SCAT_FLOW_SPLIT && scat_split_role((int32_t)k) >= SCAT_ROLE_BREATH;
                    if (ctl != !pass) continue;
                    if (down >> k & 1u) { held[k] = (uint8_t)(base + k); held_note[held[k] >> 5] |= 1u << (held[k] & 31u); play(held[k], 100); midi_send(0x90u, held[k], 100); }
                    if (ctl && down >> k & 1u) { label_role = scat_split_role((int32_t)k); label_at = fm1_ms; label_shown = 0; }   /* its name, briefly */
                    if (up >> k & 1u) { stop(held[k]); midi_send(0x80u, held[k], 0); }
                }
        }
        b = fm1_input_edges(&rel);
        if (b & (1u << BTN_OCT_DOWN) && (int8_t)set.oct > -2) { set.oct = (uint8_t)((int8_t)set.oct - 1); dirty = 1; page_drawn = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && (int8_t)set.oct < 2) { set.oct = (uint8_t)((int8_t)set.oct + 1); dirty = 1; page_drawn = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_PLAY)) {
            if (!run_on && clk_follow) { clk_pos = 0; clk_have_pos = 1; sync_n = 0; }   /* under a clock: the next pulse is the downbeat */
            run_on = !run_on;
        }
        if (b & (1u << BTN_SEQ)) scat_keys_repeat(1);   /* KEYS: while SEQ is held, presses repeat the syllable */
        if (rel & (1u << BTN_SEQ)) scat_keys_repeat(0);
        if (b & (1u << BTN_EDIT)) { page = (page + 1u) % PAGES; fx_page = 0; page_drawn = 1; }   /* chop, voice, words */
        if (b & (1u << BTN_HOME)) {
            hold = !hold;
            if (!hold)
                for (k = 0; k < 128u; k++)
                    if (held_note[k >> 5] >> (k & 31u) & 1u && !(k >= base && k < base + 27u && (prev >> (k - base) & 1u)))
                        request(REQ_SCAT_OFF, k, 0, 0);   /* keys still down keep singing */
            if (!hold) for (k = 0; k < 4u; k++) held_note[k] = 0;
            page_drawn = 1;
        }
        if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
            if (page == PAGE_VOICE) {
                set.sc_lang = (uint8_t)wrap((int32_t)set.sc_lang + e, SCAT_LANGUAGES);
                scat_beat_kit(set.sc_lang);
                beat_dirty = 1;
                if (set.sc_vocab >= scat_vocab_count(set.sc_lang)) { set.sc_vocab = 0; scat_use_vocab(0); }   /* (vocabularies belong to a voice) */
            }
            else set.sc_phrase = (uint8_t)wrap((int32_t)set.sc_phrase + e, 200);
            phrase_dirty = 1; dirty = 1; page_drawn = 1; t_change = fm1_ms;
        }
        if (b & (1u << BTN_FX)) { fx_page = !fx_page; page_drawn = 1; }
        if (fx_page) {
            uint32_t changed = 0;
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.echo_steps = (uint8_t)clamp((int32_t)set.echo_steps + e, 1, ECHO_MAX_STEPS); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.echo_feed = (uint8_t)clamp((int32_t)set.echo_feed + e, 0, FX_MAX); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set.echo_mix = (uint8_t)clamp((int32_t)set.echo_mix + e, 0, FX_MAX); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { set.verb_mix = (uint8_t)clamp((int32_t)set.verb_mix + e, 0, FX_MAX); changed = 1; }
            if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) { set.verb_decay = (uint8_t)clamp((int32_t)set.verb_decay + e, 0, (int32_t)DEM_DECAYS - 1); changed = 1; }
            if (changed) { fx_apply(); dirty = 1; page_drawn = 1; t_change = fm1_ms; }
        } else if (page == PAGE_CHOP) {
            uint32_t changed = 0;
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.sc_chop = (uint8_t)clamp((int32_t)set.sc_chop + e, 0, 32); chop_dirty = 1; changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.sc_arr = (uint8_t)wrap((int32_t)set.sc_arr + e, 32); chop_dirty = 1; changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set.sc_gate = (uint8_t)clamp((int32_t)set.sc_gate + e, 0, SC_MAX); scat_apply_shape(); changed = 1; }
            if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) { set.sc_wild = (uint8_t)clamp((int32_t)set.sc_wild + e, 0, SC_MAX); phrase_dirty = 1; changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) {
                set.bpm = (uint8_t)clamp((int32_t)set.bpm + e, 60, 200);
                if (!clk_follow) scat_tempo(set.bpm);   /* (a MIDI clock outranks the knob; this is the tempo when it stops) */
                phrase_dirty = 1;               /* the phrase is laid out for its tempo */
                fx_apply();                     /* the echo keeps to the tempo */
                run_drawn = ~0u;
                changed = 1;
            }
            if (changed) { dirty = 1; page_drawn = 1; t_change = fm1_ms; }
        } else if (page == PAGE_VOICE) {
            uint32_t changed = 0;
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.sc_tone = (uint8_t)clamp((int32_t)set.sc_tone + e, 0, SC_MAX); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.sc_tract = (int8_t)clamp((int32_t)set.sc_tract + e, -SC_TRACT_MAX, SC_TRACT_MAX); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set.sc_scatty = (uint8_t)clamp((int32_t)set.sc_scatty + e, 0, SC_MAX); phrase_dirty = 1; changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { set.tune = (int8_t)clamp((int32_t)set.tune + e, -24, 24); changed = 1; }
            if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) { set.sc_grit = !set.sc_grit; changed = 1; }
            if (changed) { scat_apply_shape(); dirty = 1; page_drawn = 1; t_change = fm1_ms; }
        } else if (page == PAGE_STYLE) {         /* KNOB 1 the style (WORDS, or a point on the ring), 2 the LFO's depth, 3 its rate, 4 rarity */
            uint32_t changed = 0;
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) { set.sc_style = (uint8_t)wrap((int32_t)set.sc_style + e, (int32_t)(8u * scat_style_ring() + 1u)); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) { set.sc_lfo_depth = (uint8_t)clamp((int32_t)set.sc_lfo_depth + e, 0, SC_MAX); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set.sc_lfo_rate = (uint8_t)clamp((int32_t)set.sc_lfo_rate + e, 0, 5); changed = 1; }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { set.sc_rarity = (uint8_t)clamp((int32_t)set.sc_rarity + e, 0, SC_MAX); phrase_dirty = 1; changed = 1; }
            if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) { set.sc_rap = (uint8_t)clamp((int32_t)set.sc_rap + e, 0, SC_MAX); changed = 1; }
            if (changed) { style_apply(); dirty = 1; page_drawn = 1; t_change = fm1_ms; }
        } else {
            if ((e = fm1_enc_take(ENC_KNOB1)) != 0) {
                set.sc_poetry = (uint8_t)clamp((int32_t)set.sc_poetry + e, 0, SC_MAX);
                phrase_dirty = 1; dirty = 1; page_drawn = 1; t_change = fm1_ms;
            }
            if ((e = fm1_enc_take(ENC_KNOB2)) != 0) {
                set.sc_flow = (uint8_t)wrap((int32_t)set.sc_flow + e, SCAT_FLOWS);
                phrase_dirty = 1; dirty = 1; page_drawn = 1; t_change = fm1_ms;
            }
            /* the rest do nothing here: don't let turns wait for another page */
            if ((e = fm1_enc_take(ENC_KNOB3)) != 0) {
                set.sc_beat = (uint8_t)clamp((int32_t)set.sc_beat + e, 0, SC_MAX);
                beat_dirty = 1; dirty = 1; page_drawn = 1; t_change = fm1_ms;
            }
            if ((e = fm1_enc_take(ENC_KNOB4)) != 0) {
                set.sc_pattern = (uint8_t)wrap((int32_t)set.sc_pattern + e, SCAT_BEATS);
                beat_dirty = 1; dirty = 1; page_drawn = 1; t_change = fm1_ms;
            }
            if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) {
                set.sc_vocab = (uint8_t)wrap((int32_t)set.sc_vocab + e, (int32_t)scat_vocab_count(set.sc_lang));
                scat_use_vocab(set.sc_vocab);
                phrase_dirty = 1; dirty = 1; page_drawn = 1; t_change = fm1_ms;
            }
        }
        midi_in();
        if (clk_k && fm1_ms - clk_seen > CLK_GONE_MS) {   /* the clock stopped: our own tempo again */
            clk_follow = 0;
            clk_k = 0;
            scat_tempo(set.bpm);
        }
        if (bpm_now() * 10u != laid_bpm10 && (!clk_follow || clk_bpm10 + 15u < laid_bpm10 || clk_bpm10 > laid_bpm10 + 15u)) {
            laid_bpm10 = bpm_now() * 10u;       /* the phrase and the echo follow a tempo that has moved (1.5 BPM: not a clock's jitter) */
            phrase_dirty = 1;
            fx_apply();
            run_drawn = ~0u;
        }
        if (beat_dirty || run_on != beat_was) {   /* the beat plays while the transport runs */
            beat_was = run_on;
            beat_dirty = 0;
            scat_beat(run_on, (uint32_t)set.sc_beat * 1638u, set.sc_pattern);
        }
        {
            uint32_t keys_flow = set.sc_flow == SCAT_FLOW_KEYS || set.sc_flow == SCAT_FLOW_SPLIT;
            scat_keys_split(set.sc_flow == SCAT_FLOW_SPLIT ? (uint32_t)((int32_t)KEY0 + 12 * (int8_t)set.oct) : 0u);   /* SPLIT: the layout starts at the bottom key */
            if (label_role < SCAT_ROLES) {      /* a control just pressed: its name, in its colour, for 0.7 s */
                if (fm1_ms - label_at < 700u) {
                    if (!label_shown) {
                        draw_text_box(0, 6, 240, &FONT_L, scat_role_name(label_role), label_role >= SCAT_ROLE_AH ? C_VOW : C_CTRL, 1);
                        label_shown = 1;
                    }
                } else {
                    label_role = SCAT_ROLES;
                    next_drawn = 0xFFFFFFFEu;   /* back to the syllable */
                }
            } else if (keys_flow ? scat_keys_next() != next_drawn : next_drawn != 0xFFFFFFFFu) {   /* what's sung, or the rhyme due, big */
                next_drawn = keys_flow ? scat_keys_next() : 0xFFFFFFFFu;
                draw_title(next_drawn);
            }
        }
        if ((phrase_dirty || chop_dirty) && !scat_busy()) {
            uint32_t t0 = fm1_ticks();
            scat_build(phrase_dirty);
            if (fm1_ticks() - t0 > build_most) build_most = fm1_ticks() - t0;
            phrase_dirty = chop_dirty = 0;
        }

        {
            uint32_t vowel = set.sc_flow == SCAT_FLOW_SPLIT ? scat_keys_vowel() : SCAT_ROLES, on;   /* SPLIT: the rhyme vowel now, lit */
            if ((set.sc_flow == SCAT_FLOW_SPLIT) != keys_split_drawn) { keys_split_drawn = set.sc_flow == SCAT_FLOW_SPLIT; lit_drawn = ~0u; }
            for (k = 0; k < 27u; k++) {
                on = (prev >> k & 1u) || (vowel < SCAT_ROLES && scat_split_role((int32_t)k) == vowel);
                if (on) lit |= 1u << k;
                fm1_led_key(KEY_LED(k), on);
            }
        }
        fm1_led_key(BTN_OCT_DOWN, (int8_t)set.oct < 0);
        fm1_led_key(BTN_OCT_UP, (int8_t)set.oct > 0);
        fm1_led_key(BTN_PLAY, run_on != 0);
        fm1_led_key(BTN_FX, fx_page != 0);
        fm1_led_key(BTN_EDIT, page != PAGE_CHOP);
        fm1_led_key(BTN_HOME, hold != 0);

        idle_ok = 1;
        if (page_drawn) {
            page_drawn = 0;
            draw_page();
            if (fx_page) draw_fx();
        }
        if (lit != lit_drawn) { lit_drawn = lit; draw_keys(lit); }
        if (run_on != run_drawn) { run_drawn = run_on; draw_run(run_on); }
        if (fm1_ms - load_at > 500u) {
            uint32_t peak = load_peak;
            if (clk_follow) run_drawn = ~0u;      /* the clock's tempo, now and then */
            load_at = fm1_ms;
            load_peak = 0;
            draw_load(load_now, peak, scat_sounding());
        }
        idle_ok = 0;

        if (dirty && !run_on && !scat_sounding() && fm1_ms - t_change > 2000u) {   /* an erase stalls the sound, so only when silent */
            settings_save(&set, sizeof set);
            dirty = 0;
        }
    }
}
