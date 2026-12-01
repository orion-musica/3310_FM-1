/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * HYPNOTIC MIKE - ARRANGE page for FM1 Open (monochrome LCD edition of HASTA LA VISTA).
 *
 * Included once by screen.c, after its drawing helpers and before
 * apply_controls(). Everything here runs on the control task and only uses
 * the public instrument API (instrument.h); the closed engine keeps playing
 * the notes, so timing stays sample accurate.
 *
 * Knobs on the ARRANGE page:
 *   SELECT    track (= layer) 1..8
 *   PRESETS   layer preset: sound and pattern of the selected layer
 *   ALGORITHM track length 16/32/48/64
 *   HOME+K1   mode LIVE / RHYTHM / GROOVE / SPACE (a short HOME tap: PIANO ROLL)
 *   K1..K4    the mode's four parameters; K1 is a live master effect
 * RHYTHM, GROOVE, SPACE: hold EDIT, turn K1..K4 to pick parameters, release EDIT to keep
 * the new map, EDIT+PLAY to cancel. A short EDIT tap opens the sound editor.
 */
#include "hypno.h"
#include "audio_output.h"

enum { HLV_LIVE, HLV_RHYTHM, HLV_GROOVE, HLV_SPACE, HLV_MODES };
enum {
    HLV_P_HITS, HLV_P_ROTATE, HLV_P_ACCENT,
    HLV_P_GATE, HLV_P_SWING, HLV_P_CHANCE,
    HLV_P_CUTOFF, HLV_P_TONE, HLV_P_PUNCH,
    HLV_P_THROW, HLV_P_REVERB, HLV_P_VOLUME,
    HLV_P_RUMBLE, HLV_P_CRUSH, HLV_P_FILTER, HLV_P_BPM, /* live: master FX and tempo */
    HLV_PARAMS
};
enum { HLV_NOTE_MODE, HLV_NOTE_SAVED, HLV_NOTE_CANCEL, HLV_NOTE_USER_ONLY, HLV_NOTE_PRESET };
#define HLV_ORIG 0xffU
#define HLV_RED 0x4287U /* HYPNOTIC MIKE: one ink */
#define HLV_DARK_RED 0x8531U
#define HLV_GREY 0x4287U
#define HLV_OFF 0x8531U

static const char *const hlv_param_names[HLV_PARAMS] = {
    "HITS", "ROTATE", "ACCENT", "GATE", "SWING", "CHANCE",
    "CUTOFF", "TONE ONE", "PUNCH", "THROW", "REVERB", "VOLUME", "RUMBLE", "CRUSH", "LO/HI ALL", "BPM"};
static const char *const hlv_mode_names[HLV_MODES] = {"LIVE", "RHYTHM", "GROOVE", "SPACE"};
/* HYPNOTIC MIKE: every mode uses the LCD ink; the mode chip names the mode. */
static const uint16_t hlv_mode_colors[HLV_MODES] = {HLV_RED, HLV_RED, HLV_RED, HLV_RED};
/* LIVE: master effects and tempo. GROOVE keeps the LO/HI ALL
 * filter on K1; EDIT-held remaps RHYTHM, GROOVE and SPACE (hlv_maps). */
static const uint8_t hlv_factory_map[HLV_MODES][4] = {
    {HLV_P_RUMBLE, HLV_P_CRUSH, HLV_P_FILTER, HLV_P_BPM},
    {HLV_P_ACCENT, HLV_P_HITS, HLV_P_ROTATE, HLV_P_CHANCE},
    {HLV_P_FILTER, HLV_P_GATE, HLV_P_SWING, HLV_P_CHANCE},
    {HLV_P_TONE, HLV_P_CUTOFF, HLV_P_PUNCH, HLV_P_THROW}};
/* LO/HI ALL one-pole coefficients (Q12) at 15 points: left of zero a low
 * cut from 25 Hz to 1.6 kHz, right of zero a high cut from 16 kHz to 200 Hz. */
static const uint16_t hlv_cut_table[2][15] = {
    {15, 20, 26, 35, 48, 64, 86, 115, 154, 206, 275, 366, 484, 638, 835},
    {3677, 3323, 2886, 2416, 1962, 1553, 1205, 921, 696, 522, 389, 288, 213, 157, 115}};
static uint8_t hlv_fx[2]; /* RUMBLE, CRUSH 0..100 */
static int8_t hlv_filter; /* -100 low cut .. +100 high cut */
/* Three-letter layer tags for the rows. */
static const char hlv_tags[8][4] = {"DRK", "SUB", "PRC", "GLT", "ACD", "DRN", "SHK", "WOD"};

static unsigned hlv_mode;
static uint8_t hlv_maps[HLV_MODES][4], hlv_pending[4], hlv_preset[GROOVE_TRACKS], hlv_bars_dirty;
static unsigned hlv_edit_down, hlv_edit_used, hlv_edit_knob, hlv_home_down, hlv_home_used;
/* PIANO ROLL (a short HOME tap): the selected track's 16 steps by 11 rows,
 * drum parts or semitones from the lowest note. ALGORITHM moves the row,
 * the 16 white keys toggle steps on it. It shows the playing section. */
static uint8_t hlv_roll, hlv_row, hlv_sec, hlv_low;
static int8_t hlv_oct;
static unsigned hlv_note_kind;
static uint32_t hlv_note_at;
static uint32_t hlv_seed;

/* Rhythm generator state. The base is the user's own pattern, captured the
 * first time a neutral track is touched; HITS/ROTATE always derive
 * from it, so returning every knob to neutral restores the original notes. */
static struct groove_step hlv_base[GROOVE_TRACKS][GROOVE_STEPS];
static struct groove_step hlv_out[GROOVE_STEPS], hlv_scratch[GROOVE_STEPS];
static uint8_t hlv_based[GROOVE_TRACKS], hlv_lane[GROOVE_TRACKS];
static uint8_t hlv_hits[GROOVE_TRACKS], hlv_rot[GROOVE_TRACKS], hlv_acc[GROOVE_TRACKS];
/* DX7 carriers per algorithm, bit n = operator n+1. TONE ONE moves the others. */
static const uint8_t hlv_carriers[32] = {5, 5, 9, 9, 21, 21, 5, 5, 5, 9, 9, 5, 5, 5, 5, 1, 1, 1, 25, 11, 27, 29, 27, 31, 31, 11, 11, 37, 23, 39, 31, 63};
static int8_t hlv_cut[GROOVE_TRACKS], hlv_tone[GROOVE_TRACKS];
static uint8_t hlv_tone_ops[GROOVE_TRACKS];
static uint8_t hlv_chance[GROOVE_TRACKS], hlv_gate[GROOVE_TRACKS];

/* THROW raises the delay send while the knob moves and returns it after. */
static uint8_t hlv_throw_amount[GROOVE_TRACKS], hlv_throw_base[GROOVE_TRACKS], hlv_throw_on[GROOVE_TRACKS];
static uint32_t hlv_throw_until[GROOVE_TRACKS];
static uint8_t hlv_patch[156];

