// SPDX-License-Identifier: AGPL-3.0-or-later
// The Autoscats. See scat.h. The lattice and its excitation follow Plaits' LPC synth (Emilie Gillet, MIT: the notice is kept in
// scat_kit.h with the tables taken from it); the chop grammar is Audiothurgist's Classic (BreakFix), as in PocketDynamo's chop.h,
// and the cell playback after PocketDynamo's BREAK, both by the same author as this file.
#include "scat.h"

#ifndef DEM_DATA
#define DEM_DATA
#endif
#include "scat_tables.h"
#include "scat_flow.h"
// The voices: KITS, their names, and which are tonal (Mandarin: a syllable's pitch is its tone, so no line melody over it, and the kick
// looks for its own rounded vowel group). A private build's come from scat_private_kits.h in the private folder, which also lists its
// vocabularies as SCAT_PRIVATE_VOCABS (entries of scat_vocab). Lyrics and recordings there are other people's: never in a shared build.
#ifdef SCAT_PRIVATE_KIT
#include "scat_private_kits.h"
#else
#include "scat_kit_zh.h"
#include "scat_kit_en.h"
static const scat_kit *const KITS[SCAT_LANGUAGES] = {&SCAT_ZH_KIT, &SCAT_EN_KIT};
static const char *const LANGUAGE_NAMES[SCAT_LANGUAGES] = {"MANDARIN", "ENGLISH"};
static const uint8_t TONAL[SCAT_LANGUAGES] = {1, 0};
#endif
#ifndef SCAT_PRIVATE_KIT
static const uint8_t LANG_STYLE[SCAT_LANGUAGES] = {0, 0};
#endif
// Rhyme timings for KEYS (scat.h, scat_style). Three hand-made: POETRY's own (answers a half bar and a bar later, a little at a bar and a
// half and two), WIDE (answers a bar and more apart, not at the half bar) and STACK (vowel chains and rhymes stacked back to back). A private
// build adds its own (SCAT_PRIVATE_STYLES, with their names; its ring is SCAT_PRIVATE_RING of them, from the first); a voice's own words
// use LANG_STYLE's, a vocabulary its own.
static const scat_style STYLES[] = {
    {{160, 48, 160, 48, 96, 112}, 128, 64, 64, {2, 0}, {16, 16}, {90, 0}, 0},           // POETRY: a thread twice a bar
    {{56, 64, 150, 64, 120, 130}, 100, 64, 64, {2, 0}, {32, 16}, {90, 0}, 0},           // WIDE: once a bar
    {{140, 64, 140, 64, 72, 72}, 160, 150, 80, {4, 3}, {16, 16}, {140, 100}, 200},      // STACK: every beat, and a second thread
#ifdef SCAT_PRIVATE_STYLES
    SCAT_PRIVATE_STYLES
#endif
};
static const char *const STYLE_NAMES[] = {"POETRY", "WIDE", "STACK",
#ifdef SCAT_PRIVATE_STYLE_NAMES
    SCAT_PRIVATE_STYLE_NAMES
#endif
};
#define N_STYLES (sizeof STYLES / sizeof STYLES[0])
#ifdef SCAT_PRIVATE_RING
#define RING_FIRST SCAT_PUBLIC_STYLES
#define RING_N SCAT_PRIVATE_RING
#else
#define RING_FIRST 0u
#define RING_N SCAT_PUBLIC_STYLES
#endif
static const scat_vocab VOCABS[] = {
#ifdef SCAT_PRIVATE_VOCABS
    SCAT_PRIVATE_VOCABS
#endif
    {0, 0, 0, 0, 0}                     // (the end)
};

#define ORDER 10
#define SUB 25u                         // lattice samples between filter updates: 8 for each 25 ms frame
#define ONE 16384                       // full level in the lattice; it may reach twice this, as in Plaits
#define STATE_MAX 65535
#define RATE_NOTE69 236223201u          // 440 / 8000, as a Q32 phase step: A4 on the 8 kHz clock
#define MUL15(a, b) (((a) * (b) + (1 << 14)) >> 15)

// 2^(n/12) and 2^(n/96), Q16
static const uint32_t OCT12[12] DEM_DATA = {65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715};
static const uint32_t OCT96[8] DEM_DATA = {65536, 66011, 66489, 66971, 67456, 67945, 68438, 68933};

typedef struct {
    int32_t s[ORDER];
    uint32_t phase, inc;
    int32_t gain, target;               // Q15
    int32_t level;                      // Q15, with the note's level correction
    int32_t base_d8;                    // the note against A4 on this clock
    uint16_t pulse;
    uint8_t note, on, up;               // up: its key is up, but it sings the syllable out (KEYS)
    uint8_t run;                        // SPLIT: a run key's voice (it stays through the run's rests)
} voice_t;

static voice_t voice[SCAT_VOICES];

/* ---- KEYS: each key press sings a syllable at its natural speed, holds the middle of its vowel while the key is down, and sings the rest
 * out when the last key comes up. Which syllable is chosen as the key lands (keys_press, below): the hands choose when, and when chooses
 * whether it rhymes. */
enum { KS_IDLE, KS_HOLD, KS_RELEASE };
static volatile uint32_t keys_mode;
static uint32_t ks_state, ks_first, ks_frames, ks_hold, ks_pos, ks_inc;
static int32_t ks_tone;
static uint32_t ks_count, ks_last_len = 8u, ks_line, ks_clock, ks_up_at, ks_cur = SCAT_REST, ks_cur_at, ks_how, ks_total;
static uint32_t ks_strong = SCAT_REST, ks_strong_at, ks_strong_how;   // the line's last stressed syllable: what its end rhymes on
static uint32_t ks_chain[2] = {SCAT_REST, SCAT_REST};   // after a rhyme: the vowels that followed its partner, for the next presses
static volatile uint32_t ks_repeat;
// Anchors: strong syllables later presses can rhyme back to: a line's last before a breath, and every rhyme that lands (so chains go
// on). follow: the syllables sung right after one in its own line, for vowel chains; open: how many of those are still to come.
#define KS_ANCHORS 4u
// gen: how many answers deep in a chain of the same rhyme (each answer is due half as often from the fourth on, so rhymes move on).
// answered: when it was last answered; it answers once a window (a dense run would otherwise land two or three rhymes in one).
typedef struct { uint16_t syl, follow[2]; uint32_t at, line, answered; uint8_t open, gen; } ks_anchor;
static ks_anchor ks_anchors[KS_ANCHORS];
static uint32_t ks_anchor_next;
static uint16_t ks_recent[6];
static uint32_t ks_recent_at;
static uint64_t ks_rng = 0x9E3779B97F4A7C15ULL;
typedef struct { const scat_kit *kit; const scat_next (*next)[SCAT_NEXT_K]; const uint8_t *often; const scat_style *style;
                 uint32_t wild, scatty, poetry, tonal, seed; } ks_config;
static ks_config ks_cfgs[2];
static const ks_config *volatile ks_cfg;
static uint32_t ks_cfg_at;
static void keys_press(uint32_t from_run);
// SPLIT: the run. ks_split: notes below it run; run_ctx: the last four sixteenths (bit 0 the newest), for the flow; run_skip: the run
// started between sixteenths and the next is too close; run_line_min: syllables before this line may breathe at a bar's end (6 a bar,
// 14 two); beat_fill: the run just breathed, the beat answers.
static volatile uint32_t ks_split;
static uint32_t run_ctx, run_skip, run_line_min = 6u, run_rest, run_pending, run_pending_at;
// SPLIT's controls: a breath asked for, a rhyme to land, double time, lay back, scat (held), a new rhyme vowel to start, a vowel stacked
// (held; ks_stack the syllable everything rhymes with), and the vowel of the rhyme sound now (for the keys' lights).
static volatile uint32_t ks_rap = 20u;   // SCAT/RAP: 0 scat .. 20 rap
static volatile uint32_t ks_breath, ks_land, ks_double, ks_lay, ks_scat, ks_vowel_next = SCAT_ROLES, ks_vowel_held = SCAT_ROLES,
                         ks_vowel_now = SCAT_ROLES;
static uint32_t ks_stack = SCAT_REST, ks_restack;   // (the stack's first syllable: its anchor)
// Rhyme threads (scat_style): each a sound (its first stressed syllable in a scene) and whether it plays this scene; scenes are two bars by
// the clock, the second thread's a bar later, so the two hand off (rappers mostly run one rhyme sound, then the next: AABB).
// used: the last hit taken (sixteenth count + 1); k, rot: this scene's pattern (the style's, or one hit more, at a rotation of its own:
// real rhymes come back at all sorts of gaps, not only multiples of the beat).
typedef struct { uint16_t sound; uint32_t scene, used; uint8_t on, k, rot; } ks_thread_t;
static ks_thread_t ks_thr[2];
// The scene's consonants: the onsets and kinds of ending of the last six stressed syllables, which CONS leans toward.
static uint16_t ks_pal[6];
static uint32_t ks_pal_at, ks_pal_onsets, ks_pal_codas, ks_cons_now = 64u;
static uint32_t euclid_hit(uint32_t q, uint32_t k, uint32_t n, uint32_t rot);
static volatile uint32_t beat_fill;
static void run_step(uint32_t step, uint32_t lead);   // lead: frames from now until the step
// Run keys down (flash: the render in RAM may call nothing, so the run is stepped from scat_keys_block, before each block).
static uint32_t runners_cold(void)
{
    uint32_t v, n = 0;
    for (v = 0; v < SCAT_VOICES; v++) n += voice[v].on && voice[v].run && voice[v].target && !voice[v].up;
    return n;
}
static volatile int32_t bend_d8;
static const scat_take *volatile pending;
static const scat_take *take;
static uint32_t out_rate, tick_q8, step_q8, step_at, cell_age, cell_len, rate_q24, pos_q24, rat_at;
static int32_t dir;
static uint8_t resting, rat_pending;
static uint32_t cell_start;
static uint32_t gate_q8 = 255, tone_q8 = 256, grit;
static int32_t tract_d8;
static uint32_t clock_inc, clock_frac, sub_left;
static int32_t y0, y1;
static int32_t k_now[ORDER], pulse_now, noise_now, tone_now, norm_now = 32767;
// Headroom: the more notes sing, the quieter each, about 1 / sqrt(n) past the first two, since they sing the same phrase in step.
static const int32_t NORM[SCAT_VOICES + 1] DEM_DATA = {32767, 32767, 26000, 21000, 18000};
static uint32_t noise_lfsr = 0xACE1u;

/* ---- The beat: drums made of the voice's own consonants. Three lattices like a voice's, each with its own filter: the kick sings a b, d
 * or g syllable's vowel with its pitch falling fast to a boom, the snare is a ch, t or k's noise, the hat an s's, cut short. They play on
 * the phrase clock's sixteenths, so the beat stays straight while the chop cuts the phrase. */
enum { DRUM_KICK, DRUM_SNARE, DRUM_HAT, DRUMS };
typedef struct {
    int32_t s[ORDER], k[ORDER];
    uint32_t phase, inc, inc_end;
    int32_t amp, decay;                 // Q15; decay is applied every 25 lattice samples
    int32_t lp;                         // the kick's low-pass
    uint16_t first, pulse;
    uint8_t frames, frame, sub, on, voiced;
} drum_t;
static drum_t drum[DRUMS];
static struct { uint16_t first; uint8_t frames, voiced; } volatile drum_src[DRUMS];
static volatile uint32_t beat_on, beat_level, beat_pattern;
static const uint8_t *volatile drum_frames;
static volatile uint8_t beat_restart;
// Four patterns, sixteenths of a bar as bits (bit 0 the downbeat): kick, snare, hat.
static const uint16_t BEAT_PATTERN[SCAT_BEATS][DRUMS] DEM_DATA = {
    {0x0481, 0x1010, 0x5555},           // boom bap: kick 1, the a of 2, 3-and; snare 2 and 4; hats on eighths
    {0x0801, 0x0100, 0x5555},           // half time: kick 1 and 3-a; snare on 3
    {0x0C49, 0x9010, 0xFFFF},           // busy: kicks pushed, a ghost snare at the end, hats on sixteenths
    {0x0101, 0x1010, 0x4444},           // sparse: kick 1 and 3, snare 2 and 4, hats off the beat
};
static const int32_t DRUM_GAIN[DRUMS] DEM_DATA = {32767, 22000, 9000};

#define mul_q16(a, b) ((uint32_t)(((uint64_t)(a) * (b)) >> 16))   /* (a macro: RAM code mustn't call out to flash) */

DEM_HOT static uint32_t ratio_d8(int32_t d8)    // 2^(d8/96), Q16
{
    int32_t oct = 0;
    uint32_t r;
    while (d8 < 0) { d8 += 96; oct--; }
    while (d8 >= 96) { d8 -= 96; oct++; }
    r = mul_q16(OCT12[d8 >> 3], OCT96[d8 & 7]);
    return oct >= 0 ? r << oct : r >> -oct;
}

static uint32_t ratio_cold(int32_t d8)           // (a copy for flash code: a direct branch can't reach RAM from there)
{
    int32_t oct = 0;
    uint32_t r;
    while (d8 < 0) { d8 += 96; oct--; }
    while (d8 >= 96) { d8 -= 96; oct++; }
    r = mul_q16(OCT12[d8 >> 3], OCT96[d8 & 7]);
    return oct >= 0 ? r << oct : r >> -oct;
}

