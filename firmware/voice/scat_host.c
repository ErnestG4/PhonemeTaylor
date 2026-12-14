// SPDX-License-Identifier: AGPL-3.0-or-later
// Runs the scat machine on a computer, in blocks as the firmware would, and writes raw 16-bit samples at 44.1 kHz.
//   scat_host OUT.raw NOTES BARS BPM CHOP ARRANGEMENT SEED WILD SCATTY GATE TONE TRACT GRIT [NEW_TAKE_BARS [LANGUAGE [POETRY [FLOW [BEAT PATTERN]]]]]
//   scat_host keys OUT.raw LANGUAGE SEED POETRY PRESSES HOLD_MS GAP_MS [TONE]   KEYS mode: PRESSES "48;50;52" or chords "48,55;50"
//   scat_host steps LANGUAGE SEED POETRY [FLOW]                prints the steps where the phrase's syllables start
//   scat_host phrase LANGUAGE SEED POETRY [WILD SCATTY [FLOW]]     prints the phrase bar by bar: syllable(vowel group.family.rime/onset, s if it hisses)
// PT_STYLE=POS[,DEPTH[,RATE]] sets STYLE (KEYS: the ring point, the LFO's depth and rate in bars). PT_VOCAB=N in the environment: build with the voice's N-th vocabulary (0, the default: its own words). PT_INDEX=1: phrase prints
// each syllable's number in the kit instead of its name.
// LANGUAGE: 0 Mandarin, 1 English. BEAT: 0..20, the mouth beat's level (0: off); PATTERN 0..3. POETRY: 0..20. FLOW: 0 scat, 1 rap (also the optional last argument of steps and phrase).
// NOTES: comma separated. GATE: 38..255. TONE: 0..256. TRACT: eighths of a semitone.
// With no OUT: checks the chop against stdin, one "chop arrangement" per line, printing each pattern.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scat.h"

#define BLOCK 256
static scat_take a, b;