static void hlv_init(void)
{
    /* Called once at start; everything not set here starts at zero. */
    memcpy(hlv_maps, hlv_factory_map, sizeof hlv_maps);
    memset(hlv_preset, 0xff, sizeof hlv_preset);
    hlv_edit_knob = 4;
    hlv_seed = 0x48c27a13U;
    memset(hlv_hits, HLV_ORIG, sizeof hlv_hits);
    memset(hlv_chance, 8, sizeof hlv_chance);
    memset(hlv_gate, 8, sizeof hlv_gate);
}
static unsigned hlv_rand(void)
{
    hlv_seed ^= hlv_seed << 13;
    hlv_seed ^= hlv_seed >> 17;
    hlv_seed ^= hlv_seed << 5;
    return hlv_seed;
}
static void hlv_note(unsigned kind, uint32_t now)
{
    hlv_note_kind = kind;
    hlv_note_at = now ? now : 1U;
}
static const uint8_t *hlv_map(void)
{
    return hlv_edit_down && hlv_mode ? hlv_pending : hlv_maps[hlv_mode];
}

/* ---- Rhythm generator: HITS, ROTATE ------------------------------------ */
static unsigned hlv_is_hit(unsigned t, const struct groove_step *cell)
{
    if (groove_pad_count(t)) return (cell->drums >> hlv_lane[t]) & 1U;
    return cell->velocity != 0;
}
static unsigned hlv_neutral(unsigned t)
{
    return hlv_hits[t] == HLV_ORIG && !hlv_rot[t] && !hlv_acc[t];
}
static void hlv_snapshot(unsigned t)
{
    groove_sequence_read(t, 0, hlv_base[t], GROOVE_STEPS);
    hlv_lane[t] = (uint8_t)(t == track && groove_pad_count(t) ? drum : 0);
    hlv_based[t] = 1;
}
static unsigned hlv_length(unsigned t)
{
    unsigned length = groove_sequence_length(t);
    return length && length <= GROOVE_STEPS ? length : 16U;
}
static unsigned hlv_base_hits(unsigned t)
{
    unsigned n = 0, length = hlv_length(t);
    if (!hlv_based[t]) {
        struct groove_view v = {0};
        groove_get_view(t, 0, &v);
        for (unsigned s = 0; s < length; ++s) n += (unsigned)((v.active_steps >> s) & 1U);
        return n;
    }
    for (unsigned s = 0; s < length; ++s) n += hlv_is_hit(t, &hlv_base[t][s]);
    return n;
}
/* Euclidean spread of hits over the track length, then rotation. */
static void hlv_generate(unsigned t)
{
    unsigned length = hlv_length(t), drums = groove_pad_count(t) != 0;
    uint16_t bit = (uint16_t)(1U << hlv_lane[t]);
    memcpy(hlv_out, hlv_base[t], sizeof hlv_out);
    if (hlv_hits[t] != HLV_ORIG) {
        unsigned found = 0, used = 0, hits = hlv_hits[t] > length ? length : hlv_hits[t];
        for (unsigned s = 0; s < length; ++s)
            if (hlv_is_hit(t, &hlv_base[t][s])) hlv_scratch[found++] = hlv_base[t][s];
        for (unsigned s = 0; s < length; ++s) {
            unsigned on = (s * hits) % length < hits;
            if (drums) {
                if (on) hlv_out[s].drums = (uint16_t)(hlv_out[s].drums | bit);
                else hlv_out[s].drums = (uint16_t)(hlv_out[s].drums & ~bit);
            } else if (on) {
                if (found) hlv_out[s] = hlv_scratch[used++ % found];
                else {
                    hlv_out[s].note = (uint8_t)(t == track && selected_note < 128 ? selected_note : 60);
                    hlv_out[s].velocity = 100;
                    hlv_out[s].drums = 0;
                }
            } else hlv_out[s].velocity = 0;
        }
    }
    if (hlv_rot[t] % length) {
        memcpy(hlv_scratch, hlv_out, sizeof hlv_scratch);
        for (unsigned s = 0; s < length; ++s) hlv_out[(s + hlv_rot[t]) % length] = hlv_scratch[s];
    }
    /* ACCENT: louder on the quarter notes, softer in between, fixed to the grid. */
    for (unsigned s = 0, a = hlv_acc[t]; a && s < length; ++s) {
        int v = hlv_out[s].velocity;
        if (v) hlv_out[s].velocity = (uint8_t)clamp(s % 4U ? v - v * (int)a / 12 : v + (int)a * 5, 1, 127);
    }
}
static void hlv_set_hit(unsigned t, struct groove_step *cell, unsigned on)
{
    if (groove_pad_count(t)) {
        uint16_t bit = (uint16_t)(1U << hlv_lane[t]);
        cell->drums = (uint16_t)(on ? cell->drums | bit : cell->drums & ~bit);
    } else if (!on) cell->velocity = 0;
    else if (!cell->velocity) cell->velocity = 100;
}
static void hlv_apply(unsigned t)
{
    if (!hlv_based[t]) hlv_snapshot(t);
    hlv_generate(t);
    groove_sequence_replace(t, 0, hlv_out, hlv_length(t));
}
/* The first touch of a neutral track captures the user's latest edits. */
static void hlv_rhythm_touch(unsigned t)
{
    if (hlv_neutral(t)) hlv_snapshot(t);
}

/* ---- Step settings: GATE (setting 1) and CHANCE (setting 2) ------------- */
static void hlv_step_settings(unsigned t, unsigned setting, unsigned target)
{
    struct groove_view v = {0};
    groove_get_view(t, 0, &v);
    unsigned length = hlv_length(t);
    for (unsigned s = 0; s < length; ++s) {
        if (!((v.active_steps >> s) & 1U)) continue;
        int current = (int)groove_step_setting(t, s, setting);
        if (current != (int)target) groove_step_setting_edit(t, s, setting, (int)target - current);
    }
}

