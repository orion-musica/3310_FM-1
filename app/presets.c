/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "instrument.h"
#include "hypno.h"
#include "drum808.h"
#include <string.h>

/* HYPNOTIC MIKE layers, one per track:
 *   1 DARK MATTER    DX7 drone pad      2 SUB ENGINE     808 kick and low tom
 *   3 METAL PULSE    808 metal          4 RHYTHMIC GHOST 808 rims and ticks
 *   5 ACID MACHINE   303 acid line      6 HYPNOTIC LOOP  DX7 plucks and bells
 *   7 INDUSTRIAL GHOST plucked metal    8 SIGNAL ERROR   808 noise and glitches
 * The FM-1 engine runs two DX7 tracks next to 808, 303 and pluck tracks (the
 * mix the original layers used); eight DX7 tracks leave the last four silent.
 * A preset is an 8-byte sound and a 5-byte loop. For DX7 the sound is a recipe
 * that becomes a complete, editable voice on algorithm 3: operators 3>2>1 make
 * the main tone, 6>5>4 an optional second stack (detuned copy, noise click or
 * sub). For 808 it names two kit parts (A and B) with their tune and decay and
 * a shared drive and distortion; for 303 and pluck it holds the parameters. */
enum { COUNT = 12 };
static const char names[HYP_LAYERS][17] = {"DARK MATTER", "SUB ENGINE", "METAL PULSE", "RHYTHMIC GHOST",
                                            "ACID MACHINE", "HYPNOTIC LOOP", "INDUSTRIAL GHOST", "SIGNAL ERROR"};
unsigned hyp_count(unsigned layer) { return layer < HYP_LAYERS ? COUNT : 0; }
const char *hyp_name(unsigned layer) { return layer < HYP_LAYERS ? names[layer] : "---"; }

/* Rates measured on this engine. Attack: time to full level,
 * {0, 1, 6, 9, 12, 22, 32, 54, 93, 131, 219, 329, 527, ~1000, 2109, 3014} ms.
 * Fall (decay or release to -40 dB): {13, 19, 25, 41, 54, 90, 125, 208, ~300,
 * ~420, 496, 824, 1236, 1977, 2823, 4937} ms. */
static const uint8_t attack[16] = {99, 84, 80, 76, 72, 68, 64, 60, 56, 52, 48, 44, 40, 34, 28, 24};
static const uint8_t fall[16] = {92, 84, 80, 76, 72, 68, 64, 60, 57, 54, 52, 48, 44, 40, 36, 32};
/* LFO moods in DX7 order: speed, delay, pitch depth, amp depth, sync, wave,
 * pitch sensitivity.
 * Amp depth moves the modulators, so it changes timbre, not volume.
 * none, slow timbre, slow drift, both, medium timbre, random pitch,
 * square stutter, random timbre. */
static const uint8_t moods[8][7] = {{35}, {8, 0, 0, 40}, {5, 0, 7, 0, 0, 4, 3}, {7, 0, 5, 32, 0, 0, 3},
                                    {22, 0, 0, 45}, {30, 0, 14, 0, 0, 5, 5}, {55, 0, 0, 55, 0, 3}, {40, 0, 0, 50, 0, 5}};
/* Layer defaults: engine, base note, volume, sends (reverb | delay << 4),
 * gate (0 is half a step, 15 a whole step). */
static const uint8_t layers[HYP_LAYERS][5] = {
    {GROOVE_DX7, 57, 64, 10 | 2 << 4, 15},    {GROOVE_808, 0, 112, 0, 0},
    {GROOVE_808, 0, 92, 3 | 3 << 4, 0},       {GROOVE_808, 0, 96, 1 | 1 << 4, 0},
    {GROOVE_303, 33, 44, 1 | 3 << 4, 7},      {GROOVE_DX7, 57, 127, 4 | 5 << 4, 6},
    {GROOVE_PLUCK, 45, 127, 8 | 4 << 4, 15},   {GROOVE_808, 0, 88, 2 | 6 << 4, 0}};
/* 808 parts, the variant flag (clave, maracas, conga) and, per part, where
 * its tune, decay and drive sit (distortion follows drive). */