DEM_HOT static void frame_read(const uint8_t *frames, uint32_t f, int32_t *k, int32_t *energy, int32_t *voiced)
{
    const uint8_t *p = frames + f * 6u;
    uint32_t b0 = p[0], b1 = p[1], b2 = p[2], b3 = p[3], b4 = p[4], b5 = p[5];
    *energy = (int32_t)SCAT_ENERGY[b0 & 15u] << 7;
    *voiced = (b0 >> 4) & 1;
    k[0] = SCAT_K0[b1 & 31u];
    k[1] = SCAT_K1[b2 & 31u];
    k[2] = (int32_t)SCAT_K2[b3 & 15u] * 256;
    k[3] = (int32_t)SCAT_K3[b3 >> 4] * 256;
    k[4] = (int32_t)SCAT_K4[b4 & 15u] * 256;
    k[5] = (int32_t)SCAT_K5[b4 >> 4] * 256;
    k[6] = (int32_t)SCAT_K6[b5 & 15u] * 256;
    k[7] = (int32_t)SCAT_K7[b1 >> 5] * 256;
    k[8] = (int32_t)SCAT_K8[b2 >> 5] * 256;
    k[9] = (int32_t)SCAT_K9[b0 >> 5] * 256;
}

DEM_HOT static void drum_load(drum_t *d)
{
    int32_t e, vo;
    frame_read(drum_frames, (uint32_t)d->first + d->frame, d->k, &e, &vo);
}

// A hit: its source frames from the start, its filter, its envelope.
DEM_HOT static void drum_start(uint32_t which)
{
    drum_t *d = &drum[which];
    uint32_t m;
    if (!drum_frames || !drum_src[which].frames) return;
    for (m = 0; m < ORDER; m++) d->s[m] = 0;
    d->lp = 0;
    d->first = drum_src[which].first;
    d->frames = drum_src[which].frames;
    d->voiced = drum_src[which].voiced;
    d->frame = 0;
    d->sub = 0;
    d->phase = 0;
    d->pulse = 0;
    d->amp = 32767;
    // At 8 kHz times the tract: a kick sweeps from about 110 Hz down to 45, the decay sets each drum's length.
    d->inc = 59055800u;                 // 110 / 8000 as a Q32 phase step
    d->inc_end = 24158400u;             // 45 / 8000
    d->decay = which == DRUM_KICK ? 31200 : which == DRUM_SNARE ? 30000 : 26500;
    drum_load(d);
    d->on = 1;
}

// Every 25 lattice samples: the envelope, the kick's falling pitch, and the next source frame every 8 (a 25 ms frame).
DEM_HOT static void drum_update(void)
{
    uint32_t v;
    for (v = 0; v < DRUMS; v++) {
        drum_t *d = &drum[v];
        if (!d->on) continue;
        d->amp = MUL15(d->amp, d->decay);
        if (d->amp < 40) { d->on = 0; continue; }
        if (d->voiced && d->inc > d->inc_end) d->inc -= (d->inc - d->inc_end) >> 3;
        if (++d->sub >= 8u) {
            d->sub = 0;
            if (d->frame + 1u < d->frames) { d->frame++; drum_load(d); }
        }
    }
}

DEM_HOT static void beat_step(uint32_t step)
{
    uint32_t v, bit = 1u << (step & 15u), pat = beat_pattern < SCAT_BEATS ? beat_pattern : 0u;
    if (!beat_on || !beat_level) return;
    for (v = 0; v < DRUMS; v++)
        if (BEAT_PATTERN[pat][v] & bit) drum_start(v);
    if (beat_fill && (step & 15u) == 14u) drum_start(DRUM_SNARE);   // the run breathed: a snare and a hat into the next line
    if (beat_fill && (step & 15u) == 15u) { drum_start(DRUM_SNARE); drum_start(DRUM_HAT); beat_fill = 0; }
}

DEM_HOT static uint32_t any_drum(void) { return drum[0].on | drum[1].on | drum[2].on; }

// Where the reader is now: the filter, the levels and the tone. Runs every 25 lattice samples.
DEM_HOT static void update(uint32_t frames_in)
{
    const scat_take *t = take;
    uint32_t at = pos_q24 + (uint32_t)((int32_t)(rate_q24 * frames_in) * dir);
    uint32_t e = at >> 24, f = (at >> 16) & 255u, next = (e + (dir > 0 ? 1u : 255u)) & 255u, age = cell_age + frames_in;
    int32_t k_a[ORDER], k_b[ORDER], ea = 0, eb = 0, va = 0, vb = 0, i, pulse_t = 0, noise_t = 0, tone_t = 0;
    uint32_t v, gated;
    uint32_t fa = SCAT_REST, fb = SCAT_REST;
    if (!t) return;
    if (keys_mode) {
        gated = ks_state == KS_IDLE;
        if (!gated) {
            uint32_t kp = ks_pos + ks_inc * frames_in, kf;
            if (ks_state == KS_HOLD && kp > ks_hold) kp = ks_hold;
            kf = kp >> 24;
            fa = ks_first + (kf < ks_frames ? kf : ks_frames - 1u);
            fb = ks_first + (kf + 1u < ks_frames ? kf + 1u : ks_frames - 1u);
            f = (kp >> 16) & 255u;
        }
    } else {
        gated = resting || (uint64_t)age * 256u > (uint64_t)cell_len * gate_q8;
        if (!gated) { fa = t->frame[e]; fb = t->frame[next]; }
    }
    if (!gated) {
        if (fa != SCAT_REST) frame_read(t->kit->frames, fa, k_a, &ea, &va);
        if (fb != SCAT_REST) frame_read(t->kit->frames, fb, k_b, &eb, &vb);
        else if (fa != SCAT_REST) { for (i = 0; i < ORDER; i++) k_b[i] = k_a[i]; vb = va; }
        if (fa == SCAT_REST && fb != SCAT_REST) { for (i = 0; i < ORDER; i++) k_a[i] = k_b[i]; va = vb; }
        if (fa != SCAT_REST || fb != SCAT_REST) {
            int32_t w = (int32_t)f, wa = 256 - w;
            int32_t pa = va ? ea : 0, pb = vb ? eb : 0, na = va ? 0 : ea, nb = vb ? 0 : eb;
            pulse_t = (pa * wa + pb * w) >> 8;
            noise_t = (na * wa + nb * w) >> 8;
            for (i = 0; i < ORDER; i++)
                k_now[i] += (((k_a[i] * wa + k_b[i] * w) >> 8) - k_now[i]) / 2;   // the half-way step: a cut can't click
            tone_t = keys_mode ? ks_tone : t->tone[e];
        }
    }
    pulse_now += (pulse_t - pulse_now) / 2;
    noise_now += (noise_t - noise_now) / 2;
    tone_now = (tone_t * (int32_t)tone_q8) >> 8;
    {
        uint32_t on = 0;
        for (v = 0; v < SCAT_VOICES; v++) on += voice[v].on;
        norm_now += (NORM[on] - norm_now) / 2;
    }
    for (v = 0; v < SCAT_VOICES; v++) {
        voice_t *o = &voice[v];
        uint32_t r;
        if (!o->on) continue;
        o->gain += (o->target - o->gain) / 2;
        if (!o->target && o->gain < 64) { o->on = 0; continue; }
        r = ratio_d8(o->base_d8 + tone_now - tract_d8 + bend_d8);
        o->inc = mul_q16(RATE_NOTE69, r);
    }
}

DEM_HOT static int32_t lattice_tick(void)
{
    int32_t sum = 0, n;
    uint32_t v;
    noise_lfsr = (noise_lfsr >> 1) ^ ((0u - (noise_lfsr & 1u)) & 0xB400u);
    n = noise_lfsr & 1u ? noise_now : -noise_now;
    for (v = 0; v < SCAT_VOICES; v++) {
        voice_t *o = &voice[v];
        int32_t x, lat[ORDER + 1], m;
        uint32_t before;
        if (!o->on) continue;
        before = o->phase;
        o->phase = before + o->inc;
        if (o->phase < before) {                // a new pitch period, starting part way through this sample
            uint32_t rem = o->phase, d = o->inc >> 1, frac = 0, b;
            for (b = 0; b < 5u; b++) {
                frac <<= 1;
                if (rem >= d) { rem -= d; frac |= 1u; }
                d >>= 1;
            }
            o->pulse = (uint16_t)(frac > 31u ? 31u : frac);
        }
        x = n;
        if (o->pulse < SCAT_PULSE_N) {
            x += (SCAT_PULSE[o->pulse] * pulse_now) >> 7;
            o->pulse = (uint16_t)(o->pulse + 32u);
        }
        // Q15 levels to the lattice's: 1.0 -> ONE, and Plaits' gain of 1.5.
        x = (MUL15(x, o->level) * 3) >> 2;
        lat[ORDER] = x;
        for (m = ORDER - 1; m >= 0; m--)
            lat[m] = lat[m + 1] - MUL15(k_now[m], o->s[m]);
        if (lat[0] > 2 * ONE) lat[0] = 2 * ONE;
        else if (lat[0] < -2 * ONE) lat[0] = -2 * ONE;
        for (m = ORDER - 1; m > 0; m--) {
            int32_t s = o->s[m - 1] + MUL15(k_now[m - 1], lat[m - 1]);
            o->s[m] = s > STATE_MAX ? STATE_MAX : s < -STATE_MAX ? -STATE_MAX : s;
        }
        o->s[0] = lat[0];
        sum += MUL15(lat[0], o->gain);
    }
    sum = MUL15(sum, norm_now);
    {
        int32_t dsum = 0;
        for (v = 0; v < DRUMS; v++) {
            drum_t *d = &drum[v];
            int32_t x, lat[ORDER + 1], m;
            uint32_t before;
            if (!d->on) continue;
            if (d->voiced) {
                before = d->phase;
                d->phase = before + d->inc;
                if (d->phase < before) d->pulse = 0;
                x = 0;
                if (d->pulse < SCAT_PULSE_N) { x = SCAT_PULSE[d->pulse] * 160; d->pulse = (uint16_t)(d->pulse + 32u); }
            } else {
                x = noise_lfsr & 2u ? 9000 : -9000;
            }
            x = MUL15(x, d->amp);
            lat[ORDER] = x;
            for (m = ORDER - 1; m >= 0; m--)
                lat[m] = lat[m + 1] - MUL15(d->k[m], d->s[m]);
            if (lat[0] > 2 * ONE) lat[0] = 2 * ONE;
            else if (lat[0] < -2 * ONE) lat[0] = -2 * ONE;
            for (m = ORDER - 1; m > 0; m--) {
                int32_t q = d->s[m - 1] + MUL15(d->k[m - 1], lat[m - 1]);
                d->s[m] = q > STATE_MAX ? STATE_MAX : q < -STATE_MAX ? -STATE_MAX : q;
            }
            d->s[0] = lat[0];
            if (v == DRUM_KICK) {
                // A beatboxer's kick: the lips' burst (the voice's own b, d or g, low-passed near 200 Hz) over a hum that falls with it.
                // The hum is a parabola on the pitch's phase, close enough to a sine.
                int32_t q = (int32_t)(d->phase >> 16) - 32768, hum;
                hum = (q * (32768 - (q < 0 ? -q : q))) >> 13;
                d->lp += MUL15(lat[0] - d->lp, 4900);
                dsum += MUL15(d->lp, DRUM_GAIN[v]) + MUL15(MUL15(hum, d->amp), 9000);
            } else {
                dsum += MUL15(lat[0], DRUM_GAIN[v]);
            }
        }
        sum += MUL15(dsum, (int32_t)beat_level);
    }
    return sum;
}

DEM_HOT static void jump(uint32_t to)
{
    pos_q24 = to;
    cell_start = to;
}

DEM_HOT static void start_cell(int fresh)
{
    const scat_take *t = take;
    int32_t src = t->src[step_at], new_dir;
    uint32_t len = t->len[step_at] > 0 ? (uint32_t)t->len[step_at] : 1u, at;
    cell_age = 0;
    cell_len = (tick_q8 * 2u * len) >> 8;
    rat_pending = src >= 0 && t->rat[step_at];
    rat_at = (tick_q8) >> 8;                    // half a step
    if (src == SCAT_CHOP_REST) { resting = 1; return; }
    resting = 0;
    new_dir = t->rev[step_at] ? -1 : 1;
    at = t->rev[step_at] ? (((uint32_t)src + len) * SCAT_PER_STEP - 1u) << 24 : ((uint32_t)src * SCAT_PER_STEP) << 24;
    if (!fresh && new_dir == dir) {             // already there, near enough: keep reading, no cut
        int32_t gap = (int32_t)(at - pos_q24);
        int32_t near = (int32_t)(SCAT_PER_STEP << 22);
        if (gap < near && gap > -near) return;
    }
    dir = new_dir;
    jump(at);
}

static void (*volatile start_cell_fn)(int) = start_cell;   /* flash code reaches RAM through a pointer */

DEM_HOT static void part(int32_t *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        clock_frac += clock_inc;
        if (clock_frac >= 65536u) {
            clock_frac -= 65536u;
            y0 = y1;
            if (!sub_left) { update(i); drum_update(); sub_left = SUB; }
            sub_left--;
            y1 = lattice_tick();
        }
        out[i] += grit ? y1 : y0 + (((y1 - y0) * (int32_t)(clock_frac >> 4)) >> 12);
    }
    pos_q24 += (uint32_t)((int32_t)(rate_q24 * n) * dir);
    cell_age += n;
}

DEM_HOT static uint32_t any_voice(void)
{
    uint32_t v, n = 0;
    for (v = 0; v < SCAT_VOICES; v++) n |= voice[v].on;
    return n;
}