int main(int argc, char **argv)
{
    if (getenv("PT_VOCAB")) scat_use_vocab((uint32_t)atoi(getenv("PT_VOCAB")));
    if (getenv("PT_STYLE")) {                   // PT_STYLE=POS[,DEPTH[,RATE_BARS]]: STYLE's ring point and LFO (scat.h)
        unsigned pos = 0, depth = 0, rate = 8;
        sscanf(getenv("PT_STYLE"), "%u,%u,%u", &pos, &depth, &rate);
        scat_keys_style(pos, depth, rate);
    }
    if (getenv("PT_RARITY")) scat_rarity((uint32_t)atoi(getenv("PT_RARITY")));   // PT_RARITY=0..20
    if (getenv("PT_RAP")) scat_keys_rap((uint32_t)atoi(getenv("PT_RAP")));        // PT_RAP=0..20 (SCAT/RAP)
    if (argc == 2 && !strcmp(argv[1], "patterns")) {
        int c, s;
        while (scanf("%d %d", &c, &s) == 2) {
            scat_chop(&a, (uint32_t)c, (uint32_t)s);
            for (unsigned i = 0; i < SCAT_STEPS; i++) printf("%d,%d,%d,%d ", a.src[i], a.len[i], a.rev[i], a.rat[i]);
            printf("\n");
        }
        return 0;
    }
    if (argc >= 9 && !strcmp(argv[1], "keys")) {
        // keys OUT.raw LANGUAGE SEED POETRY NOTES HOLD_MS GAP_MS [TONE]: KEYS mode, each press (a note list, or several separated by ';',
        // one per press) held HOLD_MS, then GAP_MS of nothing ("45/600" gives that press its own gap). Prints each syllable sung as it's
        // chosen: ~ a rhyme, ^ a vowel carried on from one, = a repeat; | marks the long gaps. With PT_TIMES=1, each press's start (ms).
        FILE *f = fopen(argv[2], "wb");
        uint32_t lang = (uint32_t)atoi(argv[3]), hold = (uint32_t)atoi(argv[7]), gap = (uint32_t)atoi(argv[8]);
        uint32_t tone = argc > 9 ? (uint32_t)atoi(argv[9]) : 180u;
        char *presses = strdup(argv[6]), *save = 0, *press;
        int peak = 0;
        scat_init(44100);
        scat_tempo(92);
        scat_shape(255, tone, 0, 0);
        scat_phrase(&a, lang, (uint32_t)atoi(argv[4]), 92, 3, 8, (uint32_t)atoi(argv[5]), SCAT_FLOW_KEYS, 44100);
        scat_chop(&a, 0, 0);
        scat_use(&a);
        scat_restart();
        scat_keys(1);
        if (getenv("PT_SPLIT")) scat_keys_split((uint32_t)atoi(getenv("PT_SPLIT")));   // SPLIT: notes below this one run
        if (getenv("PT_BEAT")) { scat_beat_kit(lang); scat_beat(1, (uint32_t)atoi(getenv("PT_BEAT")) * 1638u, 0); }
        scat_keys_config(lang, (uint32_t)atoi(argv[4]) * 7u + 1u, 3, 8, (uint32_t)atoi(argv[5]));
        scat_keys_reset();
        long t_ms = 0, frames_done = 0;
        uint32_t sung_n = 0;
        for (press = strtok_r(presses, ";", &save); press; press = strtok_r(0, ";", &save)) {
            int notes[8], nn = 0;
            uint32_t this_gap = gap;
            char *q = strdup(press), *sv = 0, *tok, *slash = strchr(q, '/');
            if (slash) { *slash = 0; this_gap = (uint32_t)atoi(slash + 1); }
            for (tok = strtok_r(q, ",", &sv); tok && nn < 8; tok = strtok_r(0, ",", &sv)) notes[nn++] = atoi(tok);
            for (int i = 0; i < nn; i++) scat_on((uint32_t)notes[i], 0, 20000);
            {
                uint32_t how, sy = scat_keys_sung(&how, &sung_n);
                if (getenv("PT_TIMES")) fprintf(stderr, "@%ld ", t_ms);
                if (sy == SCAT_REST) fprintf(stderr, "?");
                else if (getenv("PT_INDEX")) fprintf(stderr, "%s#%u(%u.%u)", how == SCAT_HOW_RHYME ? "~" : how == SCAT_HOW_VOWEL ? "^" : how == SCAT_HOW_REPEAT ? "=" : "",
                             sy, a.kit->syl[sy].rime, a.kit->syl[sy].family);
                else fprintf(stderr, "%s%s(%u.%u)", how == SCAT_HOW_RHYME ? "~" : how == SCAT_HOW_VOWEL ? "^" : how == SCAT_HOW_REPEAT ? "=" : "",
                             scat_syllable_name(&a, sy), a.kit->syl[sy].rime, a.kit->syl[sy].family);
                fprintf(stderr, "%s", slash ? " | " : " ");
            }
            t_ms += hold + this_gap;
            for (int phase = 0; phase < 2; phase++) {
                long frames = (long)(44100.0 * (phase ? this_gap : hold) / 1000.0);
                if (phase) for (int i = 0; i < nn; i++) scat_off((uint32_t)notes[i]);
                for (long done = 0; done < frames; done += BLOCK) {
                    static int32_t out[BLOCK];
                    int16_t o[BLOCK];
                    memset(out, 0, sizeof out);
                    scat_keys_block(BLOCK); scat_render(out, BLOCK);
                    frames_done += BLOCK;
                    {                           // the run's syllables, as they come: @bar.sixteenth
                        uint32_t how, n, sy = scat_keys_sung(&how, &n);
                        if (n != sung_n && sy != SCAT_REST) {
                            uint32_t st = scat_step();
                            fprintf(stderr, "@%u.%02u %s%s(%u.%u) ", (unsigned)(frames_done / (44100L * 60 * 4 / 92) ), st % 16u,
                                    how == SCAT_HOW_RHYME ? "~" : how == SCAT_HOW_VOWEL ? "^" : how == SCAT_HOW_REPEAT ? "=" : "",
                                    getenv("PT_INDEX") ? "" : scat_syllable_name(&a, sy), a.kit->syl[sy].rime, a.kit->syl[sy].family);
                            if (getenv("PT_INDEX")) fprintf(stderr, "#%u ", sy);
                        }
                        sung_n = n;
                    }
                    for (int i = 0; i < BLOCK; i++) { int32_t x = out[i]; x = x > 32767 ? 32767 : x < -32767 ? -32767 : x; if (abs(x) > peak) peak = abs(x); o[i] = (int16_t)x; }
                    fwrite(o, 2, BLOCK, f);
                }
            }
            free(q);
        }
        fprintf(stderr, "\npeak %d\n", peak);
        fclose(f);
        free(presses);
        return 0;
    }
    if (argc >= 5 && !strcmp(argv[1], "steps")) {    // steps LANGUAGE SEED POETRY: the steps where syllables start, for checking analysis
        scat_phrase(&a, (uint32_t)atoi(argv[2]), (uint32_t)atoi(argv[3]), 100, 3, 8, (uint32_t)atoi(argv[4]), argc > 5 ? (uint32_t)atoi(argv[5]) : 0u, 44100);
        for (unsigned i = 0; i < SCAT_STEPS; i++) if (a.syl[i] != SCAT_REST) printf("%u ", i);
        printf("\n");
        return 0;
    }
    if (argc >= 5 && !strcmp(argv[1], "phrase")) {
        uint32_t lang = (uint32_t)atoi(argv[2]), seed = (uint32_t)atoi(argv[3]), poetry = (uint32_t)atoi(argv[4]);
        uint32_t wild = argc > 5 ? (uint32_t)atoi(argv[5]) : 3u, scatty = argc > 6 ? (uint32_t)atoi(argv[6]) : 8u, flow = argc > 7 ? (uint32_t)atoi(argv[7]) : 0u;
        scat_phrase(&a, lang, seed, 100, wild, scatty, poetry, flow, 44100);
        for (unsigned i = 0; i < SCAT_STEPS; i++) {
            if (i % 8u == 0) printf(i % 16u ? "  | " : i ? "\n" : "");
            if (a.syl[i] == SCAT_REST) { printf(a.frame[i * SCAT_PER_STEP] == SCAT_REST ? " ." : ""); continue; }
            const scat_syl *y = &a.kit->syl[a.syl[i]];
            if (getenv("PT_INDEX")) printf(" %u(%u.%u.%u/%u%s)", a.syl[i], y->family >> 3, y->family & 7u, y->rime, y->onset, y->hiss ? "s" : "");   // (the kit's number, not the name)
            else printf(" %s(%u.%u.%u/%u%s)", scat_syllable_name(&a, a.syl[i]), y->family >> 3, y->family & 7u, y->rime, y->onset, y->hiss ? "s" : "");
        }
        printf("\n");
        return 0;
    }
    if (argc < 14) return 2;
    FILE *f = fopen(argv[1], "wb");
    int bars = atoi(argv[3]), bpm = atoi(argv[4]), chop = atoi(argv[5]), arr = atoi(argv[6]), seed = atoi(argv[7]), wild = atoi(argv[8]), scatty = atoi(argv[9]);
    int new_every = argc > 14 ? atoi(argv[14]) : 0, lang = argc > 15 ? atoi(argv[15]) : 0, poetry = argc > 16 ? atoi(argv[16]) : 0, flow = argc > 17 ? atoi(argv[17]) : 0;
    int beat = argc > 18 ? atoi(argv[18]) : 0, pattern = argc > 19 ? atoi(argv[19]) : 0;
    scat_init(44100);
    scat_tempo((uint32_t)bpm);
    scat_shape((uint32_t)atoi(argv[10]), (uint32_t)atoi(argv[11]), atoi(argv[12]), (uint32_t)atoi(argv[13]));
    scat_phrase(&a, (uint32_t)lang, (uint32_t)seed, (uint32_t)bpm, (uint32_t)wild, (uint32_t)scatty, (uint32_t)poetry, (uint32_t)flow, 44100);
    scat_chop(&a, (uint32_t)chop, (uint32_t)arr);
    scat_use(&a);
    scat_beat_kit((uint32_t)lang);
    scat_beat(beat > 0, (uint32_t)beat * 1638u, (uint32_t)pattern);
    scat_restart();
    { char *s = strdup(argv[2]), *p = strtok(s, ","); while (p) { scat_on((uint32_t)atoi(p), 0, 20000); p = strtok(0, ","); } free(s); }
    for (unsigned i = 0; i < SCAT_STEPS; i++)
        if (a.syl[i] != SCAT_REST) fprintf(stderr, "%s ", scat_syllable_name(&a, a.syl[i]));
    fprintf(stderr, "\n");
    long frames = (long)(44100.0 * 60.0 * 4.0 * bars / bpm), done = 0, next_take = new_every ? (long)(44100.0 * 60.0 * 4.0 * new_every / bpm) : -1;
    int which = 0, peak = 0;
    while (done < frames) {
        static int32_t out[BLOCK];
        int16_t s[BLOCK];
        memset(out, 0, sizeof out);
        scat_keys_block(BLOCK); scat_render(out, BLOCK);
        for (int i = 0; i < BLOCK; i++) {
            int32_t x = out[i];
            if (x > 32767) x = 32767; else if (x < -32767) x = -32767;
            if (abs(x) > peak) peak = abs(x);
            s[i] = (int16_t)x;
        }
        fwrite(s, 2, BLOCK, f);
        done += BLOCK;
        if (next_take > 0 && done >= next_take) {
            scat_take *t = which ? &a : &b;
            which = !which;
            seed++;
            scat_phrase(t, (uint32_t)lang, (uint32_t)seed, (uint32_t)bpm, (uint32_t)wild, (uint32_t)scatty, (uint32_t)poetry, (uint32_t)flow, 44100);
            scat_chop(t, (uint32_t)chop, (uint32_t)arr);
            scat_use(t);
            next_take += (long)(44100.0 * 60.0 * 4.0 * new_every / bpm);
        }
    }
    fclose(f);
    fprintf(stderr, "peak %d\n", peak);
    return 0;
}