enum { BD, SD, LT, MT, HT, RS, CP, CB, CY, OH, CH, KIT, SET = 99, V = 16 };
static const uint8_t part_at[12] = {0, 8, 18, 27, 36, 45, 54, 64, 72, 80, 88, 96};
static const uint8_t slots[11][3] = {{3, 2, 5}, {3, 4, 5}, {1, 2, 4}, {1, 2, 4}, {1, 2, 4}, {1, 2, 4},
                                     {1, 2, 5}, {1, 2, 3}, {2, 1, 3}, {2, 1, 3}, {1, 2, 3}};

struct recipe { uint8_t v[8], mask[2], notes[2], loop; };
/* Ratio: coarse | fine step << 5 (fine = 14 x step; coarse 0 is 0.5). */
#define RT(c, f) (uint8_t)((c) | (f) << 5)
/* Voice: carrier, modulator 1 and 2 ratios, modulator levels (0 off, else
 * 47 + 3n), attack, decay, sustain (0 or 69 + 2n), release, modulator decay
 * (0 holds the timbre), pitch drop (amount 0..7, +8 slow), second stack
 * (0 off, 1 detuned copy, 2 noise click, 3 sub), feedback, LFO mood. */
#define V(c, m1, m2, l1, l2, a, d, s, r, md, pd, b, fb, lf)                                      \
    {c, m1, m2, (l1) << 4 | (l2), (a) << 4 | (d), (s) << 4 | (r), (md) << 4 | (pd),             \
     (b) << 6 | (fb) << 3 | (lf)}
/* Loop: hit mask over the first 16 steps of a `period`-step cycle, four
 * note offsets rotating per hit (15 rests), and a layer flag: DARK MATTER
 * chord (0 single, 1 fifth, 2 octave), SUB ENGINE kick over quiet bass,
 * RHYTHMIC GHOST ghost notes, ACID MACHINE and INDUSTRIAL GHOST tie. */