DEM_HOT void scat_render(int32_t *out, uint32_t n)
{
    if (!tick_q8) return;                       /* the sound starts before scat_init has run */
    if (beat_restart) { beat_restart = 0; beat_step(0); }
    ks_clock += n;
    if (keys_mode && ks_state != KS_IDLE) {     // the KEYS reader, a block at a time (update() looks inside the block)
        ks_pos += ks_inc * n;
        if (ks_state == KS_HOLD && ks_pos > ks_hold) ks_pos = ks_hold;
        if (ks_state == KS_RELEASE && (ks_pos >> 24) >= ks_frames) {
            uint32_t v;
            ks_state = KS_IDLE;
            for (v = 0; v < SCAT_VOICES; v++)   // (a run key still down keeps its voice for the run's next syllable)
                if (!voice[v].run || voice[v].up) { voice[v].target = 0; voice[v].up = 0; }
        }
    }
    while (n) {
        uint32_t m = n, until = step_q8 >> 8;
        if (!until) {
            if (pending) { take = pending; pending = 0; }
            if (take) {
                step_at = (step_at + 1u) % SCAT_STEPS;
                if (take->src[step_at] != SCAT_CHOP_INTERIOR) start_cell(0);
                beat_step(step_at);
            }
            step_q8 += tick_q8 * 2u;
            continue;
        }
        if (until < m) m = until;
        if (rat_pending) {
            if (cell_age >= rat_at) { rat_pending = 0; pos_q24 = cell_start; }
            else if (rat_at - cell_age < m) m = rat_at - cell_age;
        }
        if (take && (any_voice() || any_drum() || y0 || y1)) part(out, m);
        else if (take) { pos_q24 += (uint32_t)((int32_t)(rate_q24 * m) * dir); cell_age += m; }  // silent: only the clock runs
        step_q8 -= m << 8;
        out += m;
        n -= m;
    }
}

static void set_clock(void)
{
    // The lattice runs at 8 kHz times the tract's ratio; the note is held still against it in update().
    clock_inc = (8000u * ratio_cold(tract_d8)) / out_rate;      // Q16 per output frame
}

void scat_init(uint32_t output_rate)
{
    uint32_t v;
    out_rate = output_rate;
    for (v = 0; v < SCAT_VOICES; v++) voice[v].on = 0;
    take = 0;
    pending = 0;
    step_at = 0;
    dir = 1;
    resting = 1;
    set_clock();
    scat_tempo(120);
    ks_inc = (40u << 24) / output_rate;          // 40 frames a second, Q24 frames per output frame
}

void scat_keys(uint32_t on)
{
    keys_mode = on;
    if (!on) ks_state = KS_IDLE;
}

void scat_keys_reset(void)
{
    uint32_t i;
    ks_count = 0;
    ks_last_len = 8u;
    ks_cur = ks_strong = SCAT_REST;
    ks_how = SCAT_HOW_FLOW;
    ks_chain[0] = ks_chain[1] = SCAT_REST;
    for (i = 0; i < KS_ANCHORS; i++) { ks_anchors[i].syl = SCAT_REST; ks_anchors[i].gen = 0; }
    for (i = 0; i < 2u; i++) { ks_thr[i].sound = SCAT_REST; ks_thr[i].scene = 0; ks_thr[i].on = 0; }
    for (i = 0; i < 6u; i++) ks_pal[i] = SCAT_REST;
    ks_pal_onsets = ks_pal_codas = 0;
    for (i = 0; i < 6u; i++) ks_recent[i] = SCAT_REST;
    if (ks_cfg) ks_rng = ((uint64_t)(ks_cfg->seed * 0x9E3779B1u + 0x7F4A7C15u) << 32) | (ks_cfg->seed ^ 0xC0DEu) | 1u;
}

void scat_keys_repeat(uint32_t on) { ks_repeat = on; }
void scat_keys_split(uint32_t note) { ks_split = note; }
void scat_keys_rap(uint32_t r) { ks_rap = r > 20u ? 20u : r; }

static const uint8_t SPLIT_ROLE[27] = {
    SCAT_ROLE_RUN, SCAT_ROLE_BREATH, SCAT_ROLE_RUN, SCAT_ROLE_LAND, SCAT_ROLE_RUN, SCAT_ROLE_DOUBLE, SCAT_ROLE_RUN,   // F F# G G# A A# B
    SCAT_ROLE_RUN, SCAT_ROLE_LAYBACK, SCAT_ROLE_RUN, SCAT_ROLE_SCAT, SCAT_ROLE_RUN, SCAT_ROLE_RUN,                  // C C# D D# E F
    SCAT_ROLE_AH, SCAT_ROLE_TAP, SCAT_ROLE_EE, SCAT_ROLE_TAP, SCAT_ROLE_OO, SCAT_ROLE_TAP, SCAT_ROLE_TAP,            // F# G G# A A# B C
    SCAT_ROLE_OH, SCAT_ROLE_TAP, SCAT_ROLE_AY, SCAT_ROLE_TAP, SCAT_ROLE_TAP, SCAT_ROLE_EYE, SCAT_ROLE_TAP};          // C# D D# E F F# G
static const char *const ROLE_NAMES[SCAT_ROLES] = {"RUN", "TAP", "BREATH", "LAND IT", "DOUBLE", "LAY BACK", "SCAT",
                                                   "AH", "EE", "OO", "OH", "AY", "EYE"};
uint32_t scat_split_role(int32_t key) { return key < 0 ? SCAT_ROLE_RUN : key > 26 ? SCAT_ROLE_TAP : SPLIT_ROLE[key]; }
const char *scat_role_name(uint32_t role) { return role < SCAT_ROLES ? ROLE_NAMES[role] : ""; }
uint32_t scat_keys_vowel(void) { return ks_vowel_now; }

// The vowel keys, as each kit labels vowels: English by vowel group (family >> 3: aa, iy, uw, ow, ey, ay), Mandarin by its rhyme family
// (a, i, u, o/e, ei, ai).
static const uint8_t VOWEL_EN[6] = {0, 10, 14, 11, 8, 5}, VOWEL_ZH[6] = {0, 16, 24, 8, 9, 1};
static uint32_t has_vowel(const scat_kit *k, uint32_t s, uint32_t v, uint32_t tonal)
{
    return tonal ? k->syl[s].family == VOWEL_ZH[v] : (uint32_t)(k->syl[s].family >> 3) == VOWEL_EN[v];
}
static uint32_t vowel_of(const scat_kit *k, uint32_t s, uint32_t tonal)
{
    uint32_t v;
    for (v = 0; v < 6u; v++) if (has_vowel(k, s, v, tonal)) return SCAT_ROLE_AH + v;
    return SCAT_ROLES;
}

// A control key down or up (SPLIT; from scat_on and scat_off).
static void control(uint32_t role, uint32_t down)
{
    switch (role) {
    case SCAT_ROLE_BREATH:                      // end the line now: sing out, rest two sixteenths, and the beat answers
        if (!down) break;
        ks_breath = 1;
        run_rest = 2u;
        beat_fill = 1;
        if (ks_state == KS_HOLD) { ks_state = KS_RELEASE; ks_up_at = ks_clock; }
        break;
    case SCAT_ROLE_LAND: if (down) ks_land = 1; break;
    case SCAT_ROLE_DOUBLE: ks_double = down; break;
    case SCAT_ROLE_LAYBACK: ks_lay = down; break;
    case SCAT_ROLE_SCAT: ks_scat = down; break;
    default:
        if (role < SCAT_ROLE_AH || role >= SCAT_ROLES) break;
        if (down) { ks_vowel_next = role; ks_vowel_held = role; ks_vowel_now = role; }
        else if (ks_vowel_held == role) { ks_vowel_held = SCAT_ROLES; ks_stack = SCAT_REST; }
    }
}

// Before each block of sound (from whoever calls scat_render, outside it): if a sixteenth starts within the next n frames, the run takes
// that step now, up to a block early (the render, in RAM, can't call out to do it on the frame).
// DOUBLE TIME: the run also steps half way through each sixteenth (the same step, flagged 0x100), so the flow runs in thirty-seconds.
void scat_keys_block(uint32_t n)
{
    uint32_t until = step_q8 >> 8, half = ((tick_q8 * 2u) >> 8) / 2u;
    if (!keys_mode || !take) return;
    if (run_pending && (int32_t)(run_pending_at - ks_clock) < (int32_t)n) {   // a laid-back syllable due in this block
        run_pending = 0;
        if (runners_cold()) keys_press(1);
    }
    if (!runners_cold()) { run_pending = 0; return; }
    if (until < n) run_step((step_at + 1u) % SCAT_STEPS, until);
    else if (ks_double && until > half && until - half < n) run_step(step_at | 0x100u, until - half);
}
void scat_bend(int32_t d8) { bend_d8 = d8; }
uint32_t scat_keys_sung(uint32_t *how, uint32_t *count) { if (how) *how = ks_how; if (count) *count = ks_total; return ks_cur; }

void scat_use(const scat_take *t) { pending = t; }
uint32_t scat_busy(void) { return pending != 0; }

void scat_tempo(uint32_t bpm) { scat_tempo_q8((out_rate * 60u * 32u) / bpm); }

void scat_tempo_q8(uint32_t tick)
{
    tick_q8 = tick;                             // frames a 32nd, Q8, as the beat's
    rate_q24 = (SCAT_PER_STEP << 24) / ((tick_q8 * 2u) >> 8);
    if (!step_q8) step_q8 = tick_q8 * 2u;
}

// MIDI clock, from the audio interrupt before a block: sixteenth k (SCAT_ANY: whichever is nearest) began `ago` frames before this
// block. The phrase clock moves half way there; far out (a start that missed, a jump), it goes there at once.
int32_t scat_sync(uint32_t k, uint32_t ago)
{
    int32_t len = (int32_t)((tick_q8 * 2u) >> 8), until = (int32_t)(step_q8 >> 8), err, d;
    if (!len || !take) return 0;
    if (k == SCAT_ANY) {                        // only the sixteenth's phase: where we are in our own step, against `ago`
        err = (len - until - (int32_t)ago) % len;
        if (err >= len / 2) err -= len;
        else if (err < -len / 2) err += len;
    } else {
        d = (int32_t)((step_at - k) & (SCAT_STEPS - 1u));
        if (d >= (int32_t)SCAT_STEPS / 2) d -= (int32_t)SCAT_STEPS;
        err = d * len + (len - until) - (int32_t)ago;   // frames ahead of the clock
        if (err > 2 * len || err < -2 * len) {
            step_at = (k + ago / (uint32_t)len) & (SCAT_STEPS - 1u);
            step_q8 = (uint32_t)(len - (int32_t)(ago % (uint32_t)len)) << 8;
            start_cell_fn(1);
            return err;
        }
    }
    d = err / 2;
    if (until + d < 1) d = 1 - until;            // the next step at once; the rest next time
    step_q8 = (uint32_t)(until + d) << 8 | (step_q8 & 0xFFu);
    return err;
}

void scat_shape(uint32_t gate, uint32_t tone, int32_t tract, uint32_t g)
{
    gate_q8 = gate;
    tone_q8 = tone;
    grit = g;
    if (tract != tract_d8) { tract_d8 = tract; set_clock(); }
}

void scat_restart(void)
{
    if (pending) { take = pending; pending = 0; }
    step_at = 0;
    step_q8 = tick_q8 * 2u;
    dir = 1;
    if (take) start_cell_fn(1);
    beat_restart = 1;
}

/* ---- The beat's settings and its sounds, from the main loop. The kit's onsets are numbered as tools/scatkit.py's ONSETS. */
enum { ON_B = 1, ON_D = 5, ON_T = 6, ON_G = 9, ON_K = 10, ON_Q = 13, ON_X = 14, ON_C = 17, ON_S = 18, ON_CH = 20, ON_SH = 21 };

// The first syllable (the kit is in corpus order, so the most common) with one of these onsets, enough frames, and (vowel group, if
// not 0xFF) the vowel wanted.
static int32_t find_onset(const scat_kit *k, const uint8_t *onsets, uint32_t n_onsets, uint32_t group)
{
    uint32_t i, s;
    for (i = 0; i < n_onsets; i++)
        for (s = 0; s < k->n; s++)
            if (k->syl[s].onset == onsets[i] && k->syl[s].frames >= 4u && k->syl[s].ini >= 1u && (group == 0xFFu || (k->syl[s].family >> 3) == group))
                return (int32_t)s;
    return -1;
}

// A consonant's frames start with what came before it (the last vowel's tail, a stop's silence): its sound is the unvoiced frames
// with energy. The longest such run in the consonant, and its brightest frame (the most positive first reflection: tilted up).
static uint32_t noise_run(const scat_kit *k, uint32_t s, uint32_t *first, uint32_t *bright)
{
    const scat_syl *y = &k->syl[s];
    uint32_t f, run = 0, best = 0, at = 0;
    int32_t top = -40000;
    for (f = 0; f < y->ini; f++) {
        const uint8_t *p = k->frames + ((uint32_t)y->first + f) * 6u;
        if (!(p[0] >> 4 & 1u) && (p[0] & 15u)) {
            if (++run > best) { best = run; at = f + 1u - run; }
            if (SCAT_K0[p[1] & 31u] > top) { top = SCAT_K0[p[1] & 31u]; *bright = y->first + f; }
        } else {
            run = 0;
        }
    }
    *first = y->first + at;
    return best;
}

