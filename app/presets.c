/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "instrument.h"
#include "hypno.h"
#include "drum808.h"
#include "fm_patch.h"
#include <string.h>

/* HYPNOTIC MIKE layers, one per track (tribal hypnotic techno):
 *   1 DARK MATTER    DX7 voices, gongs  2 SUB ENGINE     808 kick and low drums
 *   3 TRIBAL PERC    808 bells, congas  4 GLITCH NOISE   PSG hiss and glitches
 *   5 ACID MACHINE   303 acid line      6 DEEP DRONE     DX7 held drone
 *   7 SHAKER DUST    808 maracas        8 WOOD SPIRIT    DX7 log drum, kalimba
 * A preset is an 8-byte sound and a 5-byte loop. For DX7 the sound is an
 * M-VAVE factory voice and the ADSR overlay (attack, decay, sustain, release,
 * editable on the ENV page). For 808 it names two kit parts (A and B) with
 * their tune and decay and a shared drive and distortion; for PSG mode,
 * noise period, tune and release; for 303 the
 * cutoff, reso, env mod, decay, accent, wave, drive and drive type. */
enum { COUNT = 8 };
static const char names[HYP_LAYERS][13] = {"DARK MATTER", "SUB ENGINE", "TRIBAL PERC", "GLITCH NOISE",
                                            "ACID MACHINE", "DEEP DRONE", "SHAKER DUST", "WOOD SPIRIT"};
unsigned hyp_count(unsigned layer) { return layer < HYP_LAYERS ? COUNT : 0; }
const char *hyp_name(unsigned layer) { return layer < HYP_LAYERS ? names[layer] : "---"; }

/* Layer defaults: engine, base note, (unused), sends (reverb | delay << 4),
 * gate (0 is half a step, 15 a whole step). Volume is per preset: measured
 * so every preset of a layer sits at the same loudness, layers relative to
 * the kick: toms -4 dB, congas -6, bells and wood -8, pad -9, rims -10,
 * shakers -11 (about -19 LUFS for a whole set before the master gain). */
static const uint8_t layers[HYP_LAYERS][5] = {
    {GROOVE_DX7, 57, 74, 10 | 2 << 4, 15},    {GROOVE_808, 0, 112, 0, 0},
    {GROOVE_808, 0, 0, 3 | 2 << 4, 0},        {GROOVE_PSG, 60, 0, 4 | 5 << 4, 2},
    {GROOVE_303, 33, 0, 1 | 3 << 4, 7},       {GROOVE_DX7, 45, 0, 9 | 2 << 4, 15},
    {GROOVE_808, 0, 84, 1 | 1 << 4, 0},        {GROOVE_DX7, 57, 92, 4 | 4 << 4, 4}};
/* 808 parts, the variant flag (clave, maracas, conga) and, per part, where
 * its tune, decay and drive sit (distortion follows drive). */
enum { BD, SD, LT, MT, HT, RS, CP, CB, CY, OH, CH, KIT, SET = 99, V = 16 };
static const uint8_t part_at[12] = {0, 8, 18, 27, 36, 45, 54, 64, 72, 80, 88, 96};
static const uint8_t slots[11][3] = {{3, 2, 5}, {3, 4, 5}, {1, 2, 4}, {1, 2, 4}, {1, 2, 4}, {1, 2, 4},
                                     {1, 2, 5}, {1, 2, 3}, {2, 1, 3}, {2, 1, 3}, {1, 2, 3}};

struct recipe { uint8_t v[8], mask[2], notes[2], loop, volume; };
/* Loop: hit mask over the first 16 steps of a `period`-step cycle, four
 * note offsets rotating per hit (15 rests; for 808 odd picks part B), and a
 * layer flag: DARK MATTER chord (0 single, 1 fifth, 2 octave), ACID MACHINE
 * and GLITCH NOISE tie, SUB ENGINE kick over quiet drums, on the other drum layers ghost
 * notes on the off sixteenths. DARK MATTER and DEEP DRONE hold their notes. */