#define NT(a, b, c, d) (a) | (b) << 4, (c) | (d) << 4
#define L(mask, notes, period, flag) {(mask) & 255, (mask) >> 8}, {notes}, ((period) & 63) | (flag) << 6
enum { X = 15 };
static const struct recipe bank[HYP_LAYERS][COUNT] = {
    { /* DARK MATTER: slow inharmonic pads, long notes, drifting LFO. */
     {V(1, RT(1, 3), RT(0, 0), 5, 3, 14, 13, 14, 14, 0, 0, 1, 0, 3), L(1, NT(0, X, X, 1), 16, 0)},
     {V(1, RT(2, 3), 1, 4, 4, 13, 12, 15, 15, 0, 0, 1, 0, 1), L(1, NT(0, 8, 0, 8), 32, 0)},
     {V(RT(0, 0), RT(3, 1), RT(1, 3), 5, 2, 15, 14, 13, 14, 0, 0, 1, 2, 3), L(1, NT(0, 0, 0, 0), 64, 1)},
     {V(1, 1, RT(7, 1), 6, 3, 14, 13, 14, 13, 13, 0, 1, 0, 1), L(1, NT(0, X, 3, X), 16, 2)},
     {V(2, RT(1, 3), RT(2, 3), 4, 4, 13, 13, 14, 15, 0, 0, 3, 0, 2), L(1, NT(0, 6, 0, 6), 32, 0)},
     {V(1, RT(0, 3), 3, 6, 2, 15, 12, 15, 14, 0, 0, 1, 1, 3), L(1, NT(0, X, X, X), 64, 1)},
     {V(1, RT(3, 2), RT(0, 0), 4, 5, 14, 14, 14, 15, 14, 0, 1, 0, 1), L(1, NT(0, X, 1, X), 16, 0)},
     {V(1, RT(1, 1), RT(5, 1), 5, 3, 13, 13, 13, 13, 0, 0, 1, 3, 2), L(1, NT(0, 10, 0, 8), 16, 0)},
     {V(RT(0, 0), 1, RT(2, 2), 7, 2, 15, 14, 15, 15, 12, 0, 1, 0, 3), L(1, NT(0, 5, 0, 5), 32, 2)},
     {V(1, RT(2, 1), RT(0, 3), 4, 4, 14, 12, 14, 14, 0, 0, 3, 0, 1), L(1, NT(0, X, X, 13), 16, 0)},
     {V(1, RT(4, 1), RT(1, 5), 3, 5, 13, 13, 15, 14, 0, 0, 1, 2, 2), L(1, NT(0, 3, 0, 1), 32, 0)},
     {V(2, RT(2, 3), 1, 5, 4, 15, 14, 14, 15, 0, 0, 1, 0, 3), L(1, NT(0, X, 6, X), 16, 1)}},
    { /* SUB ENGINE: 808 kick with a long low decay; B is a low tom for rolling off-beats */
     {{BD, LT, 60, 100, 30, 90, 0, 0}, L(0x1111, NT(0, 0, 0, 0), 16, 0)},
     {{BD, LT, 52, 118, 28, 100, 20, 2}, L(0x1111, NT(0, 0, 0, 0), 16, 0)},
     {{BD, LT, 64, 90, 34, 96, 0, 0}, L(0x5555, NT(0, 1, 0, 1), 16, 1)},
     {{BD, LT, 48, 122, 30, 90, 40, 0}, L(0x1111, NT(0, 0, 0, 0), 16, 0)},
     {{BD, LT, 58, 104, 26, 110, 10, 1}, L(0xffff, NT(0, 1, 1, 1), 16, 1)},
     {{BD, LT, 66, 80, 32, 80, 60, 5}, L(0x1111, NT(0, 0, 0, 0), 16, 0)},
     {{BD, LT, 56, 110, 30, 96, 0, 0}, L(0x1191, NT(0, 0, 0, 0), 16, 0)},
     {{BD, LT, 50, 96, 24, 120, 30, 2}, L(0x1111, NT(0, 0, 0, 0), 16, 0)},
     {{BD, LT, 62, 112, 36, 90, 0, 0}, L(0x5555, NT(0, 1, 0, 1), 16, 1)},
     {{BD, LT, 54, 100, 28, 100, 50, 6}, L(0x1111, NT(0, 0, 0, 0), 16, 0)},
     {{BD, LT, 60, 120, 30, 110, 20, 1}, L(0x1511, NT(0, 0, 0, 1), 16, 1)},
     {{BD, LT, 46, 127, 26, 127, 0, 0}, L(0x1111, NT(0, 0, 0, 0), 16, 0)}},
    { /* METAL PULSE: 808 cowbell, cymbal, clave and toms, tuned and folded */
     {{CB, CY, 40, 50, 70, 40, 30, 5}, L(0x0404, NT(0, 0, 0, 1), 16, 0)},
     {{CB, RS | V, 64, 62, 90, 30, 0, 0}, L(0x4444, NT(0, 1, 0, 0), 16, 0)},
     {{CB, CY, 30, 80, 50, 60, 60, 4}, L(1, NT(0, 1, 0, 0), 3, 0)},
     {{CY, CB, 90, 30, 20, 90, 80, 5}, L(0x0808, NT(0, 1, 0, 0), 16, 0)},
     {{HT, CB, 100, 40, 50, 50, 40, 3}, L(0x2424, NT(0, 1, 1, 0), 16, 0)},
     {{CB, CY, 80, 40, 30, 30, 100, 6}, L(1, NT(0, 0, 1, 0), 5, 0)},
     {{CB, OH, 50, 70, 60, 40, 20, 1}, L(0x0420, NT(0, 1, 0, 1), 16, 0)},
     {{RS | V, CB, 30, 60, 70, 40, 70, 5}, L(5, NT(0, 1, 1, 0), 7, 0)},
     {{CB, CY, 20, 100, 90, 50, 50, 4}, L(0x8888, NT(0, 0, 1, 0), 16, 0)},
     {{CY, HT, 40, 60, 110, 30, 90, 2}, L(5, NT(1, 0, 1, 1), 6, 0)},
     {{CB, RS, 72, 46, 40, 40, 110, 5}, L(0x4040, NT(0, 1, 0, 0), 16, 0)},
     {{CB, CY, 60, 90, 20, 80, 64, 6}, L(9, NT(0, 1, 0, 0), 9, 0)}},
    { /* RHYTHMIC GHOST: rims, claves, hats and maracas with ghost notes */
     {{CH, RS, 70, 30, 64, 30, 0, 0}, L(0xffff, NT(0, 0, 0, 1), 16, 1)},
     {{RS, CH, 64, 40, 80, 20, 0, 0}, L(0x4a95, NT(0, 1, 1, 0), 16, 1)},
     {{RS | V, CH, 50, 30, 60, 40, 0, 0}, L(0x249, NT(0, 1, 0, 0), 12, 0)},
     {{CP | V, RS, 64, 30, 90, 20, 20, 6}, L(0x1249, NT(0, 0, 0, 1), 16, 0)},
     {{CH, RS | V, 90, 20, 70, 40, 0, 0}, L(0x5ab5, NT(0, 0, 1, 0), 16, 1)},
     {{RS, CH, 40, 50, 100, 20, 30, 1}, L(0x125, NT(0, 1, 1, 0), 10, 0)},
     {{CH, CP | V, 64, 40, 64, 40, 0, 0}, L(0xeeee, NT(0, 0, 1, 0), 16, 1)},
     {{RS | V, RS, 90, 20, 40, 40, 0, 0}, L(0x15, NT(0, 1, 0, 0), 7, 0)},
     {{CH, RS, 50, 60, 64, 30, 40, 4}, L(0x4949, NT(0, 0, 1, 0), 16, 1)},
     {{CP | V, CH, 80, 30, 70, 30, 0, 0}, L(0xdddd, NT(1, 0, 1, 1), 16, 1)},
     {{RS, RS | V, 64, 30, 100, 30, 60, 6}, L(5, NT(0, 1, 0, 1), 5, 0)},
     {{CH, OH, 80, 25, 60, 50, 0, 0}, L(0xaaaa, NT(0, 0, 0, 1), 16, 1)}},
    { /* ACID MACHINE: 303: cutoff, reso, env mod, decay, accent, wave, drive, drive type */
     {{40, 90, 70, 40, 90, 0, 20, 1}, L(0x6db6, NT(0, 0, 12, 3), 16, 0)},
     {{30, 100, 90, 30, 100, 0, 0, 0}, L(0xffff, NT(0, 12, 0, 10), 16, 0)},
     {{50, 80, 60, 50, 80, 1, 20, 2}, L(0x5ad6, NT(0, 3, 0, 7), 16, 0)},
     {{35, 110, 80, 35, 110, 0, 60, 1}, L(3, NT(0, 12, 1, 0), 3, 0)},
     {{45, 95, 75, 45, 70, 1, 0, 0}, L(0x7777, NT(0, 0, 13, 10), 16, 0)},
     {{25, 120, 100, 25, 120, 0, 40, 2}, L(0x5b, NT(0, 3, 7, 12), 7, 0)},
     {{55, 70, 50, 60, 60, 0, 30, 1}, L(0xadad, NT(0, 1, 0, 12), 16, 0)},
     {{38, 105, 85, 40, 100, 1, 20, 2}, L(0xeeee, NT(0, 0, 10, 12), 16, 1)},
     {{42, 90, 65, 30, 90, 0, 0, 0}, L(0xd, NT(12, 0, 7, 0), 5, 0)},
     {{33, 115, 95, 45, 115, 1, 70, 1}, L(0x9696, NT(0, 5, 0, 3), 16, 0)},
     {{48, 85, 70, 25, 85, 0, 50, 2}, L(0xffff, NT(0, 0, 0, 12), 16, 0)},
     {{28, 120, 110, 35, 127, 0, 20, 2}, L(0x2d, NT(0, 6, 0, 12), 6, 1)}},
    { /* HYPNOTIC LOOP: simple plucks and bells, two to four notes. */
     {V(1, 1, 0, 7, 0, 0, 8, 3, 6, 7, 0, 0, 0, 1), L(1, NT(0, 12, 0, 12), 3, 0)},
     {V(1, 2, 0, 6, 0, 1, 9, 4, 6, 8, 0, 0, 0, 1), L(0x4924, NT(0, 3, 0, 3), 16, 0)},
     {V(1, RT(3, 1), 0, 6, 0, 0, 10, 2, 7, 9, 0, 0, 0, 1), L(5, NT(0, 7, 0, 10), 5, 0)},
     {V(1, 1, 1, 7, 3, 2, 8, 5, 6, 7, 0, 1, 0, 3), L(0x2222, NT(0, 0, 3, 0), 16, 0)},
     {V(1, 4, 0, 6, 0, 0, 11, 2, 7, 9, 0, 0, 0, 1), L(0x13, NT(0, 12, 7, X), 7, 0)},
     {V(1, 1, 0, 8, 0, 1, 7, 3, 5, 6, 0, 0, 0, 4), L(0x0909, NT(0, 10, 0, 7), 16, 0)},
     {V(1, 3, 0, 6, 0, 0, 9, 3, 6, 8, 0, 0, 0, 1), L(2, NT(12, 0, 3, 0), 3, 0)},
     {V(1, 1, 2, 7, 4, 0, 8, 4, 6, 7, 0, 1, 0, 1), L(0x5555, NT(0, 0, 0, 1), 16, 0)},
     {V(1, RT(5, 1), 0, 5, 0, 0, 11, 2, 7, 10, 0, 0, 0, 3), L(9, NT(0, 7, 0, 12), 6, 0)},
     {V(1, 2, 0, 7, 0, 3, 9, 6, 6, 8, 0, 1, 0, 1), L(0x1212, NT(0, 3, 7, 3), 16, 0)},
     {V(1, RT(7, 1), 1, 5, 4, 0, 10, 2, 7, 9, 0, 0, 0, 4), L(0x25, NT(0, 12, 10, 7), 9, 0)},
     {V(1, 1, 0, 8, 0, 4, 8, 5, 5, 7, 0, 1, 0, 1), L(0xa4a4, NT(0, 0, 12, 0), 16, 0)}},
    { /* INDUSTRIAL GHOST: plucked metal: decay, brightness, tune (24 = 0), release */
     {{120, 40, 24, 100}, L(1, NT(0, 1, 6, 0), 23, 0)},
     {{100, 70, 23, 90}, L(0x11, NT(0, 0, 6, 0), 37, 0)},
     {{127, 30, 25, 127}, L(1, NT(0, 6, 0, 13), 29, 0)},
     {{90, 90, 12, 70}, L(9, NT(0, 1, 0, 0), 41, 0)},
     {{115, 55, 31, 110}, L(1, NT(0, 12, 6, 0), 19, 0)},
     {{127, 20, 24, 120}, L(0x101, NT(0, 1, 0, 6), 31, 0)},
     {{80, 100, 18, 60}, L(3, NT(0, 0, 1, 1), 47, 0)},
     {{110, 45, 30, 100}, L(1, NT(0, 6, 0, 1), 27, 0)},
     {{95, 80, 17, 90}, L(0x15, NT(0, 0, 0, 13), 43, 0)},
     {{125, 35, 24, 127}, L(1, NT(0, 13, 0, 6), 33, 0)},
     {{85, 110, 36, 80}, L(7, NT(0, 0, 1, 0), 53, 0)},
     {{118, 60, 13, 110}, L(0x41, NT(0, 6, 1, 0), 25, 0)}},
    { /* SIGNAL ERROR: 808 noise parts at extreme tunings through heavy distortion */
     {{CP, CH, 127, 10, 0, 20, 127, 6}, L(0x0820, NT(0, 1, 0, 0), 16, 0)},
     {{RS, SD, 127, 5, 20, 30, 110, 5}, L(0x2104, NT(0, 0, 1, 0), 16, 0)},
     {{CH, CB, 0, 30, 127, 10, 127, 3}, L(1, NT(0, 1, 1, 0), 7, 0)},
     {{SD, CP, 127, 20, 10, 10, 100, 6}, L(0x4010, NT(0, 0, 0, 1), 16, 0)},
     {{CB, RS, 127, 5, 0, 40, 127, 5}, L(5, NT(1, 0, 1, 0), 11, 0)},
     {{CP | V, CH, 127, 8, 127, 8, 90, 6}, L(0x0a00, NT(0, 1, 0, 0), 16, 0)},
     {{HT, CP, 127, 15, 0, 20, 120, 4}, L(9, NT(0, 1, 0, 1), 13, 0)},
     {{RS, CH, 0, 10, 127, 5, 127, 6}, L(0x8202, NT(0, 0, 1, 0), 16, 0)},
     {{SD, CB, 0, 40, 127, 10, 110, 5}, L(1, NT(0, 1, 0, 1), 5, 0)},
     {{CH, RS | V, 10, 10, 127, 15, 127, 3}, L(0x1040, NT(0, 0, 0, 1), 16, 0)},
     {{CP, HT, 127, 30, 127, 5, 100, 6}, L(3, NT(0, 1, 1, 0), 9, 0)},
     {{CB, SD, 127, 10, 0, 20, 127, 6}, L(0x0490, NT(0, 1, 0, 0), 16, 0)}}};