void scat_beat_kit(uint32_t language)
{
    static const uint8_t KICK[] = {ON_B, ON_D, ON_G}, SNARE[] = {ON_CH, ON_C, ON_Q, ON_T, ON_K, ON_SH}, HAT[] = {ON_S, ON_X, ON_SH, ON_T};
    const scat_kit *k = KITS[language < SCAT_LANGUAGES ? language : 0];
    int32_t s;
    uint32_t i, first = 0, bright = 0, n;
    beat_on = 0;                        // (quiet while the sources change)
    for (i = 0; i < DRUMS; i++) { drum_src[i].frames = 0; drum[i].on = 0; }
    drum_frames = k->frames;
    // The kick: a rounded vowel if there is one (bu, boo, doo), else any; from where its vowel starts.
    s = find_onset(k, KICK, sizeof KICK, TONAL[language < SCAT_LANGUAGES ? language : 0] ? 3u : 14u);
    if (s < 0) s = find_onset(k, KICK, sizeof KICK, 0xFFu);
    if (s >= 0) {
        const scat_syl *y = &k->syl[s];
        uint32_t vf = (uint32_t)y->frames - y->ini;
        drum_src[DRUM_KICK].first = (uint16_t)(y->first + y->ini);
        drum_src[DRUM_KICK].frames = (uint8_t)(vf > 3u ? 3u : vf);
        drum_src[DRUM_KICK].voiced = 1;
    }
    // The snare: the first of its onsets whose consonant has at least two frames of noise.
    for (i = 0; i < sizeof SNARE; i++) {
        uint32_t t;
        for (t = 0; t < k->n; t++) {
            if (k->syl[t].onset != SNARE[i] || k->syl[t].ini < 2u) continue;
            if ((n = noise_run(k, t, &first, &bright)) >= 2u) {
                drum_src[DRUM_SNARE].first = (uint16_t)first;
                drum_src[DRUM_SNARE].frames = (uint8_t)(n > 4u ? 4u : n);
                drum_src[DRUM_SNARE].voiced = 0;
                goto snare_done;
            }
        }
    }
snare_done:
    // The hat: the brightest noise frame of an s (or the next best onset).
    for (i = 0; i < sizeof HAT; i++) {
        uint32_t t;
        for (t = 0; t < k->n; t++) {
            if (k->syl[t].onset != HAT[i]) continue;
            if (noise_run(k, t, &first, &bright)) {
                drum_src[DRUM_HAT].first = (uint16_t)bright;
                drum_src[DRUM_HAT].frames = 1;
                drum_src[DRUM_HAT].voiced = 0;
                return;
            }
        }
    }
}

void scat_beat(uint32_t on, uint32_t level, uint32_t pattern)
{
    beat_level = level > 32767u ? 32767u : level;
    beat_pattern = pattern;
    beat_on = on;
}

void scat_on(uint32_t note, int32_t d8, int32_t level)
{
    uint32_t v, pick = 0;
    int32_t base = ((int32_t)note - 69) * 8 + d8;
    uint32_t role = keys_mode && ks_split ? scat_split_role((int32_t)note - (int32_t)ks_split) : SCAT_ROLE_TAP, run = role == SCAT_ROLE_RUN;
    if (role >= SCAT_ROLE_BREATH) { control(role, 1); return; }   // (a control key sings nothing)
    if (keys_mode && take) {
        if (!run) keys_press(0);
        else if (!runners_cold()) {                  // the run starts: a syllable now, then the flow from the next sixteenth (unless it's too close)
            uint32_t six = (tick_q8 * 2u) >> 8;
            keys_press(1);
            run_ctx = 1u;
            run_skip = (step_q8 >> 8) < six / 2u;
        }
        for (v = 0; v < SCAT_VOICES; v++)       // a note let go that was singing the last syllable out stops for this one
            if (voice[v].on && voice[v].up) { voice[v].target = 0; voice[v].up = 0; }
    }
    // Each voice takes a free slot, or the first; a held note doesn't sound twice.
    for (v = 0; v < SCAT_VOICES; v++)
        if (voice[v].on && voice[v].note == note) { pick = v; goto found; }
    for (v = 0; v < SCAT_VOICES; v++)
        if (!voice[v].on) { pick = v; goto fresh; }
    pick = 0;
fresh:
    for (v = 0; v < ORDER; v++) voice[pick].s[v] = 0;
    voice[pick].phase = 0;
    voice[pick].pulse = 0;
    voice[pick].gain = 0;
found:
    voice[pick].note = (uint8_t)note;
    voice[pick].base_d8 = base;
    voice[pick].target = 32767;
    voice[pick].up = 0;
    voice[pick].run = (uint8_t)run;
    // Pulses come more often on a higher note: keep the level steady. sqrt(100 Hz / f) = 2^(-d/24), and 100 Hz is 25.8 semitones under A4.
    voice[pick].level = (int32_t)(((uint64_t)(uint32_t)level * ratio_cold(-(base + 206) / 2)) >> 16);
    voice[pick].inc = mul_q16(RATE_NOTE69, ratio_cold(base - tract_d8));
    voice[pick].on = 1;
}

void scat_off(uint32_t note)
{
    uint32_t v, role = keys_mode && ks_split ? scat_split_role((int32_t)note - (int32_t)ks_split) : SCAT_ROLE_TAP;
    if (role >= SCAT_ROLE_BREATH) { control(role, 0); return; }
    if (keys_mode && ks_state == KS_HOLD) {
        uint32_t held = 0;
        for (v = 0; v < SCAT_VOICES; v++)
            held += voice[v].on && voice[v].target && !voice[v].up && voice[v].note != note;
        if (!held) {                            // the last key up: sing the syllable out, then stop
            for (v = 0; v < SCAT_VOICES; v++)
                if (voice[v].on && voice[v].note == note) voice[v].up = 1;
            ks_state = KS_RELEASE;
            ks_up_at = ks_clock;
            return;
        }
    }
    for (v = 0; v < SCAT_VOICES; v++)
        if (voice[v].on && voice[v].note == note) voice[v].target = 0;
}

uint32_t scat_sounding(void)
{
    uint32_t v, n = 0;
    for (v = 0; v < SCAT_VOICES; v++) n += voice[v].on;
    return n;
}

uint32_t scat_step(void) { return step_at; }

const char *scat_syllable_name(const scat_take *t, uint32_t s) { return t->kit && s < t->kit->n ? t->kit->names[s] : "-"; }
const char *scat_language_name(uint32_t language) { return language < SCAT_LANGUAGES ? LANGUAGE_NAMES[language] : "?"; }

static uint32_t vocab_sel;
static const scat_vocab *vocab_of(uint32_t language, uint32_t v)   // the v-th vocabulary for this voice, from 1; 0 for none
{
    uint32_t i, n = 0;
    for (i = 0; v && VOCABS[i].name; i++)
        if (VOCABS[i].language == language && ++n == v) return &VOCABS[i];
    return 0;
}
uint32_t scat_vocab_count(uint32_t language)
{
    uint32_t i, n = 1;
    for (i = 0; VOCABS[i].name; i++) n += VOCABS[i].language == language;
    return n;
}
const char *scat_vocab_name(uint32_t language, uint32_t v)
{
    const scat_vocab *x = vocab_of(language, v);
    return x ? x->name : scat_language_name(language);   // (the voice's own words go by the voice's name)
}
void scat_use_vocab(uint32_t v) { vocab_sel = v; }

/* ---- the phrase: which syllable follows which, and how long each one gets. Not in the sound's way: this runs in the main loop. */
typedef struct { uint64_t s; } rng_t;
static uint32_t rng_next(rng_t *r)
{
    uint64_t s = r->s;
    s ^= s >> 12;
    s ^= s << 25;
    s ^= s >> 27;
    r->s = s;
    return (uint32_t)((s * 0x2545F4914F6CDD1DULL) >> 32);
}
static uint32_t rng_u24(rng_t *r) { return rng_next(r) >> 8; }
static uint32_t rng_below(rng_t *r, uint32_t n) { return (uint32_t)(((uint64_t)rng_next(r) * n) >> 32); }
static void rng_seed(rng_t *r, uint64_t x) { r->s = x ? x : 0x9E3779B97F4A7C15ULL; }

static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    return x ^ (x >> 16);
}

// Fresh words: the last few syllables chosen weigh a third as much, everywhere a syllable is picked, so a phrase doesn't keep saying "sit
// ing sit ing". Only the same syllable again: a near-homophone (sit, wit) is a rhyme and untouched. Gentle on purpose, since rap repeats
// deliberately too (and SEQ repeats from the keys on demand). A rhyme still beats freshness: this only chooses among what keeps the ties.
#define RECENT 6u
static uint16_t recent[RECENT];
static uint32_t recent_at;
static void recent_clear(void) { uint32_t i; for (i = 0; i < RECENT; i++) recent[i] = SCAT_REST; recent_at = 0; }
static void recent_push(uint32_t s) { recent[recent_at++ % RECENT] = (uint16_t)s; }
static uint32_t is_recent(uint32_t s)
{
    uint32_t i;
    for (i = 0; i < RECENT; i++) if (recent[i] == s) return 1;
    return 0;
}
static uint32_t fresh(uint32_t s, uint32_t w) { return w && is_recent(s) ? w / 3u + 1u : w; }

// The kit as the builders see it: the voice's own, or with a vocabulary's followers in place of its own (often_now: the vocabulary's
// syllable counts, or 0). The take still points at the voice's own kit; only the builders read the followers.
static scat_kit kit_view;
static const uint8_t *often_now;
static const scat_kit *kit_for(uint32_t language)
{
    const scat_kit *k = KITS[language];
    const scat_vocab *v = vocab_of(language, vocab_sel);
    often_now = 0;
    if (!v) return k;
    kit_view = *k;
    kit_view.next = v->next;
    often_now = v->often;
    return &kit_view;
}

static uint32_t pick_any(const scat_kit *k, rng_t *r, uint32_t scatty)
{
    uint32_t tries;
    for (tries = 0; tries < 12u; tries++) {
        uint32_t s = rng_below(r, k->n);
        if (!(k->syl[s].flags & 1u) && rng_below(r, 20) < scatty) continue;
        if (is_recent(s) && tries < 2u) continue;
        return s;
    }
    return rng_below(r, k->n);
}

static uint32_t pick_next(const scat_kit *k, rng_t *r, uint32_t prev, uint32_t wild, uint32_t scatty)
{
    uint32_t i, total = 0, x;
    uint32_t w[SCAT_NEXT_K];
    if (rng_below(r, 20) < wild || prev >= k->n) return pick_any(k, r, scatty);
    for (i = 0; i < SCAT_NEXT_K; i++) {
        uint32_t s = k->next[prev][i].syl, wt = k->next[prev][i].weight;
        if (wt && !(k->syl[s].flags & 1u))    // a syllable that doesn't scat: fades as the knob goes up
            wt = (wt * (20u - scatty)) / 20u;
        w[i] = fresh(s, wt);
        total += wt;
    }
    if (!total) return pick_any(k, r, scatty);
    x = rng_below(r, total);
    for (i = 0; i < SCAT_NEXT_K; i++) {
        if (x < w[i]) return k->next[prev][i].syl;
        x -= w[i];
    }
    return pick_any(k, r, scatty);
}

static uint32_t pick_tone(const scat_kit *k, rng_t *r, uint32_t s)
{
    uint32_t i, total = 0, x, packed = k->syl[s].tones;   // five nibbles
    for (i = 0; i < 5u; i++) total += (packed >> (4u * i)) & 15u;
    if (!total) return 0;
    x = rng_below(r, total);
    for (i = 0; i < 5u; i++) {
        uint32_t w = (packed >> (4u * i)) & 15u;
        if (x < w) return i;
        x -= w;
    }
    return 0;
}

// One syllable into entries [at, at + count): the consonant as spoken, then the vowel fitted to what's left. Held longer than it
// was spoken, the vowel's middle stays still, which is how a singer holds one.
static void lay_syllable(scat_take *t, uint32_t at, uint32_t count, uint32_t s, uint32_t tone, uint32_t entry_us)
{
    const scat_syl *sy = &t->kit->syl[s];
    uint32_t ini = sy->ini, fin = sy->frames > ini ? (uint32_t)sy->frames - ini : 1u, cons = (ini * 25000u) / entry_us, i;
    uint32_t natural, attack, tail;
    if (cons > count * 2u / 5u) cons = count * 2u / 5u;
    if (ini && !cons) cons = 1;
    natural = (fin * 25000u) / entry_us;        // entries the vowel takes as spoken
    if (!natural) natural = 1;
    attack = natural / 3u;
    tail = natural - attack * 2u;
    for (i = 0; i < count; i++) {
        uint32_t f, x;
        if (i < cons) f = (i * ini) / cons;
        else {
            uint32_t v = i - cons, room = count - cons;
            if (room <= natural) x = (v * fin) / room;                     // short: squeeze it
            else if (v < attack + tail) x = (v * fin) / natural;           // as spoken
            else if (v >= room - attack) x = fin - 1u - ((room - 1u - v) * fin) / natural;   // as spoken, into the end
            else x = ((attack + tail) * fin) / natural;                    // held
            if (x >= fin) x = fin - 1u;
            f = ini + x;
        }
        if (f >= sy->frames) f = (uint32_t)sy->frames - 1u;
        t->frame[(at + i) & 255u] = (uint16_t)(sy->first + f);
        t->tone[(at + i) & 255u] = t->kit->contour[tone][(i * 16u) / count];
    }
}