#define NT(a, b, c, d) (a) | (b) << 4, (c) | (d) << 4
#define L(mask, notes, period, flag) {(mask) & 255, (mask) >> 8}, {notes}, ((period) & 63) | (flag) << 6
enum { X = 15 };
static const struct recipe bank[HYP_LAYERS][COUNT] = {
    { /* DARK MATTER: DX7 voices, chants and gongs; slow ADSR overlay. */
     {{67, 90, 80, 90, 90}, L(1, NT(0, X, X, 1), 16, 0), 47},
     {{91, 100, 70, 85, 95}, L(1, NT(0, 8, 0, 8), 32, 0), 35},
     {{71, 80, 90, 95, 100}, L(1, NT(0, 0, 0, 0), 64, 1), 35},
     {{75, 100, 60, 80, 90}, L(1, NT(0, X, 3, X), 16, 2), 38},
     {{101, 90, 100, 70, 100}, L(1, NT(0, 6, 0, 6), 32, 0), 80},
     {{79, 100, 80, 100, 85}, L(1, NT(0, X, X, X), 64, 1), 28},
     {{95, 85, 70, 90, 100}, L(1, NT(0, X, 1, X), 16, 0), 33},
     {{83, 95, 90, 80, 90}, L(1, NT(0, 10, 0, 8), 16, 0), 55}},
    { /* SUB ENGINE: deep round 808 kick; B is a low conga or tom tumbling between the beats */
     {{BD, LT | V, 58, 105, 40, 70, 0, 0}, L(0x1111, NT(0, 0, 0, 0), 16, 0), 84},
     {{BD, LT | V, 54, 115, 36, 80, 10, 0}, L(0x5555, NT(0, 1, 0, 1), 16, 1), 41},
     {{BD, LT, 60, 100, 30, 95, 0, 0}, L(0x1191, NT(0, 0, 0, 1), 16, 1), 71},
     {{BD, LT | V, 50, 120, 44, 60, 20, 2}, L(0x1111, NT(0, 0, 0, 0), 16, 0), 101},
     {{BD, MT | V, 56, 108, 50, 55, 0, 0}, L(0x9999, NT(0, 1, 0, 1), 16, 1), 75},
     {{BD, LT, 62, 96, 28, 110, 30, 1}, L(0x1111, NT(0, 0, 0, 0), 16, 0), 78},
     {{BD, LT | V, 52, 112, 38, 75, 0, 0}, L(0x1515, NT(0, 0, 1, 0), 16, 1), 85},
     {{BD, LT, 48, 124, 26, 120, 40, 2}, L(0x1111, NT(0, 0, 0, 0), 16, 0), 85}},
    { /* TRIBAL PERC: agogo bells, claves, congas and deep toms; 12/8, clave, triplets, rolls */
     {{CB, HT, 70, 50, 100, 40, 20, 5}, L(0xab5, NT(0, 0, 1, 0), 12, 0), 55},
     {{CB, RS | V, 80, 45, 90, 30, 0, 0}, L(0x1449, NT(0, 1, 0, 0), 16, 0), 121},
     {{CB, HT, 60, 60, 110, 35, 40, 4}, L(0x49, NT(0, 1, 0, 1), 8, 0), 50},
     {{MT | V, HT | V, 60, 60, 70, 50, 0, 0}, L(0x9249, NT(0, 1, 1, 0), 16, 1), 111},
     {{LT | V, HT | V, 55, 70, 75, 45, 0, 0}, L(0x5b5b, NT(0, 0, 1, 1), 16, 1), 79},
     {{MT | V, HT | V, 62, 55, 80, 40, 10, 1}, L(0x925, NT(0, 1, 0, 1), 12, 0), 115},
     {{LT, MT, 30, 90, 45, 80, 20, 0}, L(0x2222, NT(0, 1, 0, 1), 16, 0), 21},
     {{LT, HT, 25, 100, 50, 70, 0, 0}, L(0x249, NT(0, 0, 1, 0), 12, 0), 32}},
    { /* GLITCH NOISE: PSG mode (AY, NOISE, MIX), noise period, tune (24 = 0), release */
     {{2, 4, 24, 110}, L(1, NT(0, X, X, X), 64, 1), 31},
     {{2, 20, 24, 20}, L(0x0a20, NT(0, 0, 12, 0), 16, 0), 127},
     {{3, 10, 36, 30}, L(5, NT(0, 13, 0, 6), 7, 0), 127},
     {{2, 1, 24, 127}, L(1, NT(0, X, X, X), 32, 1), 39},
     {{3, 28, 12, 8}, L(0x4104, NT(0, 7, 14, 3), 16, 0), 127},
     {{1, 16, 40, 15}, L(1, NT(0, 12, 5, 0), 5, 0), 122},
     {{2, 31, 24, 50}, L(0x0101, NT(0, 0, 0, 0), 16, 0), 127},
     {{3, 6, 30, 12}, L(0x25, NT(0, 1, 13, 6), 11, 0), 127}},
    { /* ACID MACHINE: 303: cutoff, reso, env mod, decay, accent, wave, drive, drive type */
     {{40, 90, 70, 40, 90, 0, 20, 1}, L(0x6db6, NT(0, 0, 12, 3), 16, 0), 116},
     {{30, 100, 90, 30, 100, 0, 0, 0}, L(0xffff, NT(0, 12, 0, 10), 16, 0), 77},
     {{50, 80, 60, 50, 80, 1, 20, 0}, L(0x5ad6, NT(0, 3, 0, 7), 16, 0), 127},
     {{35, 110, 80, 35, 110, 0, 30, 1}, L(3, NT(0, 12, 1, 0), 3, 0), 60},
     {{45, 95, 75, 45, 70, 1, 0, 0}, L(0x7777, NT(0, 0, 13, 10), 16, 0), 118},
     {{25, 120, 100, 25, 120, 0, 0, 0}, L(0x5b, NT(0, 3, 7, 12), 7, 0), 63},
     {{38, 105, 85, 40, 100, 1, 0, 0}, L(0xeeee, NT(0, 0, 10, 12), 16, 1), 110},
     {{60, 100, 80, 45, 100, 0, 30, 1}, L(0x9696, NT(0, 5, 0, 3), 16, 0), 125}},
    { /* DEEP DRONE: DX7 organs and textures held for bars, root, fifth and half step */
     {{1, 100, 100, 100, 100}, L(1, NT(0, X, X, X), 64, 0), 29},
     {{99, 100, 100, 90, 100}, L(1, NT(0, 7, 0, 5), 32, 0), 21},
     {{111, 90, 100, 100, 100}, L(1, NT(0, X, 1, X), 32, 0), 57},
     {{104, 100, 90, 100, 100}, L(1, NT(0, X, X, X), 64, 0), 114},
     {{127, 100, 100, 95, 100}, L(1, NT(0, 0, 0, 1), 16, 0), 89},
     {{9, 100, 100, 100, 90}, L(1, NT(0, 5, 0, 7), 32, 0), 24},
     {{124, 95, 100, 100, 100}, L(1, NT(0, X, 10, X), 32, 0), 64},
     {{21, 100, 100, 100, 100}, L(1, NT(0, X, X, X), 64, 0), 16}},
    { /* SHAKER DUST: maracas, hats and claves, sixteenths with ghosts */
     {{CP | V, CH, 64, 40, 70, 25, 0, 0}, L(0xffff, NT(0, 0, 0, 0), 16, 1), 76},
     {{CP | V, CH, 70, 30, 60, 30, 0, 0}, L(0xeeee, NT(0, 0, 0, 1), 16, 1), 119},
     {{CH, CP | V, 80, 20, 60, 50, 0, 0}, L(0xfff, NT(0, 1, 1, 1), 12, 1), 68},
     {{CP | V, RS | V, 64, 35, 90, 20, 0, 0}, L(0x5555, NT(0, 0, 0, 1), 16, 0), 94},
     {{CP | V, CH, 50, 50, 80, 20, 10, 3}, L(0xbbbb, NT(0, 0, 1, 0), 16, 1), 126},
     {{CH, CP | V, 64, 30, 64, 30, 0, 0}, L(0x3f, NT(0, 1, 0, 0), 6, 1), 61},
     {{CP | V, OH, 70, 35, 60, 40, 0, 0}, L(0xffff, NT(0, 0, 0, 1), 16, 1), 61},
     {{CP | V, CH, 60, 45, 50, 30, 0, 0}, L(0x7777, NT(0, 1, 0, 0), 16, 1), 73}},
    { /* WOOD SPIRIT: DX7 log drum, kalimba, conga, timbali, block; A minor pentatonic */
     {{105, 0, 40, 15, 15}, L(1, NT(0, 7, 3, X), 3, 0), 63},
     {{117, 0, 50, 20, 20}, L(0x4924, NT(0, 3, 7, 10), 16, 0), 77},
     {{120, 0, 30, 10, 10}, L(9, NT(0, 0, 7, 5), 6, 0), 46},
     {{122, 0, 45, 15, 15}, L(0x2222, NT(0, 12, 7, 0), 16, 0), 127},
     {{125, 0, 35, 10, 15}, L(5, NT(0, 3, 0, 10), 5, 0), 85},
     {{126, 0, 40, 15, 15}, L(0x0909, NT(7, 0, 3, 0), 16, 0), 114},
     {{98, 0, 25, 10, 10}, L(0x249, NT(0, 5, 7, 3), 12, 0), 127},
     {{113, 0, 50, 20, 20}, L(0x1212, NT(0, 3, 5, 7), 16, 0), 81}}};