/* ---- Parameter knobs ---------------------------------------------------- */
static void hlv_param_turn(unsigned p, int delta, uint32_t now)
{
    unsigned t = track, length = hlv_length(t);
    int step = delta > 0 ? 1 : -1;
    switch (p) {
    case HLV_P_HITS: {
        hlv_rhythm_touch(t);
        /* Left past zero returns to ORIG, the user's own pattern; ORIG is the left end. */
        if (hlv_hits[t] == HLV_ORIG && delta < 0) break;
        int hits = (hlv_hits[t] == HLV_ORIG ? (int)hlv_base_hits(t) : (int)hlv_hits[t]) + delta;
        hlv_hits[t] = hits < 0 ? (uint8_t)HLV_ORIG : (uint8_t)clamp(hits, 0, (int)length);
        hlv_apply(t);
        break;
    }
    case HLV_P_ACCENT:
        hlv_rhythm_touch(t);
        hlv_acc[t] = (uint8_t)clamp(hlv_acc[t] + step, 0, 8);
        hlv_apply(t);
        break;
    case HLV_P_ROTATE:
        hlv_rhythm_touch(t);
        hlv_rot[t] = (uint8_t)(((int)hlv_rot[t] + delta % (int)length + (int)length) % (int)length);
        hlv_apply(t);
        break;
    case HLV_P_GATE:
        if (groove_pad_count(t)) { notice = "MELODIC ONLY"; notice_until = now + 1500U; break; }
        hlv_gate[t] = (uint8_t)clamp(hlv_gate[t] + step, 1, 15);
        hlv_step_settings(t, 1, hlv_gate[t]);
        break;
    case HLV_P_SWING:
        groove_sequence_setting_edit(0, delta);
        break;
    case HLV_P_CHANCE:
        hlv_chance[t] = (uint8_t)clamp(hlv_chance[t] + step, 1, 8);
        hlv_step_settings(t, 2, hlv_chance[t] == 8 ? 0U : hlv_chance[t]);
        break;
    case HLV_P_TONE: {
        /* TONE ONE: darker or brighter with the layer's own controls, -8 .. +8. */
        int next = clamp(hlv_tone[t] + step, -8, 8), d = next - hlv_tone[t];
        unsigned type = groove_source_type(t);
        if (type == GROOVE_PSG) { notice = "NOT ON PSG"; notice_until = now + 1500U; break; }
        if (!d) break;
        hlv_tone[t] = (int8_t)next;
        if (type == GROOVE_303) groove_control_edit(t, 0, 0, 6 * d);          /* filter cutoff */
        else if (type == GROOVE_808) /* kick and snare: Tone; the other parts have none, so Tune */
            for (unsigned part = 0; part < 11; ++part) groove_tone_edit(t, part, part == 8 || part == 9 ? 2 : 1, (part < 2 ? 5 : 4) * d);
        else if (type == GROOVE_DX7) {                                        /* modulator levels */
            struct groove_fm_controls c;
            if (groove_fm_copy(t, hlv_patch, &c)) break;
            /* The modulators that sound when TONE leaves 0; a silent one stays silent. */
            if (next == d) {
                hlv_tone_ops[t] = 0;
                for (unsigned op = 0; op < 6; ++op)
                    if (!((hlv_carriers[hlv_patch[134] & 31U] >> op) & 1U) && hlv_patch[(5U - op) * 21U + 16U])
                        hlv_tone_ops[t] |= (uint8_t)(1U << op);
            }
            for (unsigned op = 0; op < 6; ++op)
                if ((hlv_tone_ops[t] >> op) & 1U) groove_fm_edit(t, (5U - op) * 21U + 16U, 3 * d);
        }
        break;
    }
    case HLV_P_CUTOFF:
        groove_control_edit(t, 0, 0, delta); /* 303 cutoff; no effect on other engines */
        hlv_cut[t] = (int8_t)clamp(hlv_cut[t] + delta, -99, 99);
        break;
    case HLV_P_PUNCH: {
        if (groove_source_type(t) != GROOVE_DX7) { notice = "DX7 ONLY"; notice_until = now + 1500U; break; }
        struct groove_fm_controls controls;
        memset(&controls, 0, sizeof controls);
        if (!groove_fm_copy(t, hlv_patch, &controls) && !controls.enabled) groove_adsr_enable(t, 1);
        groove_adsr_edit(t, 1, delta);
        break;
    }
    case HLV_P_THROW: {
        uint8_t sends[2];
        groove_sends_get(t, sends);
        if (!hlv_throw_on[t]) { hlv_throw_base[t] = sends[1]; hlv_throw_on[t] = 1; }
        hlv_throw_amount[t] = (uint8_t)clamp((int)hlv_throw_amount[t] + step, 0, 15);
        int target = hlv_throw_amount[t] > hlv_throw_base[t] ? hlv_throw_amount[t] : hlv_throw_base[t];
        if (target != sends[1]) groove_sends_edit(t, 1, target - (int)sends[1]);
        hlv_throw_until[t] = now + 1500U;
        break;
    }
    case HLV_P_REVERB:
        groove_sends_edit(t, 0, step);
        break;
    case HLV_P_VOLUME:
        groove_control_edit(t, 0, delta, 0);
        break;
    case HLV_P_BPM:
        groove_tempo_edit(delta);
        break;
    case HLV_P_FILTER: {
        /* Live and global, not saved. Coefficients interpolate the table. */
        int f = hlv_filter = (int8_t)clamp(hlv_filter + delta, -100, 100), v = f < 0 ? -f : f;
        unsigned q = v ? (unsigned)(v - 1) * 896U / 99U : 0, i = q >> 6;
        const uint16_t *table = hlv_cut_table[f > 0];
        int a = table[i] + (i < 14 ? ((int)table[i + 1] - (int)table[i]) * (int)(q & 63U) / 64 : 0);
        fm1_cut[0] = (uint16_t)(f < 0 ? a : 0);
        fm1_cut[1] = (uint16_t)(f > 0 ? a : 0);
        break;
    }
    default: { /* RUMBLE, CRUSH */
        unsigned k = p - HLV_P_RUMBLE;
        hlv_fx[k] = (uint8_t)clamp(hlv_fx[k] + delta, 0, 100);
        fm1_fx[k] = (uint8_t)(k ? (hlv_fx[k] * 15U + 50U) / 100U : hlv_fx[k]);
        break;
    }
    }
}
static void hlv_param_value(unsigned p, const struct groove_view *v, char out[12])
{
    unsigned t = track, type = groove_source_type(t);
    int value = 0, pct = -1; /* pct: value is shown with % */
    const char *word = 0;
    switch (p) {
    case HLV_P_HITS:
        if (hlv_hits[t] == HLV_ORIG) word = "ORIG";
        else value = hlv_hits[t];
        break;
    case HLV_P_ROTATE: value = hlv_rot[t]; break;
    case HLV_P_ACCENT: value = hlv_acc[t]; if (!value) word = "OFF"; break;
    case HLV_P_GATE:
        if (groove_pad_count(t)) word = "--";
        else pct = hlv_gate[t] == 15 ? 100 : (hlv_gate[t] * 100 + 8) / 16;
        break;
    case HLV_P_SWING: pct = (int)groove_sequence_setting(0); break;
    case HLV_P_CHANCE: pct = (hlv_chance[t] * 100 + 4) / 8; break;
    case HLV_P_CUTOFF: value = hlv_cut[t]; break;
    case HLV_P_TONE: value = hlv_tone[t]; if (type == GROOVE_PSG) word = "--"; break;
    case HLV_P_PUNCH: {
        struct groove_fm_controls controls;
        memset(&controls, 0, sizeof controls);
        if (type != GROOVE_DX7) word = "--";
        else if (groove_fm_copy(t, hlv_patch, &controls) || !controls.enabled) word = "PATCH";
        else value = controls.envelope[1];
        break;
    }
    case HLV_P_THROW:
        if (!hlv_throw_amount[t]) word = "OFF";
        else pct = (hlv_throw_amount[t] * 100 + 7) / 15;
        break;
    case HLV_P_REVERB: {
        uint8_t sends[2];
        groove_sends_get(t, sends);
        pct = (sends[0] * 100 + 7) / 15;
        break;
    }
    case HLV_P_VOLUME: value = v->volume; break;
    case HLV_P_BPM:
        if (v->clock_mode && !v->tempo) word = "EXT";
        else value = v->tempo;
        break;
    case HLV_P_FILTER:
        value = hlv_filter;
        if (!value) word = "OFF";
        break;
    default:
        pct = hlv_fx[p - HLV_P_RUMBLE];
        if (!pct) word = "OFF";
        break;
    }
    if (word) { strcpy(out, word); return; }
    if (pct >= 0) { decimal(out, pct, 1); strcat(out, "%"); return; }
    out[0] = 0;
    if (value > 0 && p != HLV_P_HITS && p != HLV_P_ACCENT && p != HLV_P_VOLUME && p != HLV_P_PUNCH && p != HLV_P_BPM) strcpy(out, "+");
    decimal(out + strlen(out), value, 1);
}

/* ---- Controls ----------------------------------------------------------- */
/* Runs early in apply_controls so EDIT/PLAY are not taken by other gestures.
 * Returns 1 when the event was consumed. */