/* ---- Poetry: ties between syllables, nested the way the bars are. The two bars, each bar's halves and each half's beats form a tree,
 * and at every level the second half answers the first: its last syllable rhymes with the first half's last, and its other syllables
 * echo whatever sounded at the same place before, by vowel across bars (which makes multisyllable rhymes), by onset or hiss within them.
 * Each tie is a roll per syllable, more likely the higher the poetry and the bigger the level. A tie the corpus's own followers can't
 * keep sends the search through the whole kit, the way a rapper bends a line to land the rhyme. Up to POETRY_STRICT a rhyme may be a
 * slant one (the vowel and the kind of close); from there it must be full (the vowel and every sound after it), and the syllable
 * before it takes the vowel of the syllable before its partner, for two-syllable rhymes, and a line end that a later one will answer
 * leans to a rime that has others to rhyme with, as a rapper ends a line on a word with rhymes to come. Internal rhymes, from POETRY_INTERNAL:
 * the syllable on a line's middle beat rhymes with the line before's end (the rhyme carries across the phrase), and a line end the scheme
 * leaves open rhymes with its own middle beat instead (a rhyme inside one line). A line is a half bar. */
enum { TIE_RHYME, TIE_VOWEL, TIE_ONSET, TIE_HISS, TIE_OPEN };
typedef struct { uint8_t what, need; uint16_t partner; } scat_tie;   // need: the quality that counts as kept, 2 or 3; | TIE_FRESH
#define TIE_FRESH 4u                    // (in need) a syllable said lately rhymes only as a slant rhyme here: chains vary instead of repeating
#define POETRY_STRICT 14u
#define POETRY_INTERNAL 8u
#define MAX_TIES 5u
#define OPEN_RHYMES 3u                          // a rime with at least this many other syllables is open to rhyme

// How many syllables of the kit have each rime: counted once per kit, the first time a phrase is made from it.
static uint8_t rime_count[SCAT_LANGUAGES][SCAT_RIMES_MAX];
static uint8_t rime_counted[SCAT_LANGUAGES];
static void count_rimes(uint32_t language, const scat_kit *k)
{
    uint32_t s;
    if (rime_counted[language]) return;
    for (s = 0; s < k->n; s++)
        if (k->syl[s].rime < SCAT_RIMES_MAX && rime_count[language][k->syl[s].rime] < 255u) rime_count[language][k->syl[s].rime]++;
    rime_counted[language] = 1;
}
static const uint8_t *rimes_now;                // the kit's counts, for tie_quality

// A weak syllable is one usually said without stress: in English kits its unstressed count beats its stressed one (tones 2 and 1); in
// Mandarin it's mostly in the neutral tone (de, le, me). Rhyming on those is cheap and doesn't sound like rhyme, so they rhyme only by vowel.
static uint32_t weak(const scat_kit *k, uint32_t s)
{
    uint32_t t = k->syl[s].tones, n0 = t & 15u, n1 = t >> 4 & 15u, n2 = t >> 8 & 15u, n3 = t >> 12 & 15u, n4 = t >> 16 & 15u, top;
    top = n0 > n1 ? n0 : n1;
    top = top > n2 ? top : n2;
    top = top > n3 ? top : n3;
    return (n1 > n0 && !n2 && !n3 && !n4) || (n4 && n4 >= top);
}

// How well s keeps a tie, 0 to 3. A rhyme: 3 full (the same rime), 2 slant (the same family), 1 only the vowel; the same syllable again
// is a repeat, not a rhyme, and scores 1. Anything else: 3 kept, 0 not. Capped at what the tie needs.
static uint32_t tie_quality(const scat_kit *k, const scat_tie *tie, uint32_t s)
{
    const scat_syl *a = &k->syl[s], *b = &k->syl[tie->partner];   // (TIE_OPEN has no partner: its own syllable stands in)
    uint32_t q;
    switch (tie->what) {
    case TIE_RHYME:
        q = s == tie->partner ? 1u : a->rime == b->rime ? 3u : a->family == b->family ? 2u : (a->family >> 3) == (b->family >> 3) ? 1u : 0u;
        if (q > 1u && (weak(k, s) || weak(k, tie->partner))) q = 1u;
        break;
    case TIE_VOWEL: q = (a->family >> 3) == (b->family >> 3) ? 3u : 0u; break;
    case TIE_ONSET: q = a->onset == b->onset ? 3u : 0u; break;
    case TIE_OPEN: q = a->rime < SCAT_RIMES_MAX && rimes_now[a->rime] > OPEN_RHYMES && !weak(k, s) ? 3u : 0u; break;
    default: q = !a->hiss == !b->hiss ? 3u : 0u; break;
    }
    if ((tie->need & TIE_FRESH) && q > 2u && is_recent(s)) q = 2u;
    return q < (tie->need & 3u) ? q : (tie->need & 3u);
}

// Two bits a tie, the first (biggest level) highest.
static uint32_t tie_score(const scat_kit *k, const scat_tie *ties, uint32_t n, uint32_t s)
{
    uint32_t i, score = 0;
    for (i = 0; i < n; i++) score |= tie_quality(k, &ties[i], s) << (2u * (MAX_TIES - 1u - i));
    return score;
}

// How much a syllable weighs by how common it is: its words' count (often, 0 .. 255) or else the voice's corpus order (the kit is in it),
// pulled toward the rare by RARITY: the commonness pull fades as it rises, and rare syllables gain up to five times at 20.
static volatile uint32_t rarity;
void scat_rarity(uint32_t r) { rarity = r > 20u ? 20u : r; }
static uint32_t common_weight(const scat_kit *k, const uint8_t *often, uint32_t s)
{
    uint32_t c = often ? often[s] : (((uint32_t)k->n - s) * 255u) / k->n, r = rarity;   // c: 0 rare .. 255 common
    uint32_t base = often ? 32u + c * (20u - r) / 20u : 64u + (c / 4u) * (20u - r) / 20u;
    return base * (64u + r * (255u - c) / 20u) / 64u;
}

static uint32_t scat_weight(const scat_kit *k, uint32_t s, uint32_t w, uint32_t scatty)
{
    return fresh(s, k->syl[s].flags & 1u ? w : (w * (20u - scatty)) / 20u);
}

static uint32_t pick_tied(const scat_kit *k, rng_t *r, uint32_t prev, uint32_t wild, uint32_t scatty, const scat_tie *ties, uint32_t n)
{
    uint32_t i, best = 0, total = 0, x, s, full = 0, roam, w;
    if (!n) return pick_next(k, r, prev, wild, scatty);
    for (i = 0; i < n; i++) full |= (uint32_t)(ties[i].need & 3u) << (2u * (MAX_TIES - 1u - i));
    roam = rng_below(r, 20) < wild || prev >= k->n;
    if (!roam) {
        // The corpus's own followers first, if one keeps every tie.
        uint32_t fw[SCAT_NEXT_K];
        for (i = 0; i < SCAT_NEXT_K; i++) {
            s = k->next[prev][i].syl;
            fw[i] = tie_score(k, ties, n, s) == full ? scat_weight(k, s, k->next[prev][i].weight, scatty) : 0u;
            total += fw[i];
        }
        if (total) {
            x = rng_below(r, total);
            for (i = 0; i < SCAT_NEXT_K; i++) {
                if (x < fw[i]) return k->next[prev][i].syl;
                x -= fw[i];
            }
        }
    }
    // Otherwise the whole kit: the best score there, common syllables first (the kit is in corpus order, or by a vocabulary's counts: what
    // the rapper says often weighs up to nine times what they never say), or any of them when roaming. SCATTY at full leaves out what
    // doesn't scat; below that it only weighs it down.
#define KIT_WEIGHT(s) scat_weight(k, (s), roam ? 64u : common_weight(k, often_now, (s)), scatty)
    for (s = 0; s < k->n; s++) {
        uint32_t sc = tie_score(k, ties, n, s);
        if (sc > best && KIT_WEIGHT(s)) best = sc;
    }
    if (!best) return pick_next(k, r, prev, wild, scatty);
    total = 0;
    for (s = 0; s < k->n; s++)
        if (tie_score(k, ties, n, s) == best) total += KIT_WEIGHT(s);
    x = rng_below(r, total);
    for (s = 0; s < k->n; s++) {
        if (tie_score(k, ties, n, s) != best) continue;
        w = KIT_WEIGHT(s);
        if (x < w) return s;
        x -= w;
    }
#undef KIT_WEIGHT
    return pick_next(k, r, prev, wild, scatty);
}

// Whether slot i is the last sounding one in its block of span steps.
static uint32_t ends(const uint8_t *at, const uint8_t *sound, uint32_t n, uint32_t i, uint32_t span)
{
    uint32_t j, end = (at[i] / span + 1u) * span;
    for (j = i + 1u; j < n && at[j] < end; j++)
        if (sound[j]) return 0;
    return 1;
}

// The last sounding slot before i that starts in [lo, hi), or -1.
static int32_t last_in(const uint8_t *at, const uint8_t *sound, uint32_t i, uint32_t lo, uint32_t hi)
{
    uint32_t j;
    for (j = i; j-- > 0;)
        if (sound[j] && at[j] < hi) return at[j] >= lo ? (int32_t)j : -1;
    return -1;
}

// The sounding slot before slot j that starts at or after lo, or -1.
static int32_t before(const uint8_t *at, const uint8_t *sound, int32_t j, uint32_t lo)
{
    while (--j >= 0 && at[j] >= lo)
        if (sound[j]) return j;
    return -1;
}

// Whether slot i is the last but one sounding slot in its block of span steps.
static uint32_t ends_but_one(const uint8_t *at, const uint8_t *sound, uint32_t n, uint32_t i, uint32_t span)
{
    uint32_t j, end = (at[i] / span + 1u) * span;
    for (j = i + 1u; j < n && at[j] < end; j++)
        if (sound[j]) return ends(at, sound, n, j, span);
    return 0;
}

enum { SCHEME_CHAIN, SCHEME_COUPLET, SCHEME_CROSS };