/* Deterministic 0..31 from a step position: same preset, same variation. */
static unsigned noise(unsigned x)
{
    x *= 0x9e3779b1U;
    return (x ^ (x >> 15)) >> 27;
}
static void note(struct groove_step *s, unsigned pitch, int velocity, unsigned cell)
{
    s->note = (uint8_t)pitch;
    s->velocity = (uint8_t)(velocity < 1 ? 1 : velocity > 127 ? 127 : velocity);
    s->drums = (uint16_t)cell;
}

/* Stored 808 layout: 11 sound selectors, then two complete parameter sets
 * (one per Sound variant). */
static void kv(struct groove_preset *p, unsigned part, unsigned i, unsigned value)
{
    p->data[D8_NUM + part_at[part] + i] = p->data[D8_NUM + SET + part_at[part] + i] = (uint8_t)value;
}
static void drums(struct groove_preset *p, const uint8_t *v)
{
    unsigned at = D8_NUM;
    for (unsigned variant = 0; variant < 2; ++variant)
        for (unsigned part = 0; part <= D8_NUM; ++part)
            for (int i = 0; i < drum808_nparams((int)part); ++i) {
                const fm1_param_t *d = drum808_param((int)part, i);
                p->data[at++] = (uint8_t)(strcmp(d->name, "Sound") ? d->def : variant);
            }
    /* Every part keeps its default level, so all 27 keys play the kit; the
     * loop uses A and B, which sit louder. */
    kv(p, KIT, 0, 110);
    for (unsigned k = 0; k < 2; ++k) {
        unsigned part = v[k] & 15U;
        const uint8_t *o = slots[part];
        if (v[k] & V) p->data[part] = 1;
        kv(p, part, 0, 110); kv(p, part, o[0], v[2 + 2 * k]); kv(p, part, o[1], v[3 + 2 * k]);
        kv(p, part, o[2], v[6]); kv(p, part, o[2] + 1U, v[7]);
    }
}