static int hlv_edit_gesture(const struct fm1_controls *c, uint32_t pressed, uint32_t now,
                            unsigned *play_handled)
{
    if (page != HLV) { hlv_edit_down = 0; return 0; }
    if (!hlv_edit_down) {
        if (!(pressed & BUTTON(EDIT)) || (c->buttons & ~BUTTON(EDIT))) return 0;
        hlv_edit_down = 1;
        hlv_edit_used = 0;
        hlv_edit_knob = 4;
        memcpy(hlv_pending, hlv_maps[hlv_mode], sizeof hlv_pending);
        return 1;
    }
    if (pressed & BUTTON(PLAY)) {
        *play_handled = 1;
        hlv_edit_down = 0;
        hlv_edit_knob = 4;
        if (hlv_mode) hlv_note(HLV_NOTE_CANCEL, now);
        return 1;
    }
    if (!(c->buttons & BUTTON(EDIT))) {
        hlv_edit_down = 0;
        hlv_edit_knob = 4;
        if (hlv_edit_used) {
            if (hlv_mode) {
                memcpy(hlv_maps[hlv_mode], hlv_pending, 4);
                hlv_note(HLV_NOTE_SAVED, now);
            }
            return 1;
        }
        /* A short tap keeps the original EDIT meaning: open the sound editor. */
        unsigned edit = groove_source_type(track) == GROOVE_DX7 ? FM_QUICK : TONE_EDIT;
        page = edit;
        advanced_edit = 0;
        if (page == TONE_EDIT) tone_pages[track][tone_slot()] = 0;
        if (page == TONE_EDIT && groove_pad_count(track)) drum_parts[track] = (uint8_t)drum;
        return 1;
    }
    for (unsigned i = 0; i < 4; ++i) {
        int delta = c->encoders[2 + i];
        if (!delta) continue;
        hlv_edit_used = 1;
        if (!hlv_mode) { hlv_note(HLV_NOTE_USER_ONLY, now); continue; } /* LIVE stays fixed */
        int next = clamp((int)hlv_pending[i] + (delta > 0 ? 1 : -1), 0, HLV_PARAMS - 1);
        for (unsigned j = 0; j < 4; ++j)
            if (j != i && hlv_pending[j] == (uint8_t)next) hlv_pending[j] = hlv_pending[i];
        hlv_pending[i] = (uint8_t)next;
        hlv_edit_knob = i;
    }
    return 1;
}
/* HOME held on ARRANGE shows the mode slider and K1 moves it. Projects and
 * presets are in the SAVE menu. Other HOME combinations keep their meaning.
 * Runs before the panel shortcuts; returns 1 when the event was consumed. */
static int hlv_home_gesture(const struct fm1_controls *c, uint32_t pressed, uint32_t now)
{
    if (page != HLV) { hlv_home_down = 0; return 0; }
    if (!hlv_home_down) {
        if (!(pressed & BUTTON(HOME)) || (c->buttons & ~BUTTON(HOME))) return 0;
        hlv_home_down = 1;
        hlv_home_used = 0;
        return 1;
    }
    if (!(c->buttons & BUTTON(HOME))) {
        hlv_home_down = 0;
        if (!hlv_home_used) { hlv_roll ^= 1U; memset(cache->hlv, 0xff, sizeof cache->hlv); }
        return 1;
    }
    if (c->encoders[2]) {
        hlv_home_used = 1;
        unsigned mode = (unsigned)clamp((int)hlv_mode + c->encoders[2], 0, HLV_MODES - 1);
        if (mode != hlv_mode) { hlv_mode = mode; hlv_note(HLV_NOTE_MODE, now); }
        return 1;
    }
    if ((c->buttons & ~BUTTON(HOME)) || encoder_active(c->encoders)) hlv_home_used = 1;
    return 0;
}
/* PRESETS: the next preset of this track's layer, built into the scratch
 * project and applied to this track only (sound, pattern, length; undoable). */
static void hlv_layer_preset(unsigned t, int delta, uint32_t now)
{
    int n = (int)hyp_count(t), i = hlv_preset[t] == 0xffU ? (delta > 0 ? -1 : 0) : hlv_preset[t];
    i = ((i + delta) % n + n) % n;
    struct groove_project *p = groove_project_scratch();
    int r = groove_project_capture(p);
    if (!r) {
        hyp_build(t, (unsigned)i, &p->preset[t], p->step[t]);
        r = groove_timbre_apply(t, p);
    }
    if (r) { notice = r == GROOVE_PROJECT_MEMORY ? "NO MEMORY" : "FAILED"; notice_until = now + 1500U; return; }
    unsigned pages = p->preset[t].sequence_pages;
    groove_sequence_length_set(t, pages ? pages * 16U : 64U);
    hlv_preset[t] = (uint8_t)i;
    hlv_based[t] = 0; hlv_hits[t] = HLV_ORIG; hlv_rot[t] = hlv_acc[t] = 0; hlv_cut[t] = hlv_tone[t] = 0;
    hlv_chance[t] = hlv_gate[t] = 8;
    hlv_note(HLV_NOTE_PRESET, now);
}
/* OCT- mutes the selected layer, OCT+ brings it back; both together leave
 * only the selected layer playing. */
/* OCT- tap: mute the selected layer (tap again: back). OCT+ tap: mute all but
 * the selected one (tap again: all back). Held longer than 0.4 s, either one
 * only lasts while held. OCT- and OCT+ held together: everything quiet while
 * held. The wanted mask is kept here and pushed to the engine for 0.4 s after
 * every change, so a late or missed toggle is corrected. */