void scat_phrase(scat_take *t, uint32_t language, uint32_t seed, uint32_t bpm, uint32_t wild, uint32_t scatty, uint32_t poetry, uint32_t flow, uint32_t output_rate)
{
    const scat_kit *k = kit_for(language < SCAT_LANGUAGES ? language : 0);
    rng_t r;
    uint32_t step = 0, prev, i, n = 0, colour, scheme;
    uint32_t entry_us = (15000000u / bpm) / SCAT_PER_STEP;  // a sixteenth, shared out
    uint8_t at[SCAT_STEPS], len[SCAT_STEPS], sound[SCAT_STEPS], owner[SCAT_STEPS], tone[SCAT_STEPS];
    int8_t middle[SCAT_STEPS / 8u] = {-1, -1, -1, -1};   // each line's middle-beat syllable, once chosen
    uint16_t syl[SCAT_STEPS];
    uint32_t p = (poetry > 20u ? 20u : poetry) * 13u;      // 0..260, against 256
    rng_seed(&r, ((uint64_t)hash32(seed + 0x5CA7u) << 32) | hash32(seed * 977u + 1u));
    (void)output_rate;
    for (i = 0; i < SCAT_ENTRIES; i++) { t->frame[i] = SCAT_REST; t->tone[i] = 0; }
    for (i = 0; i < SCAT_STEPS; i++) { t->syl[i] = SCAT_REST; owner[i] = 0xFFu; }
    language = language < SCAT_LANGUAGES ? language : 0u;
    t->kit = KITS[language];
    count_rimes(language, k);
    rimes_now = rime_count[language];
    // The rhythm first, so every syllable knows where it stands.
    if (flow == SCAT_FLOW_RAP_ON || flow == SCAT_FLOW_KEYS || flow == SCAT_FLOW_SPLIT) {
        // A rap flow: each sixteenth starts a syllable or not, by the chance learned for what the last four did (scat_flow.h). A syllable
        // lasts until the next one starts, up to a quarter note; past that the rest is a breath.
        uint32_t occ = 0, ctx = 0;
        for (i = 0; i < SCAT_STEPS; i++) {
            uint32_t on = rng_below(&r, 255) < SCAT_FLOW_RAP[ctx];
            occ |= on << i;
            ctx = ((ctx << 1) | on) & 15u;
        }
        while (step < SCAT_STEPS) {
            uint32_t j = step + 1u, l;
            while (j < SCAT_STEPS && !(occ >> j & 1u)) j++;
            l = j - step;
            at[n] = (uint8_t)step;
            if (!(occ >> step & 1u)) { len[n] = (uint8_t)l; sound[n] = 0; n++; step = j; continue; }
            if (l > 4u) l = 4u;
            len[n] = (uint8_t)l;
            sound[n] = 1;
            for (i = 0; i < l; i++) owner[step + i] = (uint8_t)n;
            n++;
            if (step + l < j) { at[n] = (uint8_t)(step + l); len[n] = (uint8_t)(j - step - l); sound[n] = 0; n++; }
            step = j;
        }
    } else
    // Scat: mostly eighths, with sixteenths and held quarters, kept on the grid; a breath now and then, more often near the end of a bar.
    while (step < SCAT_STEPS) {
        uint32_t l, x = rng_below(&r, 100);
        if (step & 1u) l = 1;
        else if (x < 22) l = 1;
        else if (x < 72) l = 2;
        else if (x < 84 && !(step & 3u)) l = 4;
        else if (x < 90) l = 3;
        else l = 2;
        if (step + l > SCAT_STEPS) l = SCAT_STEPS - step;
        at[n] = (uint8_t)step;
        len[n] = (uint8_t)l;
        sound[n] = rng_below(&r, 100) >= (step % 16u >= 12u ? 22u : 7u);
        if (sound[n]) for (i = 0; i < l; i++) owner[step + i] = (uint8_t)n;
        step += l;
        n++;
    }
    // This phrase's colour for the smaller levels: half bars echo by onset or by vowel, beats by onset or by hiss.
    // And its rhyme scheme: couplets twice as often as chained or crossed rhymes.
    recent_clear();
    colour = rng_next(&r);
    scheme = (colour >> 3) & 3u;
    scheme = scheme == 3u ? SCHEME_COUPLET : scheme;
    prev = pick_any(k, &r, scatty);
    for (i = 0; i < n; i++) {
        scat_tie ties[MAX_TIES];
        uint32_t nt = 0, span, s, tn;
        int32_t rhyme_with = -1;
        if (!sound[i]) { prev = SCAT_REST; continue; }
        for (span = 16u; span >= 4u && nt < MAX_TIES; span >>= 1) {
            uint32_t block = at[i] / span, chance, what;
            int32_t partner = -1;
            if (!(block & 1u)) continue;                // the first half of its pair: nothing to answer yet
            uint32_t skipped = (span == 16u && scheme == SCHEME_COUPLET) || (span == 8u && scheme == SCHEME_CROSS);
            if (ends(at, sound, n, i, span)) {
                // The last syllable of the second half answers the last of the first, as the scheme allows: chained rhymes tie every
                // line end, couplets only half bar to half bar, crossed ones only bar to bar.
                if (skipped) continue;
                partner = last_in(at, sound, i, (block - 1u) * span, block * span);
                what = span >= 8u ? TIE_RHYME : (colour & 1u ? TIE_HISS : TIE_ONSET);
                chance = span == 16u ? p * 2u : span == 8u ? p : p / 3u;
            } else if (span >= 8u && !skipped && poetry >= POETRY_STRICT && ends_but_one(at, sound, n, i, span)) {
                // The syllable before a rhyme echoes the vowel of the one before its partner: two-syllable rhymes.
                int32_t end = last_in(at, sound, i, (block - 1u) * span, block * span);
                partner = end >= 0 ? before(at, sound, end, (block - 1u) * span) : -1;
                what = TIE_VOWEL;
                chance = (p - POETRY_STRICT * 13u) * 6u;
            } else if (span == 16u && scheme == SCHEME_CROSS && ends(at, sound, n, i, 8u)) {
                uint32_t h = (at[i] / 8u - 2u) * 8u;    // crossed: the first half bar of bar 2 rhymes with the first of bar 1
                partner = last_in(at, sound, i, h, h + 8u);
                what = TIE_RHYME;
                chance = p * 2u;
            } else {
                uint32_t q = at[i] - span;
                if (owner[q] != 0xFFu) partner = owner[q];
                what = span == 16u ? TIE_VOWEL : span == 8u ? (colour & 2u ? TIE_VOWEL : TIE_ONSET) : (colour & 4u ? TIE_HISS : TIE_ONSET);
                chance = span == 16u ? (p * 3u) / 4u : span == 8u ? p / 2u : p / 3u;
            }
            if (partner < 0 || rng_below(&r, 256) >= chance) continue;
            if (nt >= MAX_TIES - 1u) break;        // (the last place is kept for TIE_OPEN)
            ties[nt].what = (uint8_t)what;
            ties[nt].need = what == TIE_RHYME && poetry < POETRY_STRICT ? 2u : 3u;
            ties[nt].partner = syl[partner];
            if (what == TIE_RHYME && rhyme_with < 0) rhyme_with = partner;
            nt++;
        }
        // Internal rhymes. A line's middle beat: its first syllable starting on step 3, 4 or 5 of the half bar (around its second beat),
        // unless that's the line's last.
        if (poetry >= POETRY_INTERNAL && nt < MAX_TIES - 1u && rng_below(&r, 256) < (p - POETRY_INTERNAL * 13u) * 2u) {
            uint32_t line = at[i] / 8u, off = at[i] % 8u, has_rhyme = 0, j;
            for (j = 0; j < nt; j++) has_rhyme |= ties[j].what == TIE_RHYME;
            if (off >= 3u && off <= 5u && middle[line] < 0 && !ends(at, sound, n, i, 8u)) {
                int32_t prev_end = line ? last_in(at, sound, i, (line - 1u) * 8u, line * 8u) : -1;
                if (prev_end < 0 || has_rhyme) {            // nothing to answer here: lean to a strong syllable the line's end can rhyme with
                    ties[nt].what = TIE_OPEN; ties[nt].need = 3u; ties[nt].partner = 0; nt++;
                }
                if (prev_end >= 0 && !has_rhyme) {          // the rhyme carries across into this line's middle
                    ties[nt].what = TIE_RHYME; ties[nt].need = poetry < POETRY_STRICT ? 2u : 3u; ties[nt].partner = syl[prev_end];
                    if (rhyme_with < 0) rhyme_with = prev_end;
                    nt++;
                }
            } else if (ends(at, sound, n, i, 8u) && !has_rhyme && middle[line] >= 0) {   // an open line end rhymes inside its line
                ties[nt].what = TIE_RHYME; ties[nt].need = poetry < POETRY_STRICT ? 2u : 3u; ties[nt].partner = syl[(uint8_t)middle[line]];
                if (rhyme_with < 0) rhyme_with = middle[line];
                nt++;
            }
        }
        // A line end a later line will answer (the end of any half bar but the last) leans to a rime open to rhyme.
        if (poetry >= POETRY_STRICT && at[i] < 24u && ends(at, sound, n, i, 8u) && rng_below(&r, 256) < (p - POETRY_STRICT * 13u) * 6u) {
            ties[nt].what = TIE_OPEN;
            ties[nt].need = 3u;
            ties[nt].partner = 0;
            nt++;
        }
        s = pick_tied(k, &r, prev, wild, scatty, ties, nt);
        tn = pick_tone(k, &r, s);
        // A rhyme that lands takes its partner's tone too, if this syllable ever has it: tones in Mandarin, stress in English.
        if (rhyme_with >= 0 && k->syl[s].family == k->syl[syl[rhyme_with]].family && rng_below(&r, 256) < p &&
            ((k->syl[s].tones >> (4u * tone[rhyme_with])) & 15u))
            tn = tone[rhyme_with];
        syl[i] = (uint16_t)s;
        tone[i] = (uint8_t)tn;
        recent_push(s);
        if (at[i] % 8u >= 3u && at[i] % 8u <= 5u && middle[at[i] / 8u] < 0 && !ends(at, sound, n, i, 8u) && !weak(k, s)) middle[at[i] / 8u] = (int8_t)i;
        lay_syllable(t, at[i] * SCAT_PER_STEP, len[i] * SCAT_PER_STEP, s, tn, entry_us);
        if (!TONAL[language]) {
            // The voice's line melody (contour row 2, across a half bar) and a line's last syllable's bend (row 3), measured from the
            // voice by tools/scattune.py: Mandarin's rows are its tones, so only the other kits.
            uint32_t e, e0 = at[i] * SCAT_PER_STEP, cnt = len[i] * SCAT_PER_STEP, last = ends(at, sound, n, i, 8u);
            for (e = 0; e < cnt; e++) {
                uint32_t ent = (e0 + e) & 255u;
                int32_t v = t->tone[ent] + k->contour[2][((ent % 64u) * 16u) / 64u];
                if (last) v += k->contour[3][(e * 16u) / cnt];
                t->tone[ent] = (int8_t)(v > 120 ? 120 : v < -120 ? -120 : v);
            }
        }
        t->syl[at[i]] = (uint16_t)s;
        prev = s;
    }
}

/* ---- KEYS: each press chooses its syllable as it lands, in the audio interrupt (so one scan of the kit at most, no search over ties).
 * Rhymes come back by distance, as rappers' do (STUDY.md: rhymes recur at favoured gaps in sixteenths, whatever the bar): every press
 * measures how far it is from each anchor, and the rhyme timing says how due a rhyme is there. Due enough (by POETRY), it rhymes fully
 * with that anchor, stressed, in the words' own commonest syllables; and the next presses may carry on in the vowels that followed the
 * anchor (two- and three-syllable rhymes), as often as the timing's vowel pairs say. Otherwise the words flow on, by their followers. */
void scat_keys_config(uint32_t language, uint32_t seed, uint32_t wild, uint32_t scatty, uint32_t poetry)
{
    ks_config *c = &ks_cfgs[ks_cfg_at++ & 1u];   // (two, swapped: the interrupt never reads one half written)
    const scat_vocab *v;
    uint32_t st;
    language = language < SCAT_LANGUAGES ? language : 0u;
    v = vocab_of(language, vocab_sel);
    st = v ? v->style : LANG_STYLE[language];
    c->kit = KITS[language];
    c->next = v ? v->next : c->kit->next;
    c->often = v ? v->often : 0;
    c->style = &STYLES[st < N_STYLES ? st : 0u];
    c->wild = wild > 20u ? 20u : wild;
    c->scatty = scatty > 20u ? 20u : scatty;
    c->poetry = poetry > 20u ? 20u : poetry;
    c->tonal = TONAL[language];
    c->seed = seed;
    ks_cfg = c;
}

// STYLE: the point on the ring (0: the words' own), the LFO's depth and its rate in bars.
static volatile uint32_t sty_pos, sty_depth, sty_rate = 8u;
void scat_keys_style(uint32_t pos, uint32_t depth, uint32_t rate_bars) { sty_pos = pos; sty_depth = depth > 20u ? 20u : depth; sty_rate = rate_bars ? rate_bars : 1u; }
uint32_t scat_style_ring(void) { return RING_N; }
const char *scat_style_name(uint32_t pos, char *buf)
{
    uint32_t i, f, n = RING_N * 8u, a, b;
    const char *x, *y;
    char *p = buf;
    if (!pos || pos > n) return "WORDS";
    i = (pos - 1u) / 8u; f = (pos - 1u) % 8u;
    a = RING_FIRST + i; b = RING_FIRST + (i + 1u) % RING_N;
    if (!f) return STYLE_NAMES[a];
    for (x = STYLE_NAMES[a]; *x; ) *p++ = *x++;
    *p++ = '>';
    for (y = STYLE_NAMES[b]; *y; ) *p++ = *y++;
    *p++ = ' ';
    f = f * 100u / 8u;
    if (f >= 10u) *p++ = (char)('0' + f / 10u);
    *p++ = (char)('0' + f % 10u);
    *p++ = '%';
    *p = 0;
    return buf;
}

// The style now: the words' own (STYLE at WORDS), or the ring at STYLE's point plus the LFO (a triangle, rate bars a cycle, by the clock),
// blended between the two styles either side of it.
static void style_at(const ks_config *c, uint32_t now, scat_style *out)
{
    uint32_t n = RING_N * 2048u, bar = (tick_q8 * 32u) >> 8, i, j;
    int32_t pos, frac;
    const scat_style *a, *b;
    if (!sty_pos || sty_pos > RING_N * 8u || !bar) { *out = *c->style; return; }
    pos = (int32_t)(sty_pos - 1u) * 256;        // in 256ths of a step, eight steps a style
    if (sty_depth) {
        uint32_t period = bar * sty_rate, ph = (now % period) * 1024u / period;   // 0 .. 1023
        int32_t tri = ph < 512u ? (int32_t)ph * 2 - 512 : 1536 - (int32_t)ph * 2;   // -512 .. 512
        pos += tri * (int32_t)sty_depth * (int32_t)RING_N * 8 / 40 / 2;          // depth 20: half the ring either way
    }
    pos %= (int32_t)n;
    if (pos < 0) pos += (int32_t)n;
    i = (uint32_t)pos / 2048u; frac = (pos % 2048) / 8;   // 0 .. 255 of the way to the next
    a = &STYLES[RING_FIRST + i]; b = &STYLES[RING_FIRST + (i + 1u) % RING_N];
    for (j = 0; j < 6u; j++) out->lag[j] = (uint8_t)((a->lag[j] * (256 - frac) + b->lag[j] * frac) >> 8);
    out->pair = (uint8_t)((a->pair * (256 - frac) + b->pair * frac) >> 8);
    out->stack = (uint8_t)((a->stack * (256 - frac) + b->stack * frac) >> 8);
    out->cons = (uint8_t)((a->cons * (256 - frac) + b->cons * frac) >> 8);
    {                                           // the threads: the nearer style's patterns, strengths blended where they share one
        const scat_style *nb = frac < 128 ? a : b;
        for (j = 0; j < 2u; j++) {
            out->th_k[j] = nb->th_k[j]; out->th_n[j] = nb->th_n[j];
            out->th_str[j] = a->th_k[j] == b->th_k[j] && a->th_n[j] == b->th_n[j] ?
                             (uint8_t)((a->th_str[j] * (256 - frac) + b->th_str[j] * frac) >> 8) : nb->th_str[j];
        }
        out->th_more = (uint8_t)((a->th_more * (256 - frac) + b->th_more * frac) >> 8);
    }
}

// How due a rhyme is d sixteenths (Q8) after an anchor, 0..256: each favoured distance's lift over chance, absolute (a lift of about x2.3
// or more is always; x1.34 a quarter of the time), so a style that rhymes lightly rhymes lightly; tapering to nothing a sixteenth and
// a half either side. Avoided distances, and the stretches between, give nothing.
static const uint8_t KS_LAGS[6] = {8, 12, 16, 20, 24, 32};
static uint32_t due(const scat_style *st, uint32_t d_q8)
{
    uint32_t i, best = 0;
    for (i = 0; i < 6u; i++) {
        uint32_t c = (uint32_t)KS_LAGS[i] << 8, off = d_q8 > c ? d_q8 - c : c - d_q8, x, full;
        if (st->lag[i] <= 64u || off >= 384u) continue;
        full = ((uint32_t)st->lag[i] - 64u) * 3u;   // (x3: fitted so a bar's answers come back about as strongly as the rappers' do)
        x = (full > 256u ? 256u : full) * (384u - off) / 384u;
        if (x > best) best = x;
    }
    return best;
}