void hyp_build(unsigned layer, unsigned index, struct groove_preset *p, struct groove_step s[64])
{
    static const uint8_t chords[4] = {0, 10, 11, 0}; /* single, FIFTH, OCTAVE */
    layer &= 7U; index %= COUNT;
    const struct recipe *h = &bank[layer][index];
    const uint8_t *k = layers[layer];
    unsigned type = k[0], kit = type == GROOVE_808;
    unsigned mask = h->mask[0] | h->mask[1] << 8U, notes = h->notes[0] | h->notes[1] << 8U;
    unsigned flag = h->loop >> 6, period = h->loop & 63U, hit = 0;
    unsigned alt = kit && flag, tie = layer == 0 || layer == 5 || (!kit && flag);
    unsigned cell = (layer ? 0U : chords[flag]) | k[4] << 5 | tie << 12;
    if (!period) period = 64;
    memset(p, 0, sizeof *p);
    memset(s, 0, 64 * sizeof *s);
    p->type = (uint8_t)type; p->modified = 1; p->volume = h->volume; /* per preset, measured for a balanced mix */
    p->controls.envelope[2] = 100; p->controls.mono = layer != 0;
    p->sequence_pages = 1; /* 16 steps */
    if (type == GROOVE_DX7) {
        /* An M-VAVE factory voice under the ADSR overlay (ENV page). */
        p->program = h->v[0]; p->modified = 0;
        groove_fm_factory(p->data, h->v[0]);
        p->controls.enabled = 1;
        memcpy(p->controls.envelope, h->v + 1, 4);
    }
    else if (kit) drums(p, h->v);
    else if (type == GROOVE_PSG) { memcpy(p->data, h->v, 4); p->program = h->v[0]; } /* program = mode */
    else {
        static const uint8_t tail[6] = {64, 70, 0, 0, 10, 7}; /* tune, volume (the 303 runs hot), -, -, slide, accent decay */
        memcpy(p->data, h->v, 6); memcpy(p->data + 6, tail, 6);
        p->data[BASS303_DRIVE] = h->v[6]; p->data[BASS303_DRVTYPE] = h->v[7];
        p->program = h->v[5]; /* the 303 program is its wave */
    }
    p->data[209] = k[3];
    for (unsigned i = 0; i < 64; ++i) {
        unsigned at = i % period;
        if (at >= 16 || !((mask >> at) & 1U)) continue;
        unsigned n = (notes >> (4U * (hit++ & 3U))) & 15U, r = noise(i + 64U * index + 1024U * layer);
        if (n == X) continue;
        int v = (at ? (i & 3U) ? 84 : 100 : 112) + (int)(r & 15U) - 8;
        if (alt) v -= layer != 1 ? (int)(i & 1U) * 40 : (i & 3U) ? 30 : -10; /* ghosts / kick over toms */
        /* GLITCH NOISE and SHAKER DUST: some hits play 4/8..7/8 of the time. */
        unsigned chance = (layer == 3 || layer == 6) && r >= 22 ? 4U + (r & 3U) : 0U;
        for (unsigned j = i, last = (layer == 2 || layer == 3) && r < 5 ? i + 1U + (r < 2) : i; j <= last && j < 64; ++j, v -= 28) {
            /* TRIBAL PERC rolls, GLITCH NOISE stutters: one or two quieter repeats; a later hit overwrites. */
            if (j > i && s[j].velocity) break;
            if (kit) {
                s[j].drums = (uint16_t)(1U << (h->v[n & 1U] & 15U));
                s[j].note = (uint8_t)(chance << 4); /* drum cells: chance in the high nibble */
                s[j].velocity = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
            } else note(&s[j], k[1] + n, v, cell | chance << 9);
            chance = 0;
        }
    }
    /* Loops that repeat every bar play as 16 steps; longer cycles need 64. */
    if (memcmp(s, s + 16, 48 * sizeof *s)) p->sequence_pages = 0;
}