static uint8_t hlv_latch, hlv_want, hlv_held, hlv_both;
static uint32_t hlv_oct_ms, hlv_sync_until, hlv_sync_at;
static unsigned hlv_engine_mask(void)
{
    unsigned m = 0;
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) { struct groove_view v; groove_get_view(t, 0, &v); m |= (unsigned)v.muted << t; }
    return m;
}
static void hlv_mute(uint32_t pressed, uint32_t held, uint32_t now)
{
    const unsigned down = BUTTON(OCT_DOWN), up = BUTTON(OCT_UP), both = down | up, sel = 1U << track;
    if (hlv_roll) { /* PIANO ROLL: OCT moves the view an octave */
        hlv_oct = (int8_t)clamp(hlv_oct + !!(pressed & up) - !!(pressed & down), -4, 4);
        return;
    }
    unsigned h = held & both;
    if (h && !hlv_held) { hlv_latch = (uint8_t)hlv_engine_mask(); hlv_oct_ms = now; hlv_both = 0; }
    if (h == both) hlv_both = 1;
    if (!h && hlv_held && !hlv_both && now - hlv_oct_ms < 400U)
        hlv_latch = (uint8_t)(hlv_held == down ? hlv_latch ^ sel : hlv_latch == (uint8_t)~sel ? 0 : ~sel);
    hlv_held = (uint8_t)h;
    unsigned want = h == both ? 0xffU : h == down ? hlv_latch | sel : h == up ? hlv_latch | (~sel & 0xffU) : hlv_latch;
    if (want != hlv_want) { hlv_want = (uint8_t)want; hlv_sync_until = now + 400U; }
    /* At most every 40 ms, so a toggle the engine has not shown yet is not repeated. */
    if ((int32_t)(hlv_sync_until - now) > 0 && now - hlv_sync_at >= 40U) {
        hlv_sync_at = now;
        unsigned diff = hlv_engine_mask() ^ hlv_want;
        for (unsigned t = 0; t < GROOVE_TRACKS; ++t) if ((diff >> t) & 1U) groove_mix_toggle(t, 0);
    }
}
static void hlv_controls(const struct fm1_controls *c, uint32_t key_down, uint32_t now)
{
    select_track(c->encoders[0]);
    if (hlv_roll) {
        hlv_row = (uint8_t)clamp((int)hlv_row + c->encoders[1], 0, 10);
        for (unsigned i = 0; i < 16; ++i)
            if (key_down & (1U << white_keys[i])) {
                struct groove_step s;
                unsigned at = hlv_sec * 16U + i, pitch = hlv_low + 10U - hlv_row;
                groove_sequence_read(track, at, &s, 1);
                if (groove_pad_count(track)) {
                    s.drums ^= (uint16_t)(1U << hlv_row);
                    s.velocity = s.drums ? 100 : 0;
                } else if (s.velocity && s.note == pitch) s.velocity = 0;
                else { s.note = (uint8_t)pitch; s.velocity = 100; }
                groove_sequence_replace(track, at, &s, 1);
            }
    } else if (c->encoders[1]) {
        sequence_length_adjust(c->encoders[1]);
        if (!hlv_neutral(track)) hlv_apply(track);
    }
    if (c->encoders[6]) hlv_layer_preset(track, c->encoders[6] > 0 ? 1 : -1, now);
    const uint8_t *map = hlv_map();
    for (unsigned i = 0; i < 4; ++i)
        if (c->encoders[2 + i])
            hlv_param_turn(map[i], fm_encoder_delta(2 + i, c->encoders[2 + i]), now);
}
/* THROW release. */
static void hlv_poll(uint32_t now)
{
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        if (hlv_throw_on[t] && (int32_t)(now - hlv_throw_until[t]) >= 0) {
            uint8_t sends[2];
            groove_sends_get(t, sends);
            if (sends[1] != hlv_throw_base[t]) groove_sends_edit(t, 1, (int)hlv_throw_base[t] - (int)sends[1]);
            hlv_throw_on[t] = 0;
            hlv_throw_amount[t] = 0;
        }
    }
}

/* ---- SAVE menu ---------------------------------------------------------- */
/* 1 SAVE PROJECT, 2 LOAD SAVED (user slots), 3 LOAD TEMPLATE (the sixteen
 * HYPNOTIC sets), 4 NEW PROJECT (YES / NO first). SELECT, K1 or PRESETS move,
 * keys 1-4 pick, SAVE opens, HOME goes back. */
static unsigned hlv_menu_item, hlv_menu_confirm;
static void hlv_menu_controls(uint32_t pressed, uint32_t key_down, uint32_t now, int move)
{
    blocked_keys |= key_down; /* a menu key must not also play a note */
    unsigned ok = (pressed & BUTTON(SAVE)) != 0, no = 0;
    for (unsigned i = 0; i < 4; ++i)
        if (key_down & (1U << white_keys[i])) {
            if (hlv_menu_confirm) { ok = i == 0; no = i != 0; }
            else { hlv_menu_item = i; ok = 1; }
        }
    if (hlv_menu_confirm) {
        if (no || move) { hlv_menu_confirm = 0; return; }
        if (!ok || !release_keys()) return;
        hlv_menu_confirm = 0;
        int r = groove_project_new();
        notice = r ? "FAILED" : "NEW PROJECT"; notice_until = now + 2000U;
        if (!r) { preset_loaded = 0; memset(hlv_preset, 0xff, sizeof hlv_preset); memset(hlv_based, 0, sizeof hlv_based); }
        page = music_page = HLV;
        return;
    }
    if (move) hlv_menu_item = (unsigned)clamp((int)hlv_menu_item + move, 0, 3);
    if (!ok) return;
    if (!hlv_menu_item) {
        project_return = HLV; page = PROJECT; project_result = 0;
        project_reload = project_operation = 0;
        project_slot = groove_project_slot(); project_factory = name_cursor = 0;
        project_refresh();
    } else if (hlv_menu_item < 3) {
        preset_bank = hlv_menu_item - 1U;
        preset_slot = preset_bank ? (preset_current_bank ? preset_current_slot : 0) : groove_project_slot();
        project_result = 0; preset_refresh(); page = PRESET_BROWSER;
    } else hlv_menu_confirm = 1;
}
static void hlv_menu_draw(void)
{
    char name[13];
    groove_project_name(name);
    uint32_t sig = signature(hlv_menu_item | (hlv_menu_confirm << 2), name, 12);
    if (cache->hlv[0] == sig) return;
    cache->hlv[0] = sig;
    paint_fill(0, 0, 240, 240, BACK);
    text(6, 8, "PROJECT", 2, TEXT, BACK);
    text(6, 32, name, 1, DIM, BACK);
    paint_fill(0, 44, 240, 2, TEXT);
    if (hlv_menu_confirm) {
        paint_fill(10, 60, 220, 70, TEXT);
        text(22, 72, "SAVED SLOTS STAY", 1, BACK, TEXT);
        text(22, 92, "NEW PROJECT?", 2, BACK, TEXT);
        frame(10, 144, 104, 40, TEXT); frame(126, 144, 104, 40, TEXT);
        paint_fill(13, 147, 98, 34, TEXT);
        text(44, 156, "YES", 2, BACK, TEXT);
        text(164, 156, "NO", 2, TEXT, BACK);
        text(6, 224, "KEY1/SAVE YES  KEY2/HOME NO", 1, DIM, BACK);
        return;
    }
    static const char *const items[4] = {"SAVE PROJECT", "LOAD SAVED", "LOAD TEMPLATE", "NEW PROJECT"};
    for (unsigned i = 0; i < 4; ++i) {
        unsigned y = 54 + i * 38, on = i == hlv_menu_item;
        paint_fill(6, y, 228, 32, on ? TEXT : PANEL);
        number(14, y + 9, (int)i + 1, 1, 2, on ? BACK : DIM, on ? TEXT : PANEL);
        text(40, y + 9, items[i], 2, on ? BACK : TEXT, on ? TEXT : PANEL);
    }
    text(6, 210, "SELECT / KEYS 1-4", 1, DIM, BACK);
    text(6, 224, "SAVE OPEN  HOME BACK", 1, DIM, BACK);
}

/* ---- LED show: SNAKE on the keyboard ------------------------------------ */
/* While ARRANGE plays, a snake crawls over the 27 key LEDs one key per
 * sixteenth, bouncing at the ends and hunting a blinking dot. Eating grows
 * it; at ten keys the board flashes and it starts small again. Every kick
 * inverts the whole keyboard, every clap throws the dot somewhere new, each
 * track flashes its own panel button on its hits and the six remaining
 * buttons run a ring that turns round every bar. */