static void op(uint8_t *q, unsigned ratio, unsigned level, unsigned a, unsigned d, unsigned hold, unsigned r)
{
    q[0] = (uint8_t)a; q[1] = q[2] = (uint8_t)d; q[3] = (uint8_t)r;
    q[4] = 99; q[5] = q[6] = (uint8_t)hold; q[7] = 0;
    q[16] = (uint8_t)level; q[18] = (uint8_t)(ratio & 31U); q[19] = (uint8_t)((ratio >> 5) * 14U); q[20] = 7;
}
static unsigned level(unsigned n) { return n ? 47U + 3U * n : 0U; }
/* Operators sit in DX7 order: op6 at 0, op1 at 105 (21 bytes each). */
static void voice(uint8_t *d, const uint8_t *v, const char *name)
{
    unsigned a = attack[v[4] >> 4], dc = fall[v[4] & 15U], s = v[5] >> 4, r = fall[v[5] & 15U];
    unsigned md = v[6] >> 4, hold = s ? 69U + 2U * s : 0U, mhold = md ? 66U : 99U, mdecay = md ? fall[md] : 99U;
    for (unsigned i = 0; i < 6; ++i) op(d + 21U * i, 1, 0, 99, 99, 0, 99); /* silent, done at once */
    op(d + 105, v[0], 99, a, dc, hold, r); d[120] = 2;                  /* carrier: velocity 2 */
    op(d + 84, v[1], level(v[3] >> 4), a, mdecay, mhold, r); d[99] = 3; /* accents brighten */
    op(d + 63, v[2], level(v[3] & 15U), a, mdecay, mhold, r);
    switch (v[7] >> 6) {
    case 1: /* detuned copy of the main stack */
        memcpy(d, d + 63, 63); d[62] = 10; d[125] = 4; d[58] = 90; break;
    case 2: /* noise click: feedback on a high ratio */
        op(d, 7, 99, 99, fall[3], 0, fall[3]);
        op(d + 21, RT(1, 3), 80, 99, fall[3], 0, fall[3]);
        op(d + 42, 1, 82, 99, fall[3], 0, fall[2]); break;
    case 3: /* sine an octave down */
        op(d + 42, 0, 86, a, dc, hold, r); break;
    }
    /* Pitch envelope starts high and falls to 50; algorithm 3, key sync. */
    static const uint8_t global[19] = {72, 99, 99, 0, 50, 50, 50, 50, 2, 0, 1, 0, 0, 0, 0, 0, 0, 0, 24};
    uint8_t *g = d + 126;
    unsigned pd = v[6] & 15U;
    const uint8_t *m = moods[v[7] & 7U];
    memcpy(g, global, sizeof global);
    if (pd & 8U) g[0] = 45;
    g[7] = (uint8_t)(50U + (pd & 7U) * 4U); g[9] = (uint8_t)((v[7] >> 3) & 7U);
    memcpy(g + 11, m, 7);
    d[98] = 3; d[77] = 2; d[14] = d[35] = 2; /* modulators follow the LFO amp depth */
    memcpy(d + 145, name, 10); /* every layer name has at least ten letters */
    d[155] = 63;
}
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
    for (unsigned part = 0; part < D8_NUM; ++part) kv(p, part, 0, 0); /* only A and B sound */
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
    unsigned alt = (layer == 1 || layer == 3) && flag, tie = !layer || (layer == 4 && flag);
    unsigned cell = (layer ? 0U : chords[flag]) | k[4] << 5 | tie << 12;
    if (!period) period = 64;
    memset(p, 0, sizeof *p);
    memset(s, 0, 64 * sizeof *s);
    p->type = (uint8_t)type; p->modified = 1; p->volume = k[2];
    p->controls.envelope[2] = 100; p->controls.mono = layer != 0;
    p->sequence_pages = 1; /* 16 steps */
    if (type == GROOVE_DX7) voice(p->data, h->v, hyp_name(layer));
    else if (kit) drums(p, h->v);
    else if (type == GROOVE_303) {
        static const uint8_t tail[6] = {64, 110, 0, 0, 10, 7}; /* tune, volume, -, -, slide, accent decay */
        memcpy(p->data, h->v, 6); memcpy(p->data + 6, tail, 6);
        p->data[BASS303_DRIVE] = h->v[6]; p->data[BASS303_DRVTYPE] = h->v[7];
        p->program = h->v[5]; /* the 303 program is its wave */
    } else memcpy(p->data, h->v, 4);
    p->data[209] = k[3];
    for (unsigned i = 0; i < 64; ++i) {
        unsigned at = i % period;
        if (at >= 16 || !((mask >> at) & 1U)) continue;
        unsigned n = (notes >> (4U * (hit++ & 3U))) & 15U, r = noise(i + 64U * index + 1024U * layer);
        if (n == X) continue;
        int v = (at ? (i & 3U) ? 84 : 100 : 112) + (int)(r & 15U) - 8;
        if (alt) v -= layer == 3 ? (int)(i & 1U) * 40 : (i & 3U) ? 30 : -10; /* ghosts / kick over toms */
        /* INDUSTRIAL GHOST and SIGNAL ERROR: some hits play 4/8..7/8 of the time. */
        unsigned chance = layer >= 6 && r >= 22 ? 4U + (r & 3U) : 0U;
        for (unsigned j = i, last = layer == 7 && r < 7 ? i + 1U + (r < 3) : i; j <= last && j < 64; ++j, v -= 28) {
            /* SIGNAL ERROR ratchets: one or two quieter repeats; a later hit overwrites. */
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

/* ---- Factory projects: sixteen unsettling hypnotic sets ----------------- */
/* Each set has a tempo, a name from two words, and shifts DARK MATTER and
 * HYPNOTIC LOOP against the A minor floor: +1 is the Phrygian half step, +6
 * the tritone, -1 a sour leading tone. Layer presets follow a fixed walk, so
 * every set differs on every track. */
enum { BLACK, PULSE, STATIC, NERVE, HOLLOW, CELL, DREAD, RUST, ALARM, GHOST, VOID, HUSH };
static const char words[12][7] = {"BLACK", "PULSE", "STATIC", "NERVE", "HOLLOW", "CELL",
                                   "DREAD", "RUST", "ALARM", "GHOST", "VOID", "HUSH"};
struct set { uint8_t tempo, name, shift; }; /* tempo: bpm - 126 | swing / 2 << 4 */
#define SHIFT(a, s) (uint8_t)(((a) & 15) | ((s) & 15) << 4)
static const struct set sets[GROOVE_FACTORY_PROJECTS] = {
    {6, BLACK << 4 | PULSE, SHIFT(1, 0)},   {42, STATIC << 4 | NERVE, SHIFT(0, 6)},
    {2, HOLLOW << 4 | CELL, SHIFT(6, 1)},   {56, DREAD << 4 | PULSE, SHIFT(-1, 0)},
    {12, RUST << 4 | ALARM, SHIFT(1, 1)},   {32, GHOST << 4 | STATIC, SHIFT(0, -1)},
    {4, VOID << 4 | NERVE, SHIFT(6, 6)},    {49, HUSH << 4 | ALARM, SHIFT(1, 6)},
    {9, BLACK << 4 | CELL, SHIFT(-1, 1)},   {37, HOLLOW << 4 | DREAD, SHIFT(6, 0)},
    {11, RUST << 4 | GHOST, SHIFT(0, 1)},   {55, CELL << 4 | ALARM, SHIFT(1, -2)},
    {3, STATIC << 4 | HUSH, SHIFT(-1, 6)},  {40, GHOST << 4 | PULSE, SHIFT(6, 1)},
    {14, DREAD << 4 | VOID, SHIFT(1, 1)},   {50, HOLLOW << 4 | RUST, SHIFT(-1, -1)}};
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
        if (t != 0 && t != 5) continue;
        /* Signed nibble: DARK MATTER low, HYPNOTIC LOOP high. */
        int shift = (int)((set->shift >> (t ? 4U : 0U)) & 15U);
        if (shift > 7) shift -= 16;
        for (unsigned i = 0; i < 64; ++i)
            if (p->step[t][i].velocity) p->step[t][i].note = (uint8_t)(p->step[t][i].note + shift);
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