/* ---- Factory projects: sixteen tribal hypnotic sets --------------------- */
/* Each set has a tempo and swing, a name from two words, and shifts DARK
 * MATTER and WOOD SPIRIT against the A minor floor: +1 is the Phrygian half
 * step, +5 the fourth, -2 the flat seventh. Layer presets follow a fixed walk,
 * so every set differs on every track. */
enum { DRUM, TRIBE, SPIRIT, RITUAL, FIRE, TRANCE, EARTH, MOON, BONE, DUST, SMOKE, ROOT };
static const char words[12][7] = {"DRUM", "TRIBE", "SPIRIT", "RITUAL", "FIRE", "TRANCE",
                                   "EARTH", "MOON", "BONE", "DUST", "SMOKE", "ROOT"};
struct set { uint8_t tempo, name, shift; }; /* tempo: bpm - 126 | swing / 2 << 4 */
#define SHIFT(a, s) (uint8_t)(((a) & 15) | ((s) & 15) << 4)
static const struct set sets[GROOVE_FACTORY_PROJECTS] = {
    {0x62, FIRE << 4 | DRUM, SHIFT(0, 0)},     {0x84, MOON << 4 | RITUAL, SHIFT(1, 0)},
    {0x51, SPIRIT << 4 | DUST, SHIFT(0, 5)},   {0xa6, BONE << 4 | TRANCE, SHIFT(-2, 0)},
    {0x73, EARTH << 4 | DRUM, SHIFT(0, -2)},   {0x45, SMOKE << 4 | TRIBE, SHIFT(5, 1)},
    {0x92, ROOT << 4 | SPIRIT, SHIFT(1, 1)},   {0x67, DUST << 4 | TRANCE, SHIFT(0, 5)},
    {0x83, RITUAL << 4 | FIRE, SHIFT(-2, -2)}, {0x54, TRIBE << 4 | MOON, SHIFT(5, 0)},
    {0x71, DRUM << 4 | SPIRIT, SHIFT(0, 1)},   {0x96, BONE << 4 | RITUAL, SHIFT(1, 5)},
    {0x62, SMOKE << 4 | MOON, SHIFT(-2, 0)},   {0xa8, EARTH << 4 | TRANCE, SHIFT(0, -2)},
    {0x74, TRANCE << 4 | ROOT, SHIFT(5, 5)},   {0x85, FIRE << 4 | SMOKE, SHIFT(1, 0)}};