static uint8_t hlv_snake[10] = {2, 1, 0}, hlv_snake_len = 3, hlv_food = 20, hlv_led_step = 0xff, hlv_flash, hlv_clap;
static int8_t hlv_dir = 1;
static int hlv_leds(const struct groove_view *v)
{
    static const uint8_t pulse[8] = {FX, PLAY, REC, OCT_UP, SCL, OCT_DOWN, ARP, HOME};
    static const uint8_t ring[6] = {ENV, LFO, EDIT, GLO, SAVE, SEQ};
    unsigned clock = 0xffU, hits = 0;
    for (unsigned t = 0; t < 8; ++t) {
        if (clock == 0xffU && v[t].playing) clock = v[t].play_step;
        if (v[t].audible && v[t].level >= 64) hits |= 1U << t;
    }
    if (clock == 0xffU) return 0;
    if (clock != hlv_led_step) {
        hlv_led_step = (uint8_t)clock;
        int head = hlv_snake[0] + hlv_dir;
        if (head < 0 || head > 26) { hlv_dir = (int8_t)-hlv_dir; head = hlv_snake[0] + hlv_dir; }
        memmove(hlv_snake + 1, hlv_snake, sizeof hlv_snake - 1);
        hlv_snake[0] = (uint8_t)head;
        if (head == hlv_food) {
            if (++hlv_snake_len > 9) { hlv_snake_len = 3; hlv_flash = 4; }
            hlv_food = (uint8_t)(hlv_rand() % 27U);
        }
        if (hlv_flash) --hlv_flash;
    }
    if ((hits & 0x80U) && !hlv_clap) hlv_food = (uint8_t)(hlv_rand() % 27U);
    hlv_clap = (uint8_t)(hits >> 7);
    uint32_t keys = 0, buttons = 0;
    for (unsigned i = 0; i < hlv_snake_len; ++i) keys |= 1U << hlv_snake[i];
    if ((frame_time / 90U) & 1U) keys |= 1U << hlv_food;
    if ((hits & 2U) || hlv_flash) keys ^= 0x7ffffffU;
    for (unsigned t = 0; t < 8; ++t)
        if ((hits >> t) & 1U) buttons |= 1U << pulse[t];
    unsigned r = clock % 6U;
    buttons |= 1U << ring[(clock / 16U) & 1U ? 5U - r : r];
    uint32_t changed = keys ^ led_cache;
    for (unsigned key = 0; key < 27; ++key)
        if (changed & (1U << key)) fm1_led_set(key + 14, (keys >> key) & 1U);
    led_cache = keys;
    changed = buttons ^ button_led_cache;
    for (unsigned key = 0; key < 14; ++key)
        if (changed & (1U << key)) fm1_led_set(key, (buttons >> key) & 1U);
    button_led_cache = (uint16_t)buttons;
    return 1;
}

/* ---- Drawing (240 x 240) ------------------------------------------------ */
enum { HLV_C_HEAD, HLV_C_INFO, HLV_C_ROW, HLV_C_ZOOM = HLV_C_ROW + 8, HLV_C_BOX, HLV_C_HINT, HLV_C_LOAD, HLV_C_COUNT };
static unsigned hlv_level_frame(const struct groove_view v[8])
{
    for (unsigned t = 0; t < 8; ++t)
        if (v[t].audible && v[t].level >= 64) return 1;
    return 0;
}
static unsigned hlv_box_active(void)
{
    if (hlv_edit_down || hlv_home_down) return 1;
    return hlv_note_at && frame_time - hlv_note_at < 800U;
}
static void hlv_center(unsigned y, const char *s, unsigned scale, uint16_t fg, uint16_t bg)
{
    unsigned w = (unsigned)strlen(s) * 6U * scale;
    text(w < 180 ? 30 + (180 - w) / 2 : 30, y, s, scale, fg, bg);
}
/* HYPNOTIC MIKE: one 12x12 symbol per layer: DARK MATTER sine wave, SUB ENGINE
 * speaker, TRIBAL PERC drum and sticks, GLITCH NOISE lightning bolt, ACID
 * MACHINE acid smiley, DEEP DRONE spiral, SHAKER DUST maraca, WOOD SPIRIT
 * wooden bars. Bit 11 is the leftmost pixel. */
static const uint16_t hlv_icons[9][12] = {
{0x300, 0x480, 0x480, 0x840, 0x840, 0x841, 0x021, 0x021, 0x022, 0x012, 0x012, 0x00c} /* wave */,
{0x3fc, 0x402, 0x462, 0x492, 0x402, 0x4f2, 0x50a, 0x56a, 0x50a, 0x4f2, 0x402, 0x3fc} /* speaker */,
{0x801, 0x402, 0x204, 0x108, 0x7fe, 0x801, 0xfff, 0x801, 0x801, 0x801, 0x801, 0x7fe} /* toms */,
{0x03c, 0x078, 0x0f0, 0x1e0, 0x3f8, 0x070, 0x0e0, 0x1c0, 0x300, 0x600, 0xc00, 0x800} /* bolt */,
{0x1f8, 0x204, 0x402, 0x999, 0x999, 0x801, 0x801, 0xa05, 0x909, 0x4f2, 0x204, 0x1f8} /* smiley */,
{0x3f8, 0x404, 0x9f2, 0xa09, 0xae5, 0xa95, 0xab5, 0xa45, 0x909, 0x4f2, 0x204, 0x1f8} /* spiral */,
{0x0f0, 0x1f8, 0x39c, 0x36c, 0x39c, 0x1f8, 0x0f0, 0x060, 0x060, 0x060, 0x060, 0x0f0} /* shaker */,
{0x000, 0xc00, 0xcc0, 0xccc, 0xccc, 0xccc, 0xccc, 0xccc, 0xfff, 0x801, 0x801, 0x000} /* wood */,
{0x000, 0x040, 0x0c0, 0x1d1, 0xf8a, 0xf84, 0xf8a, 0x1d1, 0x0c0, 0x040, 0x000, 0x000} /* muted */
};
static void hlv_icon(unsigned x, unsigned y, unsigned t, uint16_t fg, uint16_t bg)
{
    paint_fill(x, y, 14, 14, bg);
    for (unsigned r = 0; r < 12; ++r) {
        uint16_t bits = hlv_icons[t][r];
        for (unsigned c = 0; c < 12; ) {
            if (!(bits & (0x800U >> c))) { ++c; continue; }
            unsigned start = c;
            while (c < 12 && (bits & (0x800U >> c))) ++c;
            paint_fill(x + 1 + start, y + 1 + r, c - start, 1, fg);
        }
    }
}
static void hlv_draw_box(uint16_t mc)
{
    /* x 30..209 / 8..231, y 48..175: whole 16-row bands. */
    if (paint_rendering && (paint_top >= 176 || paint_top + PAINT_ROWS <= 48)) return;
    unsigned active = hlv_box_active(), k = hlv_edit_knob;
    uint32_t sig = signature(active | (hlv_note_kind << 1) | (hlv_mode << 4) | (hlv_edit_down << 6) |
        ((uint32_t)k << 7) | ((uint32_t)hlv_preset[track] << 10) | ((uint32_t)track << 18) | (hlv_home_down << 21), hlv_pending, 4);
    if (sig == cache->hlv[HLV_C_BOX]) return;
    cache->hlv[HLV_C_BOX] = sig;
    if (!active) return; /* Rows repaint themselves when the box closes. */
    (void)k; /* The knob labels show the picks (marked *); no list, to save Flash. */
    /* Notes: a small title, a big middle line and a small hint. */
    static const char *const tops[] = {"MODE", "MAP", "MAP", "LIVE", "PRESET"};
    static const char *const mids[] = {"", "SAVED", "CANCELLED", "FIXED", ""};
    static const char *const subs[] = {"", "", "", "EDIT MODES 1-3", ""};
    unsigned kind = hlv_home_down ? HLV_NOTE_MODE : hlv_edit_down ? HLV_NOTE_USER_ONLY : hlv_note_kind, big = 2;
    const char *top = tops[kind], *mid = mids[kind], *sub = subs[kind];
    char line[40]; /* four names and spaces, up to 30 characters */
    if (hlv_edit_down && hlv_mode) { top = "EDIT"; mid = "TURN K1-K4"; sub = "LET GO SAVE  +PLAY UNDO"; }
    else if (kind == HLV_NOTE_MODE) {
        mid = hlv_mode_names[hlv_mode];
        line[0] = 0;
        for (unsigned i = 0; i < 4; ++i) { strcat(line, hlv_param_names[hlv_map()[i]]); strcat(line, " "); }
        sub = line;
    } else if (kind == HLV_NOTE_PRESET) {
        top = hyp_name(track);
        decimal(line, hlv_preset[track] + 1, 2); mid = line; big = 3;
    }
    uint16_t bg = kind == HLV_NOTE_MODE || kind == HLV_NOTE_SAVED ? mc : PANEL, fg = bg == PANEL ? TEXT : BACK;
    paint_fill(30, 64, 180, 96, bg);
    hlv_center(76, top, 1, fg, bg);
    hlv_center(kind == HLV_NOTE_MODE ? 92 : 96, mid, big, fg, bg);
    hlv_center(kind == HLV_NOTE_MODE ? 144 : 136, sub, 1, fg, bg);
    if (kind == HLV_NOTE_MODE) {
        /* The mode slider: five stops, the current one is a big block. */
        paint_fill(36, 76, 168, 8, bg);
        paint_fill(40, 129, 160, 1, fg);
        for (unsigned i = 0; i < HLV_MODES; ++i) {
            unsigned x = 40 + i * 52, on = i == hlv_mode;
            if (x > 196) x = 196;
            paint_fill(on ? x - 4 : x - 2, on ? 124 : 127, on ? 9 : 5, on ? 11 : 5, fg);
        }
        hlv_center(76, hlv_home_down ? "HOLD HOME  TURN K1" : "MODE", 1, fg, bg);
    }
}
/* One bar cell of an ARRANGE row; the playing bar carries a 4x4 square in its
 * middle, light on a full cell and dark on an empty one. */