// The anchor most due now, and how due (0..256, scaled by POETRY).
static uint32_t most_due(const ks_config *c, const scat_style *st, uint32_t now, uint32_t *which)
{
    uint32_t i, best = 0, six = (tick_q8 * 2u) >> 8;
    *which = KS_ANCHORS;
    if (!six) return 0;
    for (i = 0; i < KS_ANCHORS; i++) {
        const ks_anchor *a = &ks_anchors[i];
        uint32_t d, p;
        if (a->syl == SCAT_REST || now - a->at > six * 36u) continue;
        if (a->answered && now - a->answered < six * 3u) continue;
        d = (now - a->at) * 256u / six;
        p = (due(st, d) * c->poetry / 20u) >> (a->gen > 2u ? (a->gen - 2u < 8u ? a->gen - 2u : 8u) : 0u);
        if (p > best) { best = p; *which = i; }
    }
    return best;
}

// For the screen: a rhyme due now or within the next sixteenth, so the player sees it coming (a hand needs a moment to answer).
uint32_t scat_keys_next(void)
{
    const ks_config *c = ks_cfg;
    uint32_t a, p, look, now = ks_clock, six = (tick_q8 * 2u) >> 8;
    if (!keys_mode) return SCAT_REST;
    if (c && take && c->kit == take->kit && six) {   // a thread with its sound found, hitting now or at the next sixteenth
        uint32_t i, q = step_at & (SCAT_STEPS - 1u), q1 = (q + 1u) & (SCAT_STEPS - 1u);
        scat_style st;
        style_at(c, now, &st);
        for (i = 0; i < 2u; i++)
            if (ks_thr[i].on && ks_thr[i].sound != SCAT_REST && st.th_str[i] &&
                (euclid_hit(q1, ks_thr[i].k, st.th_n[i], ks_thr[i].rot) || euclid_hit(q, ks_thr[i].k, st.th_n[i], ks_thr[i].rot)))
                return SCAT_KEYS_DUE | ks_thr[i].sound;
    }
    if (c && take && c->kit == take->kit)
        for (look = 0; look <= 4u; look++) {    // now, and a quarter, half, three quarters and a whole sixteenth ahead
            scat_style st;
            style_at(c, now + look * six / 4u, &st);
            p = most_due(c, &st, now + look * six / 4u, &a);
            if (p >= 128u && a < KS_ANCHORS) return SCAT_KEYS_DUE | ks_anchors[a].syl;
        }
    return ks_cur;
}


// Whether the Euclidean pattern of k hits over n steps hits at step q (rotated by rot).
static uint32_t euclid_hit(uint32_t q, uint32_t k, uint32_t n, uint32_t rot)
{
    if (!k || !n || k > n) return 0;
    return (((q + n - rot % n) % n) * k) % n < k;
}

// The thread with a hit at the sixteenth nearest now, or one sixteenth before it not yet taken (a rapper lands near the grid, not only on
// it), with its scene brought up to date: 0 or 1, or 2 for none. A hit is taken once.
static uint32_t thread_now(const scat_style *st, uint32_t now, rng_t *r)
{
    uint32_t six = (tick_q8 * 2u) >> 8, bar = six * 16u, q, i, abs16, late;
    if (!six) return 2u;
    q = ((step_at + ((step_q8 >> 8) < six / 2u ? 1u : 0u)) & (SCAT_STEPS - 1u));
    abs16 = (now + six / 2u) / six;             // a running count of sixteenths, to remember which hits were taken
    for (i = 0; i < 2u; i++) {
        uint32_t scene = (now + i * bar) / (2u * bar);
        if (ks_thr[i].scene != scene + 1u) {    // a new scene: a new sound to find; the second thread joins as often as the style says
            ks_thr[i].scene = scene + 1u;
            ks_thr[i].sound = SCAT_REST;
            ks_thr[i].on = i == 0u ? 1u : rng_below(r, 255u) < st->th_more;
            ks_thr[i].k = st->th_k[i];
            if (st->th_k[i] && st->th_k[i] + 1u < st->th_n[i] && rng_below(r, 2u)) ks_thr[i].k++;
            ks_thr[i].rot = st->th_n[i] && ks_thr[i].k ? (uint8_t)rng_below(r, st->th_n[i] / ks_thr[i].k) + (i ? 2u : 0u) : 0u;
        }
    }
    for (late = 0; late < 2u; late++)
        for (i = 0; i < 2u; i++) {
            uint32_t qq = (q + SCAT_STEPS - late) & (SCAT_STEPS - 1u), mark = abs16 - late + 1u;
            if (ks_thr[i].on && ks_thr[i].used != mark && euclid_hit(qq, ks_thr[i].k, st->th_n[i], ks_thr[i].rot)) {
                ks_thr[i].used = mark;
                return i;
            }
        }
    return 2u;
}

static void palette_add(const scat_kit *k, uint32_t s)
{
    uint32_t i, o = 0, c = 0;
    ks_pal[ks_pal_at++ % 6u] = (uint16_t)s;
    for (i = 0; i < 6u; i++) {
        uint32_t x = ks_pal[i];
        if (x >= k->n) continue;
        if (k->syl[x].onset) o |= 1u << (k->syl[x].onset & 31u);
        if (k->syl[x].family & 7u) c |= 1u << (k->syl[x].family & 7u);
    }
    ks_pal_onsets = o;
    ks_pal_codas = c;
}

static uint32_t ks_is_recent(uint32_t s)
{
    uint32_t i;
    for (i = 0; i < 6u; i++) if (ks_recent[i] == s) return 1;
    return 0;
}

// A syllable's weight among candidates: what the words say often (or, the voice's own, its corpus order), less for what doesn't scat as
// SCATTY rises, a third for what was just said.
static uint32_t ks_weight(const scat_kit *k, const uint8_t *often, uint32_t s, uint32_t scatty)
{
    uint32_t w = common_weight(k, often, s);
    if (ks_cons_now > 64u && ((ks_pal_onsets >> (k->syl[s].onset & 31u) & 1u && k->syl[s].onset) ||
                              (ks_pal_codas >> (k->syl[s].family & 7u) & 1u && (k->syl[s].family & 7u))))
        w = w * (64u + (ks_cons_now - 64u) * 4u) / 64u;   // the scene's consonants (CONS)
    if (!(k->syl[s].flags & 1u)) w = (w * (20u - scatty)) / 20u;
    return w && ks_is_recent(s) ? w / 3u + 1u : w;
}

// A syllable that rhymes with a: level 2 fully (the same rime) and stressed, 1 slant (the same family) and stressed, 0 by vowel only.
static uint32_t ks_rhymes(const scat_kit *k, uint32_t s, uint32_t a, uint32_t level)
{
    const scat_syl *x = &k->syl[s], *y = &k->syl[a];
    if (s == a) return 0;
    if (level == 0u) return (x->family >> 3) == (y->family >> 3);
    if (weak(k, s)) return 0;
    return level == 2u ? x->rime == y->rime : x->family == y->family;
}
static uint32_t ks_pick_rhyme(const scat_kit *k, const uint8_t *often, rng_t *r, uint32_t a, uint32_t level, uint32_t scatty)
{
    uint32_t s, total = 0, x;
    for (; ; level--) {
        for (s = 0; s < k->n; s++) if (ks_rhymes(k, s, a, level)) total += ks_weight(k, often, s, scatty);
        if (total || level != 2u) break;    // (no full rhyme for it: a slant one)
    }
    if (!total) return SCAT_REST;
    x = rng_below(r, total);
    for (s = 0; s < k->n; s++) {
        uint32_t w;
        if (!ks_rhymes(k, s, a, level)) continue;
        w = ks_weight(k, often, s, scatty);
        if (x < w) return s;
        x -= w;
    }
    return SCAT_REST;
}

// A stressed syllable with vowel key v (0 .. 5), as the words say it most: a new rhyme sound chosen from the keys.
static uint32_t ks_pick_vowel(const scat_kit *k, const uint8_t *often, rng_t *r, uint32_t v, uint32_t tonal, uint32_t scatty)
{
    uint32_t s, total = 0, x;
    for (s = 0; s < k->n; s++) if (has_vowel(k, s, v, tonal) && !weak(k, s)) total += ks_weight(k, often, s, scatty);
    if (!total) return SCAT_REST;
    x = rng_below(r, total);
    for (s = 0; s < k->n; s++) {
        uint32_t w;
        if (!has_vowel(k, s, v, tonal) || weak(k, s)) continue;
        w = ks_weight(k, often, s, scatty);
        if (x < w) return s;
        x -= w;
    }
    return SCAT_REST;
}

// The words flowing on: the words' followers of the last syllable (WILD: now and then any syllable).
// RARITY also steps outside the followers more often (a third of it adds to WILD), and picks there weigh toward the rare.
static uint32_t ks_pick_flow(const scat_kit *k, const ks_config *c, const scat_next (*next)[SCAT_NEXT_K], rng_t *r, uint32_t prev)
{
    uint32_t i, total = 0, x, w[SCAT_NEXT_K], tries, wild = c->wild + rarity / 3u, top;
    if (prev < k->n && rng_below(r, 20u) >= wild) {
        for (i = 0; i < SCAT_NEXT_K; i++) total += w[i] = next[prev][i].weight ? ks_weight(k, 0, next[prev][i].syl, c->scatty) * next[prev][i].weight / 64u + 1u : 0u;
        x = rng_below(r, total);
        for (i = 0; i < SCAT_NEXT_K; i++) {
            if (x < w[i]) return next[prev][i].syl;
            x -= w[i];
        }
    }
    top = common_weight(k, 0, 0u) > common_weight(k, 0, k->n - 1u) ? common_weight(k, 0, 0u) : common_weight(k, 0, k->n - 1u);
    for (tries = 0; tries < 12u; tries++) {
        uint32_t s = rng_below(r, k->n);
        if (!(k->syl[s].flags & 1u) && rng_below(r, 20u) < c->scatty) continue;
        if (ks_is_recent(s) && tries < 2u) continue;
        if (rarity && tries < 8u && rng_below(r, top) >= common_weight(k, 0, s)) continue;   // (by rarity, as the rest)
        return s;
    }
    return rng_below(r, k->n);
}

static void ks_anchor_add(uint32_t s, uint32_t at, uint32_t open, uint32_t gen)
{
    ks_anchor *a = &ks_anchors[ks_anchor_next++ % KS_ANCHORS];
    a->gen = (uint8_t)(gen < 255u ? gen : 255u);
    a->answered = 0;
    a->syl = (uint16_t)s;
    a->at = at;
    a->line = ks_line;
    a->follow[0] = a->follow[1] = SCAT_REST;
    a->open = (uint8_t)open;
}