const char *groove_factory_name(unsigned index)
{
    static char name[13];
    if (index >= GROOVE_FACTORY_PROJECTS) return NULL;
    unsigned at = 0, w = sets[index].name;
    memset(name, ' ', 12);
    for (unsigned k = 0; k < 2; ++k, ++at)
        for (const char *c = words[k ? w & 15U : w >> 4]; *c; ++c) name[at++] = *c;
    name[12] = 0;
    return name;
}
int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= GROOVE_FACTORY_PROJECTS) return GROOVE_PROJECT_INVALID;
    const struct set *set = &sets[index];
    memset(p, 0, sizeof *p);
    memcpy(p->name, groove_factory_name(index), 12);
    p->tempo = (uint16_t)(126U + (set->tempo & 15U));
    p->effects[0] = 92; p->effects[1] = GROOVE_DELAY_SYNC + 7U; /* 1/8 dotted */
    p->effects[2] = 52; p->effects[3] = 70;
    groove_sequence_defaults(&p->sequence);
    p->sequence.swing = (uint8_t)((set->tempo >> 4) * 2U);
    groove_project_arp_defaults(p);
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        hyp_build(t, (index * (2U * t + 5U) + 3U * t) % COUNT, &p->preset[t], p->step[t]);
        if (t != 0 && t != 7) continue;
        /* Signed nibble: DARK MATTER low, WOOD SPIRIT high. */
        int shift = (int)((set->shift >> (t ? 4U : 0U)) & 15U);
        if (shift > 7) shift -= 16;
        for (unsigned i = 0; i < 64; ++i)
            if (p->step[t][i].velocity) p->step[t][i].note = (uint8_t)(p->step[t][i].note + shift);
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