static void hlv_cell(unsigned b, unsigned y, uint32_t bars, unsigned length, unsigned muted, unsigned head, uint16_t mc)
{
    unsigned x = 46 + (b / 4) * 42 + (b % 4) * 10, on = (bars >> b) & 1U;
    if (b * 4 >= length) { frame(x, y + 2, 8, 10, HLV_OFF); return; }
    paint_fill(x, y + 2, 8, 10, on ? muted ? HLV_OFF : mc : PANEL); /* muted rows go pale */
    if (b == head) paint_fill(x + 2, y + 5, 4, 4, on ? BACK : TEXT);
}
/* Step cell of the zoom strip, same square for the playing step. */
static void hlv_zoom_cell(unsigned i, uint32_t bits, unsigned head, uint16_t mc)
{
    unsigned x = 8 + i * 14 + (i / 4) * 2, on = (bits >> i) & 1U;
    paint_fill(x, 180, 12, 12, on ? mc : PANEL);
    if (i == head) paint_fill(x + 4, 184, 4, 4, on ? BACK : TEXT);
}
/* What the mark pass last drew, so a moving playhead or a hit flash repaints
 * only the cells or the symbol that changed, not whole rows. */
static uint8_t hlv_ph_shown[8], hlv_lit_shown, hlv_zoom_shown;
static void hlv_draw(const struct groove_view v[8])
{
    const struct groove_view *sel = &v[track];
    unsigned mode = hlv_mode;
    uint16_t mc = hlv_mode_colors[mode];
    unsigned lit_frame = hlv_level_frame(v), box = hlv_box_active();
    /* Header: title, mode chip, tempo and the 2-frame level LED. */
    if (!(paint_rendering && paint_top >= 30)) {
        uint32_t sig = mode | (lit_frame << 2) | ((uint32_t)sel->tempo << 3) | ((uint32_t)sel->clock_mode << 13);
        if (sig != cache->hlv[HLV_C_HEAD]) {
            cache->hlv[HLV_C_HEAD] = sig;
            paint_fill(0, 0, 240, 27, BACK);
            text(8, 8, "ARRANGE", 2, TEXT, BACK);
            paint_fill(98, 6, 64, 16, mc);
            text(98 + (64 - 6 * (unsigned)strlen(hlv_mode_names[mode])) / 2, 11, hlv_mode_names[mode], 1, BACK, mc);
            if (sel->clock_mode && !sel->tempo) text(168, 11, "EXT", 1, DIM, BACK);
            else number(168, 11, sel->tempo, 3, 1, DIM, BACK);
            text(190, 11, "BPM", 1, DIM, BACK);
            paint_fill(222, 8, 12, 12, lit_frame ? mc : PANEL);
        }
    }
    if (hlv_roll) {
        /* PIANO ROLL: 16 columns of the playing section, 11 rows. */
        struct groove_step cells[GROOVE_STEPS];
        groove_sequence_read(track, 0, cells, GROOVE_STEPS);
        unsigned drums = groove_pad_count(track) != 0, low = 127;
        if (sel->playing) hlv_sec = (uint8_t)(sel->play_step / 16U);
        for (unsigned i = 0; i < GROOVE_STEPS; ++i)
            if (cells[i].velocity && cells[i].note < low) low = cells[i].note;
        hlv_low = (uint8_t)clamp((int)(low > 117 ? 60 : low) + hlv_oct * 12, 0, 117);
        unsigned col = sel->playing && sel->play_step / 16U == hlv_sec ? sel->play_step % 16U : 16U;
        uint32_t sig = signature(hlv_sec | hlv_row << 2 | col << 6 | track << 11 | (uint32_t)hlv_low << 14,
                                 cells + hlv_sec * 16U, 16 * sizeof *cells);
        if (!(paint_rendering && (paint_top >= 176 || paint_top + PAINT_ROWS <= 30)) && sig != cache->hlv[HLV_C_ROW]) {
            cache->hlv[HLV_C_ROW] = sig;
            hlv_bars_dirty = 1;
            paint_fill(0, 31, 240, 145, BACK);
            if (!drums) { text(44, 38, "OCT", 1, DIM, BACK); number(70, 38, hlv_low / 12U, 1, 1, DIM, BACK); }
            for (unsigned r = 0; r < 11; ++r) {
                unsigned y = 52 + r * 11;
                if (r == hlv_row) paint_fill(34, y, 6, 10, mc);
                for (unsigned c = 0; c < 16; ++c) {
                    const struct groove_step *st = &cells[hlv_sec * 16U + c];
                    unsigned on = st->velocity && (drums ? (st->drums >> r) & 1U : st->note == hlv_low + 10U - r);
                    paint_fill(44 + c * 12, y, 10, 10, on ? mc : c == col ? DIM : PANEL);
                }
            }
        }
    } else {
        /* Eight rows: layer symbol (inverts on hits), tag, 4 sections x 4 bars. */
        for (unsigned t = 0; t < 8; ++t) {
            unsigned y = 46 + t * 16;
            if (paint_rendering && (y >= paint_top + PAINT_ROWS || y + 14 <= paint_top) && (t || paint_top != 32)) continue;
            unsigned length = v[t].sequence_length ? v[t].sequence_length : 16;
            uint32_t bars = 0;
            for (unsigned b = 0; b < 16; ++b)
                if ((v[t].active_steps >> (b * 4)) & 0xfU) bars |= 1U << b;
            unsigned playing_bar = v[t].playing ? v[t].play_step / 4U : 31U;
            unsigned lit = v[t].audible && v[t].level >= 64;
            unsigned tag = mode == HLV_GROOVE ? hlv_chance[t] : length;
            uint32_t meta = ((length / 16U) << 5) | ((t == track) << 8) |
                (mode << 10) | (box << 12) | ((uint32_t)v[t].muted << 13) | ((uint32_t)v[t].type << 14) | (tag << 17) |
                ((uint32_t)v[t].ready << 25);
            uint32_t sig = signature(meta, &bars, sizeof bars);
            uint16_t bg = lit ? mc : PANEL;
            if (sig == cache->hlv[HLV_C_ROW + t]) { /* mark pass only: the band pass always redraws */
                if (lit != ((hlv_lit_shown >> t) & 1U)) {
                    hlv_icon(6, y, v[t].muted ? 8 : t, lit ? BACK : TEXT, bg);
                    hlv_lit_shown ^= (uint8_t)(1U << t);
                }
                if (playing_bar != hlv_ph_shown[t]) {
                    if (hlv_ph_shown[t] < 16) hlv_cell(hlv_ph_shown[t], y, bars, length, v[t].muted, playing_bar, mc);
                    if (playing_bar < 16) hlv_cell(playing_bar, y, bars, length, v[t].muted, playing_bar, mc);
                    hlv_ph_shown[t] = (uint8_t)playing_bar;
                }
                continue;
            }
            cache->hlv[HLV_C_ROW + t] = sig;
            if (!paint_rendering) {
                hlv_ph_shown[t] = (uint8_t)playing_bar;
                hlv_lit_shown = (uint8_t)((hlv_lit_shown & ~(1U << t)) | (lit << t));
            }
            paint_fill(0, t ? y : 30, 240, t ? 14 : 30, BACK); /* row 0 also clears the gap above */
        if (!t) hlv_bars_dirty = 1;
            if (t == track) paint_fill(0, y, 3, 14, mc);
            hlv_icon(6, y, v[t].muted ? 8 : t, lit ? BACK : TEXT, bg); /* 2-frame: inverts on hits; muted: crossed speaker */
            text(24, y + 4, hlv_tags[t], 1, t == track ? mc : v[t].muted ? DIM : TEXT, BACK);
            for (unsigned b = 0; b < 16; ++b) hlv_cell(b, y, bars, length, v[t].muted, playing_bar, mc);
            char value[12];
            if (mode == HLV_GROOVE) {
                decimal(value, hlv_chance[t] == 8 ? 100 : (int)((hlv_chance[t] * 100U + 4U) / 8U), 1);
            } else decimal(value, (int)length, 1);
            text(216, y + 4, value, 1, DIM, BACK);
        }
    }
    /* Two meters on the header line: CPU load (y 29-30, green, red from 80 %)
     * and the output level after MASTER (y 31-32, yellow over 54 dB, red from
     * about -4 dBFS). Drawn after the rows, which clear from y 30. */
    static uint8_t load, level; /* measured once per frame, in the marking pass */
    if (!paint_rendering) {
        struct fm1_render_stats a;
        groove_audio_stats(&a);
        unsigned pct = a.deadline_ticks ? a.render_ticks * 100U / a.deadline_ticks : 0U, peak = fm1_out_peak;
        load = (uint8_t)((load * 3U + (pct > 100U ? 100U : pct)) / 4U);
        fm1_out_peak = 0;
        int w = 0;
        if (peak) { /* log2 in eighths: full scale (Q23) is 183, 8 octaves below 112 */
            unsigned z = (unsigned)__builtin_clz(peak);
            w = ((int)(8U * (31U - z) + (((peak << z) >> 28) & 7U)) - 112) * 10 / 3;
        }
        w = w > 240 ? 240 : w;
        level = (uint8_t)(w > level ? w : level > 6 ? level - 6 : 0);
    }
    if (!(paint_rendering && (paint_top >= 33 || paint_top + PAINT_ROWS <= 29))) {
        unsigned w = load * 12U / 5U, hot = load >= 80U;
        uint32_t sig = w | hot << 9 | (uint32_t)level << 10;
        if (sig != cache->hlv[HLV_C_LOAD] || hlv_bars_dirty) {
            cache->hlv[HLV_C_LOAD] = sig;
            hlv_bars_dirty = 0;
            paint_fill(0, 29, 240, 1, PANEL);
            paint_fill(0, 30, 240, 3, BACK);
            paint_fill(0, 29, w, 2, hot ? 0xd985U : 0x2d49U);
            paint_fill(0, 31, level < 224 ? level : 224U, 2, 0xee04U);
            if (level > 224) paint_fill(224, 31, level - 224U, 2, 0xd985U);
        }
    }
    /* Zoom: the sixteen steps of the section the selected track plays. */
    if (!(paint_rendering && (paint_top >= 194 || paint_top + PAINT_ROWS <= 178))) {
        unsigned length = sel->sequence_length ? sel->sequence_length : 16;
        unsigned at = sel->playing ? sel->play_step : cursor % length, first = at & ~15U;
        uint64_t lane = groove_pad_count(track) ? groove_drum_steps(track, drum) : sel->active_steps;
        uint32_t bits = (uint32_t)((lane >> first) & 0xffffU);
        unsigned head = sel->playing ? at & 15U : 16U;
        uint32_t sig = signature(bits | ((uint32_t)first << 16) | (mode << 26), &length, sizeof length);
        if (sig == cache->hlv[HLV_C_ZOOM]) { /* mark pass: only the two cells the head moved between */
            if (head != hlv_zoom_shown) {
                if (hlv_zoom_shown < 16) hlv_zoom_cell(hlv_zoom_shown, bits, head, mc);
                if (head < 16) hlv_zoom_cell(head, bits, head, mc);
                hlv_zoom_shown = (uint8_t)head;
            }
        } else {
            cache->hlv[HLV_C_ZOOM] = sig;
            if (!paint_rendering) hlv_zoom_shown = (uint8_t)head;
            paint_fill(0, 178, 240, 16, BACK);
            for (unsigned i = 0; i < 16; ++i) {
                if (first + i >= length) frame(8 + i * 14 + (i / 4) * 2, 180, 12, 12, HLV_OFF);
                else hlv_zoom_cell(i, bits, head, mc);
            }
        }
    }
    hlv_draw_box(mc);
    /* The four parameters of this mode (the mode itself is in the header). */
    const uint8_t *map = hlv_map();
    for (unsigned i = 0; i < 4; ++i) {
        char label[12], value[12];
        strcpy(label, hlv_param_names[map[i]]);
        if (mode && hlv_edit_down && hlv_pending[i] != hlv_maps[mode][i]) strcat(label, "*");
        hlv_param_value(map[i], sel, value);
        knob(i, label, value, mc);
    }
    if (!(paint_rendering && paint_top + PAINT_ROWS <= 229)) {
        const char *hint = notice ? notice : hlv_edit_down ? "EDIT HELD" : "PRE PRESET  ALG LEN  HOME+K1 MODE";
        uint32_t sig = signature(0, hint, (unsigned)strlen(hint));
        if (sig != cache->hlv[HLV_C_HINT]) {
            cache->hlv[HLV_C_HINT] = sig;
            paint_fill(0, 229, 240, 11, BACK);
            text(8, 231, hint, 1, DIM, BACK);
        }
    }
}