static void keys_press(uint32_t from_run)
{
    static const ks_config fallback = {0, 0, 0, &STYLES[0], 3u, 8u, 14u, 0u, 1u};
    const scat_kit *k = take->kit;
    const ks_config *c = ks_cfg && ks_cfg->kit == k ? ks_cfg : &fallback;   // (a voice change still on its way: the voice's own words)
    const scat_next (*next)[SCAT_NEXT_K] = c == &fallback ? k->next : c->next;
    uint32_t v, held = 0, gap = (tick_q8 * 4u) >> 8, s = SCAT_REST, how = SCAT_HOW_FLOW, i, now = ks_clock, gen = 0, stacked = 0, th, thread_new = 0;
    int32_t tn;
    rng_t r;
    scat_style st;                              // the rhyme timing now: the words', or STYLE's blend and LFO
    uint32_t restacked = 0;
    style_at(c, now, &st);
    ks_cons_now = st.cons;
    r.s = ks_rng;
    for (v = 0; v < SCAT_VOICES; v++) held += voice[v].on && voice[v].target && !voice[v].up && !voice[v].run;
    if (from_run || runners_cold()) {                // the run breathes by itself: a rest of more than two sixteenths since it last sang out
        held = ks_state == KS_HOLD;
        gap = (tick_q8 * 5u) >> 8;
    }
    if (ks_count && (ks_breath || (!held && now - ks_up_at >= gap))) {   // half a beat with no key down, the run's breath, or BREATH: a new line
        if (ks_strong < k->n && ks_strong_how != SCAT_HOW_RHYME)   // its last stressed syllable can be answered (a rhyme already is)
            ks_anchor_add(ks_strong, ks_strong_at, 2u, 0u);
        ks_strong = SCAT_REST;
        ks_last_len = ks_count;
        ks_count = 0;
        ks_line++;
        run_line_min = rng_below(&r, 2u) ? 6u : 14u;   // the run's next line: one bar or two
        ks_chain[0] = ks_chain[1] = SCAT_REST;
    }
    ks_breath = 0;
    if (ks_repeat && ks_cur != SCAT_REST && ks_cur < k->n) {
        s = ks_cur;
        how = SCAT_HOW_REPEAT;
        tn = ks_tone;
    } else {
        uint32_t a, p;
        if (ks_scat || (ks_rap < 20u && rng_below(&r, 20u) >= ks_rap)) {   // SCAT held, or SCAT/RAP's share of scat: open syllables, no words, no rhymes
            ks_config sc = *c;
            sc.wild = 20u;
            sc.scatty = 20u;
            s = ks_pick_flow(k, &sc, next, &r, ks_cur);
        } else if (ks_vowel_next < SCAT_ROLES || (ks_vowel_held < SCAT_ROLES && ks_stack == SCAT_REST)) {
            uint32_t vk = ks_vowel_next < SCAT_ROLES ? ks_vowel_next : ks_vowel_held;   // a vowel key: a new rhyme sound starts here,
            ks_vowel_next = SCAT_ROLES;                                                // and the old ones are dropped
            for (i = 0; i < KS_ANCHORS; i++) ks_anchors[i].syl = SCAT_REST;
            ks_chain[0] = ks_chain[1] = SCAT_REST;
            s = ks_pick_vowel(k, c->often, &r, vk - SCAT_ROLE_AH, c->tonal, c->scatty);
            if (s != SCAT_REST) {
                how = SCAT_HOW_RHYME;
                if (ks_vowel_held == vk) ks_stack = s;
                ks_thr[0].sound = (uint16_t)s;  // (and the first thread takes it up)
            }
        } else if (ks_vowel_held < SCAT_ROLES && ks_stack < k->n) {
            // A vowel held: every syllable on that vowel, the endings free ("droid noise void boys"), kept varied by freshness.
            s = ks_pick_vowel(k, c->often, &r, ks_vowel_held - SCAT_ROLE_AH, c->tonal, c->scatty);
            if (s != SCAT_REST) { how = SCAT_HOW_RHYME; stacked = 1; }
        } else if (ks_land) {                   // LAND IT: rhyme with the anchor most due now, or failing that the latest
            ks_land = 0;
            p = most_due(c, &st, now, &a);
            if (!p) {
                uint32_t latest = 0;
                for (i = 0, a = KS_ANCHORS; i < KS_ANCHORS; i++)
                    if (ks_anchors[i].syl != SCAT_REST && (a == KS_ANCHORS || ks_anchors[i].at - latest < 0x80000000u)) { a = i; latest = ks_anchors[i].at; }
            }
            if (a < KS_ANCHORS) {
                s = ks_pick_rhyme(k, c->often, &r, ks_anchors[a].syl, 2u, c->scatty);
                if (s != SCAT_REST) {
                    how = SCAT_HOW_RHYME;
                    gen = ks_anchors[a].gen + 1u;
                    ks_anchors[a].answered = now | 1u;
                }
            }
        } else if (ks_how == SCAT_HOW_RHYME && ks_restack < 2u && ks_cur < k->n && st.stack > 64u &&
                   now - ks_cur_at >= ((tick_q8 * 3u) >> 8) &&   // (the next stressed syllable, not the next sixteenth)
                   rng_below(&r, 256u) < ((uint32_t)st.stack - 64u) * 2u * c->poetry / 20u) {
            s = ks_pick_rhyme(k, c->often, &r, ks_cur, 2u, c->scatty);   // stacking: the same rhyme again, right after (two at most)
            if (s != SCAT_REST) { how = SCAT_HOW_RHYME; stacked = 1; restacked = 1; }
        } else if ((th = thread_now(&st, now, &r)) < 2u && rng_below(&r, 255u) < st.th_str[th] * c->poetry / 20u) {
            if (ks_thr[th].sound < k->n) {      // a thread's hit: rhyme with its sound
                s = ks_pick_rhyme(k, c->often, &r, ks_thr[th].sound, 2u, c->scatty);
                if (s != SCAT_REST) { how = SCAT_HOW_RHYME; stacked = 1; }
            } else thread_new = th + 1u;        // its first hit this scene: whatever's sung (if stressed) becomes its sound
        } else if (ks_chain[0] != SCAT_REST && ks_chain[0] < k->n &&
            rng_below(&r, 256u) < (st.pair > 64u ? ((uint32_t)st.pair - 64u) * 3u : 0u) * c->poetry / 20u) {
            s = ks_pick_rhyme(k, c->often, &r, ks_chain[0], 0u, c->scatty);   // the vowel that followed the partner
            how = SCAT_HOW_VOWEL;
            ks_chain[0] = ks_chain[1];
            ks_chain[1] = SCAT_REST;
        } else {
            ks_chain[0] = ks_chain[1] = SCAT_REST;
            p = most_due(c, &st, now, &a);
            if (p && a < KS_ANCHORS && rng_below(&r, 256u) < p) {
                s = ks_pick_rhyme(k, c->often, &r, ks_anchors[a].syl, 2u, c->scatty);
                if (s != SCAT_REST) {
                    how = SCAT_HOW_RHYME;
                    gen = ks_anchors[a].gen + 1u;
                    ks_anchors[a].answered = now | 1u;
                    ks_chain[0] = ks_anchors[a].follow[0];
                    ks_chain[1] = ks_anchors[a].follow[1];
                }
            }
        }
        if (s == SCAT_REST) { s = ks_pick_flow(k, c, next, &r, ks_cur); how = SCAT_HOW_FLOW; }
        tn = k->contour[pick_tone(k, &r, s)][8];
        if (!c->tonal) {                        // the voice's line melody by where the press falls in a line of the last one's length,
            uint32_t len = ks_last_len >= 2u ? ks_last_len : 8u;   // and a rhyme takes the bend of a line's end
            tn += k->contour[2][(ks_count < len ? ks_count : len - 1u) * 16u / len];
            if (how == SCAT_HOW_RHYME) tn += k->contour[3][8];
        }
        tn = tn > 120 ? 120 : tn < -120 ? -120 : tn;
    }
    for (i = 0; i < KS_ANCHORS; i++) {          // the syllables after an anchor, in its line, for vowel chains later
        ks_anchor *an = &ks_anchors[i];
        if (an->syl != SCAT_REST && an->line == ks_line && an->open < 2u) an->follow[an->open++] = (uint16_t)s;
    }
    if (how == SCAT_HOW_RHYME && !stacked) ks_anchor_add(s, now, 0u, gen);   // a rhyme can be answered in turn (a stack has one anchor)
    if (how == SCAT_HOW_RHYME && s < k->n && vowel_of(k, s, c->tonal) < SCAT_ROLES) ks_vowel_now = vowel_of(k, s, c->tonal);
    ks_rng = r.s;
    ks_restack = restacked ? ks_restack + 1u : 0u;
    if (thread_new && s < k->n && !weak(k, s)) ks_thr[thread_new - 1u].sound = (uint16_t)s;
    if (s < k->n && !weak(k, s) && how != SCAT_HOW_REPEAT) palette_add(k, s);
    if (s < k->n) {
        const scat_syl *y = &k->syl[s];
        uint32_t vf = (uint32_t)y->frames - y->ini;
        if (how != SCAT_HOW_REPEAT) { ks_cur = s; ks_cur_at = now; ks_recent[ks_recent_at++ % 6u] = (uint16_t)s; }
        if (how != SCAT_HOW_REPEAT && !weak(k, s)) { ks_strong = s; ks_strong_at = now; ks_strong_how = how; }
        ks_how = how;
        ks_count++;
        ks_total++;
        ks_first = y->first;
        ks_frames = y->frames;
        ks_hold = (uint32_t)(y->ini + (vf > 1u ? vf / 2u : 0u)) << 24;    // the middle of the vowel
        ks_pos = 0;
        ks_tone = tn;
        ks_state = KS_HOLD;
    }
}

// SPLIT: the run, at each sixteenth while a run key is down (from scat_keys_block, before the block the sixteenth falls in). A held tap key holds its own
// syllable and the run waits. Otherwise the learned rap flow says whether a syllable starts here; a line that has run its bar or two rests
// through the bar's last three sixteenths, so lines end just before the bar line and their rhymes fall bar to bar; and a rest sings the
// syllable out.
static void run_step(uint32_t step, uint32_t lead)
{
    uint32_t v, taps = 0, onset, in_bar = step & 15u, half = step >> 8;
    rng_t r;
    for (v = 0; v < SCAT_VOICES; v++) taps += voice[v].on && voice[v].target && !voice[v].up && !voice[v].run;
    if (run_skip || taps) { run_skip = 0; run_ctx = (run_ctx << 1 | 1u) & 15u; return; }
    r.s = ks_rng;
    if (run_rest) { run_rest--; onset = 0; }   // BREATH asked for a rest
    else if (in_bar >= 13u && ks_count >= run_line_min) onset = 0;
    else {                                      // the rap flow's chance, blended toward scat's eighths by SCAT/RAP
        uint32_t p = SCAT_FLOW_RAP[run_ctx & 15u];
        if (ks_rap < 20u) p = (p * ks_rap + (half ? 0u : (in_bar & 1u) ? 8u : 217u) * (20u - ks_rap)) / 20u;
        onset = rng_below(&r, 255u) < p;
    }
    ks_rng = r.s;
    run_ctx = (run_ctx << 1 | onset) & 15u;
    if (onset && (ks_lay || (ks_rap < 20u && (in_bar & 3u) == 2u && !half))) {
        // LAY BACK: three eighths of a sixteenth late; and toward scat, the off-eighths swing, up to a third of a sixteenth late
        uint32_t six = (tick_q8 * 2u) >> 8, late = ks_lay ? six * 3u / 8u : 0u;
        if (ks_rap < 20u && (in_bar & 3u) == 2u && !half) late += six * (20u - ks_rap) / 60u;
        run_pending = 1;
        run_pending_at = ks_clock + lead + late;
    } else if (onset) keys_press(1);
    else if (ks_state == KS_HOLD) {
        ks_state = KS_RELEASE;
        ks_up_at = ks_clock;
        if (in_bar == 13u && !half) beat_fill = 1;
    }
}

/* ---- the chop: Audiothurgist's Classic grammar, in Q24. SCAT_CHOP holds what chop.h works out in floats from its knob, once per
 * knob step, and SCAT_ACTIVITY its burst shape by distance. The draws are the same ones, in the same order. */
#define Q24_MUL(a, b) ((uint32_t)(((uint64_t)(a) * (b)) >> 24))
#define Q24_ONE (1u << 24)

void scat_chop(scat_take *t, uint32_t chop, uint32_t arrangement)
{
    const scat_chop_row *c = &SCAT_CHOP[chop > 32u ? 32u : chop];
    rng_t cr, fr;
    uint8_t centers[8];
    uint32_t n_cent = 0, pos = 0, i, n = SCAT_STEPS, clustered = c->cluster != 0;
    int32_t prev = 0;
    rng_seed(&cr, hash32(0xB4EA0000u + arrangement));
    rng_seed(&fr, hash32(0xF111u + 977u * arrangement));
    for (i = 0; i < SCAT_STEPS; i++) { t->src[i] = SCAT_CHOP_INTERIOR; t->len[i] = 0; t->rev[i] = 0; t->rat[i] = 0; }
    if (clustered) {
        uint32_t b0;
        for (b0 = 0; b0 < n; b0 += 16u) {
            uint32_t nc = 1u + (rng_u24(&cr) < (Q24_ONE >> 1) ? 1u : 0u), j;
            for (j = 0; j < nc && n_cent < 8u; j++)
                centers[n_cent++] = (uint8_t)(b0 + ((uint64_t)rng_u24(&cr) * 16u >> 24));
        }
    }
    while (pos < n) {
        uint32_t a = Q24_ONE, sub = c->sub, cl = c->max_cell, align, away = 0, var, rep;
        int32_t s;
        if (clustered) {
            uint32_t j, best = 99;
            for (j = 0; j < n_cent; j++) {
                uint32_t d = pos > centers[j] ? pos - centers[j] : centers[j] - pos;
                if (n - d < d) d = n - d;
                if (d < best) best = d;
            }
            a = SCAT_ACTIVITY[best >= SCAT_ACTIVITY_N ? SCAT_ACTIVITY_N - 1u : best];
            sub = Q24_MUL(sub, (Q24_ONE / 5u) + Q24_MUL(a, (Q24_ONE / 5u) * 4u));
        }
        while (cl > 1u && rng_u24(&cr) < sub) cl >>= 1;
        align = pos == 0 ? c->max_cell : (pos & (0u - pos));
        if (align > c->max_cell) align = c->max_cell;
        if (cl > align) cl = align;
        if (pos + cl > n) cl = n - pos;
        if (clustered) away = Q24_MUL(c->cluster, Q24_ONE - a);
        if (away && rng_u24(&fr) < Q24_MUL(away, (Q24_ONE / 20u) * 17u)) {
            if (rng_u24(&fr) < (Q24_ONE / 20u) * 9u) {
                s = (int32_t)(((uint64_t)rng_u24(&fr) * n) >> 24);
                t->src[pos] = (int8_t)s;
                t->len[pos] = 1;
                t->rev[pos] = rng_u24(&fr) < Q24_ONE / 10u;
                prev = s;
                pos += 1u;
                continue;
            }
            t->src[pos] = SCAT_CHOP_REST;
            t->len[pos] = (int8_t)cl;
            pos += cl;
            continue;
        }
        rep = c->rep_share + (clustered ? Q24_MUL(Q24_MUL(c->cluster, a), Q24_ONE - c->rep_share) / 2u : 0u);
        var = Q24_ONE - c->place;
        if (rng_u24(&fr) >= var) s = (int32_t)pos;
        else if (rng_u24(&fr) < rep) s = prev;
        else {
            uint32_t tries;
            s = (int32_t)pos;
            (void)rng_u24(&fr);
            for (tries = 0; tries < 8u; tries++) {
                uint32_t cand = (uint32_t)(((uint64_t)rng_u24(&fr) * n) >> 24) / cl * cl;
                if (cand + cl > n || cand == pos) continue;
                s = (int32_t)cand;
                break;
            }
        }
        t->src[pos] = (int8_t)s;
        t->len[pos] = (int8_t)cl;
        t->rev[pos] = rng_u24(&fr) < c->rev;
        t->rat[pos] = clustered && a > (Q24_ONE >> 1) && cl == 1u && rng_u24(&fr) < (Q24_ONE >> 1);
        prev = s;
        pos += cl;
    }
}
