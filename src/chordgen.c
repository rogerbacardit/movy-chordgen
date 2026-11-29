/*
 * Orchid (module id "chordgen") - Schwung MIDI FX for Ableton Move, Movy drums pad layout.
 *
 * Pads (notes 36..67, note_of(row,col) = 36 + (row-1)*4 + (col%4) + 16*(col/4),
 * row 1 = bottom, col 0..7). Two 4x4 halves:
 *   LEFT  (cols 0-3): scale keyboard, degree = (row-1)*4 + col (bottom-left = root).
 *   RIGHT (cols 4-7):
 *     row 4: Maj   Min    Sus2   Sus4
 *     row 3: 7     Maj7   m7     mMaj7
 *     row 2: Dim   m7b5   Aug    Dim7
 *     row 1: Inv   Strum  Arp    BassDrop      (toggles)
 *
 * All MIDI leaves through one event queue; at most 16 messages are returned per call
 * (process_midi / tick), the rest wait for the next call. Every note-on is tracked with a
 * per-(channel,note) refcount so matching note-offs are always produced.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "host/midi_fx_api_v1.h"

#define NPADS 32
#define NOTE_BASE 36
#define KEY_BASE 48          /* C3: note of scale degree 0 at octave 0, root C */
#define MAXN 8
#define MAXPEND 128
#define QMAX 1024
#define QRESERVE 64          /* note-ons need this much free queue; note-offs may use it */
#define OUT_CAP MIDI_FX_MAX_OUT_MSGS
#define FX_HZ 30

enum { R_NONE, R_KEY, R_CHORD, R_INV, R_STRUM, R_ARP, R_BDROP };
enum { M_OFF, M_STRUM, M_SLOP, M_ARP, M_PATTERN };

typedef struct { int role, arg; } pad_t;

static const char *NOTE_NAMES[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };

static const struct { const char *sfx; int n; int iv[4]; } CH[12] = {
    { "",     3, { 0, 4, 7 } },     { "m",    3, { 0, 3, 7 } },
    { "sus2", 3, { 0, 2, 7 } },     { "sus4", 3, { 0, 5, 7 } },
    { "7",    4, { 0, 4, 7, 10 } }, { "maj7", 4, { 0, 4, 7, 11 } },
    { "m7",   4, { 0, 3, 7, 10 } }, { "mMaj7",4, { 0, 3, 7, 11 } },
    { "dim",  3, { 0, 3, 6 } },     { "m7b5", 4, { 0, 3, 6, 10 } },
    { "aug",  3, { 0, 4, 8 } },     { "dim7", 4, { 0, 3, 6, 9 } } };

static const int SCALES[5][7] = { { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,10 }, { 0,2,3,5,7,9,10 },
                                  { 0,2,4,5,7,9,10 }, { 0,2,3,5,7,8,11 } };
/* Arp/Pattern rate in beats (quarter notes): 1/4 1/8 1/8T 1/16 1/16T 1/32 1/32T */
static const double RATE_BEATS[7] = { 1.0, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 1.0 / 12 };
static const int PATTERN[8] = { 1, 0, 1, 1, 0, 1, 1, 0 };     /* chord hits per step */
/* FX type -> CC: reverb 91, chorus 93, delay 94, phaser 95, drive 77 */
static const int FX_CC[5] = { 91, 93, 94, 95, 77 };

static int note_of(int row, int col) { return NOTE_BASE + (row - 1) * 4 + (col % 4) + 16 * (col / 4); }

static pad_t g_pads[NPADS];
static int g_pads_init;

static void init_pads(void) {
    if (g_pads_init) return;
    memset(g_pads, 0, sizeof g_pads);
    for (int r = 1; r <= 4; r++)
        for (int c = 0; c < 8; c++) {
            pad_t *p = &g_pads[note_of(r, c) - NOTE_BASE];
            if (c < 4) *p = (pad_t){ R_KEY, (r - 1) * 4 + c };
            else if (r >= 2) *p = (pad_t){ R_CHORD, (4 - r) * 4 + (c - 4) };
            else *p = (pad_t){ R_INV + (c - 4), 0 };
        }
    g_pads_init = 1;
}

typedef struct {
    int active, chan, vel, deg;
    int chord;                     /* chord table index or -1 (melodic) */
    int rootn, inv;                /* pressed root note (folded), effective inversion count */
    int n, nc;                     /* total voices, chord voices (rest = bass) */
    uint8_t note[MAXN], sounded[MAXN];
    int arp_step;
    double timer, gate_left;
} key_t_;

typedef struct { int key, idx, vel, delay; } pend_t;

typedef struct { const char *key, *label; size_t off; int lo, hi, def; const char *const *opts; } prm_t;

typedef struct {
    int voicing, mode, rate, ctx, bass, fx_type, fx_amount, detune;     /* K1..K8 */
    int octave, root, scale, bpm, inv_cycle, vel_tilt, bass_drop;       /* menu / toggles */
    int stack[12], nstack;                                              /* held chord pads */
    int pad_down[NPADS];
    key_t_ ky[NPADS];
    pend_t pend[MAXPEND];
    int npend;
    int cnt[16][128];
    uint8_t q[QMAX][3]; int ql[QMAX]; int qh, qn;
    unsigned status_seq;
    char status[40];
    int sample_rate, last_chan;
    unsigned rng;
    double total;                                   /* samples elapsed (tick) */
    int clock_n; double clock_mark, clock_bpm, clock_seen;
    double fx_acc, fx_v[5]; int fx_sent[5];
} inst_t;

static const char *const O_VOI[] = { "root", "inv1", "inv2", "open", "drop2", "spread" };
static const char *const O_MODE[] = { "off", "strum", "slop", "arp", "pattern" };
static const char *const O_RATE[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" };
static const char *const O_BASS[] = { "off", "unison", "-1 oct", "-2 oct" };
static const char *const O_FX[] = { "reverb", "chorus", "delay", "phaser", "drive" };
static const char *const O_ROOT[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
static const char *const O_SCALE[] = { "major", "minor", "dorian", "mixolydian", "harm minor" };
#define F(f) offsetof(inst_t, f)
static const prm_t PRM[] = {
    { "voicing",   "Voicing",  F(voicing),   0, 5,   0,   O_VOI },
    { "mode",      "Perform",  F(mode),      0, 4,   0,   O_MODE },
    { "rate",      "Rate",     F(rate),      0, 6,   3,   O_RATE },
    { "ctx",       "Time/Gate",F(ctx),       0, 100, 40,  NULL },
    { "bass",      "Bass",     F(bass),      0, 3,   0,   O_BASS },
    { "fx_type",   "FX",       F(fx_type),   0, 4,   0,   O_FX },
    { "fx_amount", "FX amt",   F(fx_amount), 0, 100, 0,   NULL },
    { "detune",    "Detune",   F(detune),    0, 25,  0,   NULL },
    { "octave",    "Octave",   F(octave),    -3, 3,  0,   NULL },
    { "root",      "Root",     F(root),      0, 11,  0,   O_ROOT },
    { "scale",     "Scale",    F(scale),     0, 4,   0,   O_SCALE },
    { "bpm",       "BPM",      F(bpm),       40, 240, 120, NULL },
    { "inv_cycle", "Inv cycle",F(inv_cycle), 0, 3,   0,   NULL },
    { "vel_tilt",  "Vel tilt", F(vel_tilt),  -50, 50, 0,  NULL },
    { "bass_drop", "Bass drop",F(bass_drop), 0, 2,   0,   NULL },
};
#undef F
#define NPRM ((int)(sizeof PRM / sizeof PRM[0]))
#define PV(I, p) (*(int *)((char *)(I) + (p)->off))

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int fold(int n) { while (n < 0) n += 12; while (n > 127) n -= 12; return n; }  /* clamp to 0..127 keeping pitch class */
static unsigned rnd(inst_t *I) { I->rng ^= I->rng << 13; I->rng ^= I->rng >> 17; I->rng ^= I->rng << 5; return I->rng; }

/* ---- output queue --------------------------------------------------------- */

static int q_push(inst_t *I, const uint8_t *m, int len, int is_off) {
    int freeq = QMAX - I->qn;
    if (freeq <= (is_off ? 0 : QRESERVE)) return 0;
    int t = (I->qh + I->qn) % QMAX;
    I->q[t][0] = m[0]; I->q[t][1] = len > 1 ? m[1] : 0; I->q[t][2] = len > 2 ? m[2] : 0;
    I->ql[t] = len > 3 ? 3 : len;
    I->qn++;
    return 1;
}
static int q_drain(inst_t *I, uint8_t out[][3], int lens[], int max) {
    int n = 0;
    if (max > OUT_CAP) max = OUT_CAP;
    while (n < max && I->qn > 0) {
        memcpy(out[n], I->q[I->qh], 3); lens[n] = I->ql[I->qh];
        I->qh = (I->qh + 1) % QMAX; I->qn--; n++;
    }
    return n;
}

/* ---- voices (refcounted notes) -------------------------------------------- */

static void voice_on(inst_t *I, key_t_ *K, int i, int vel) {
    if (K->sounded[i]) return;
    int *c = &I->cnt[K->chan][K->note[i]];
    if (*c == 0) {
        uint8_t m[3] = { (uint8_t)(0x90 | K->chan), K->note[i], (uint8_t)clampi(vel, 1, 127) };
        if (!q_push(I, m, 3, 0)) return;
    }
    (*c)++; K->sounded[i] = 1;
}
static void voice_off(inst_t *I, key_t_ *K, int i) {
    if (!K->sounded[i]) return;
    K->sounded[i] = 0;
    int *c = &I->cnt[K->chan][K->note[i]];
    if (*c > 0 && --*c == 0) {
        uint8_t m[3] = { (uint8_t)(0x80 | K->chan), K->note[i], 0 };
        q_push(I, m, 3, 1);
    }
}

static void cancel_pend(inst_t *I, int pad) {
    for (int i = 0; i < I->npend; ) {
        if (I->pend[i].key == pad) I->pend[i] = I->pend[--I->npend]; else i++;
    }
}
static void key_stop(inst_t *I, int pad) {
    key_t_ *K = &I->ky[pad];
    cancel_pend(I, pad);
    for (int i = 0; i < K->n; i++) voice_off(I, K, i);
    K->gate_left = 0;
}
static void key_release(inst_t *I, int pad) {
    if (!I->ky[pad].active) return;
    key_stop(I, pad);
    I->ky[pad].active = 0;
}

/* Release everything and make sure no refcount is left over. */
static void panic_all(inst_t *I) {
    for (int p = 0; p < NPADS; p++) key_release(I, p);
    I->npend = 0;
    for (int c = 0; c < 16; c++)
        for (int n = 0; n < 128; n++)
            if (I->cnt[c][n] > 0) {
                uint8_t m[3] = { (uint8_t)(0x80 | c), (uint8_t)n, 0 };
                q_push(I, m, 3, 1); I->cnt[c][n] = 0;
            }
}

/* ---- chord building -------------------------------------------------------- */

static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* inv rotations, then voicing form (3 open, 4 drop2, 5 spread). m sorted in/out. */
void orchid_voice(int *m, int n, int inv, int form);
void orchid_voice(int *m, int n, int inv, int form) {
    qsort(m, n, sizeof *m, cmp_int);
    if (n < 2) return;
    for (int k = 0; k < inv; k++) {
        int low = m[0] + 12;
        for (int i = 0; i < n - 1; i++) m[i] = m[i + 1];
        m[n - 1] = low;
        qsort(m, n, sizeof *m, cmp_int);
    }
    if (form == 3) { for (int i = 1; i < n; i += 2) m[i] += 12; }
    else if (form == 4 && n >= 3) m[n - 2] -= 12;
    else if (form == 5) { for (int i = 1; i < n; i++) m[i] += 12 * ((i + 1) / 2); }
    qsort(m, n, sizeof *m, cmp_int);
}

static int scale_note(int scale, int deg) { return 12 * (deg / 7) + SCALES[scale][deg % 7]; }

static int active_chord(const inst_t *I) { return I->nstack ? I->stack[I->nstack - 1] : -1; }

static void key_build(inst_t *I, key_t_ *K) {
    int root = fold(KEY_BASE + I->root + 12 * I->octave + scale_note(I->scale, K->deg));
    int ch = active_chord(I);
    memset(K->note, 0, sizeof K->note); memset(K->sounded, 0, sizeof K->sounded);
    K->chord = ch; K->rootn = root; K->inv = 0;
    if (ch < 0) { K->note[0] = (uint8_t)root; K->n = K->nc = 1; return; }
    int m[MAXN], n = CH[ch].n;
    for (int i = 0; i < n; i++) m[i] = root + CH[ch].iv[i];
    int inv = I->inv_cycle + (I->voicing == 1 ? 1 : I->voicing == 2 ? 2 : 0);
    orchid_voice(m, n, inv, I->voicing);
    K->inv = inv;
    if (I->bass_drop) {                              /* lowest root-pitch-class tone down 1/2 octaves */
        for (int i = 0; i < n; i++)
            if ((((m[i] - root) % 12) + 12) % 12 == 0) { m[i] -= 12 * I->bass_drop; break; }
    }
    for (int i = 0; i < n; i++) K->note[i] = (uint8_t)fold(m[i]);
    K->nc = n; K->n = n;
    if (I->bass) K->note[K->n++] = (uint8_t)fold(root - 12 * (I->bass - 1));
}

static int tilt_vel(const inst_t *I, int vel, int i, int cnt) {
    int v = vel;
    if (cnt > 1 && I->vel_tilt) v = vel * (100 + I->vel_tilt * i / (cnt - 1)) / 100;
    return clampi(v, 1, 127);
}

static int eff_mode(const inst_t *I, int nc) { return nc > 1 ? I->mode : M_OFF; }
static int strum_ms(const inst_t *I) { return 5 + I->ctx * 145 / 100; }
static int gate_pct(const inst_t *I) { return 5 + I->ctx * 95 / 100; }

static double step_samples(const inst_t *I) {
    double bpm = (I->clock_seen > 0 && I->total - I->clock_seen < 2.0 * I->sample_rate) ? I->clock_bpm : I->bpm;
    if (bpm < 20) bpm = 20;
    return I->sample_rate * 60.0 / bpm * RATE_BEATS[I->rate];
}

static void step_fire(inst_t *I, key_t_ *K) {
    for (int i = 0; i < K->nc; i++) voice_off(I, K, i);
    if (I->mode == M_ARP) {
        int i = K->arp_step % K->nc;
        voice_on(I, K, i, tilt_vel(I, K->vel, i, K->nc));
    } else if (PATTERN[K->arp_step % 8]) {
        int acc = (K->arp_step % 8 == 0) ? 100 : 85;
        for (int i = 0; i < K->nc; i++) voice_on(I, K, i, tilt_vel(I, K->vel * acc / 100, i, K->nc));
    }
    K->arp_step++;
    double st = step_samples(I);
    K->gate_left = st * gate_pct(I) / 100.0;
}

static void key_trigger(inst_t *I, int pad) {
    key_t_ *K = &I->ky[pad];
    for (int i = K->nc; i < K->n; i++) voice_on(I, K, i, K->vel);      /* bass */
    switch (eff_mode(I, K->nc)) {
    case M_OFF:
        for (int i = 0; i < K->nc; i++) voice_on(I, K, i, tilt_vel(I, K->vel, i, K->nc));
        break;
    case M_STRUM:
        for (int i = 0; i < K->nc; i++) {
            int v = tilt_vel(I, K->vel, i, K->nc);
            if (i > 0 && I->npend < MAXPEND)
                I->pend[I->npend++] = (pend_t){ pad, i, v, (int)((double)i * strum_ms(I) * I->sample_rate / 1000) };
            else voice_on(I, K, i, v);
        }
        break;
    case M_SLOP:
        for (int i = 0; i < K->nc; i++) {
            int v = clampi(tilt_vel(I, K->vel, i, K->nc) + (int)(rnd(I) % 25) - 12, 1, 127);
            int d = (int)(rnd(I) % 21) * I->sample_rate / 1000;          /* 0..20 ms */
            if (d > 0 && I->npend < MAXPEND) I->pend[I->npend++] = (pend_t){ pad, i, v, d };
            else voice_on(I, K, i, v);
        }
        break;
    default:                                                               /* arp / pattern */
        K->arp_step = 0;
        step_fire(I, K);
        K->timer = step_samples(I);
        break;
    }
}

static void bump_status(inst_t *I, const char *txt) {
    snprintf(I->status, sizeof I->status, "%s", txt);
    I->status_seq++;
}
static void name_status(inst_t *I, const key_t_ *K) {
    char nm[40];
    snprintf(nm, sizeof nm, "%s%s", NOTE_NAMES[K->rootn % 12], K->chord >= 0 ? CH[K->chord].sfx : "");
    if (K->chord >= 0 && K->inv > 0) {
        size_t l = strlen(nm);
        snprintf(nm + l, sizeof nm - l, " /%d", K->inv);
    }
    bump_status(I, nm);
}

static void key_press(inst_t *I, int pad, int chan, int vel) {
    key_release(I, pad);
    key_t_ *K = &I->ky[pad];
    memset(K, 0, sizeof *K);
    K->active = 1; K->chan = chan & 15; K->vel = vel; K->deg = g_pads[pad].arg;
    I->last_chan = K->chan;
    key_build(I, K);
    key_trigger(I, pad);
    name_status(I, K);
}

/* Held key: apply the current chord/voicing/bass settings in place. Notes shared by the old
 * and new voicing keep sounding; leaving notes get their note-off. */
static void key_revoice(inst_t *I, int pad) {
    key_t_ *K = &I->ky[pad];
    if (!K->active) return;
    key_t_ old = *K, nk = old;
    key_build(I, &nk);
    if (eff_mode(I, old.nc) != eff_mode(I, nk.nc)) {
        key_stop(I, pad);
        nk.arp_step = 0; nk.timer = 0; nk.gate_left = 0;
        *K = nk;
        key_trigger(I, pad);
        name_status(I, K);
        return;
    }
    cancel_pend(I, pad);
    uint8_t keep[MAXN] = { 0 };
    for (int i = 0; i < old.n; i++) {
        if (!old.sounded[i]) continue;
        int found = 0;
        for (int j = 0; j < nk.n; j++) if (nk.note[j] == old.note[i] && !keep[j]) { keep[j] = 1; found = 1; break; }
        if (!found) voice_off(I, &old, i);
    }
    *K = nk;
    int arp = eff_mode(I, K->nc) >= M_ARP;
    for (int j = 0; j < K->n; j++) {
        if (keep[j]) K->sounded[j] = 1;
        else if (!arp || j >= K->nc) voice_on(I, K, j, tilt_vel(I, K->vel, j, K->n));
    }
    K->arp_step = old.arp_step; K->timer = old.timer; K->gate_left = old.gate_left;
    name_status(I, K);
}

static void revoice_held(inst_t *I) {
    for (int p = 0; p < NPADS; p++) if (I->ky[p].active) key_revoice(I, p);
}
/* Mode changed: stop and retrigger every held key under the new mode. */
static void restart_held(inst_t *I) {
    for (int p = 0; p < NPADS; p++) {
        key_t_ *K = &I->ky[p];
        if (!K->active) continue;
        key_stop(I, p);
        key_t_ nk = *K;
        key_build(I, &nk);
        nk.arp_step = 0; nk.timer = 0; nk.gate_left = 0;
        *K = nk;
        key_trigger(I, p);
    }
}

/* ---- plugin API ---------------------------------------------------------- */

static void *ck_create(const char *dir, const char *cfg) {
    (void)dir; (void)cfg;
    init_pads();
    inst_t *I = calloc(1, sizeof *I);
    if (!I) return NULL;
    for (int i = 0; i < NPRM; i++) PV(I, &PRM[i]) = PRM[i].def;
    I->sample_rate = 44100; I->rng = 2463534242u;
    return I;
}
static void ck_destroy(void *p) { free(p); }   /* no output channel here: callers should send CC123/stop first */

static void stack_remove(inst_t *I, int c) {
    for (int i = 0; i < I->nstack; i++)
        if (I->stack[i] == c) { memmove(I->stack + i, I->stack + i + 1, (I->nstack - i - 1) * sizeof(int)); I->nstack--; return; }
}

static void set_mode(inst_t *I, int m) {
    if (I->mode == m) return;
    I->mode = m;
    restart_held(I);
    char b[40]; snprintf(b, sizeof b, "Perform: %s", O_MODE[m]);
    bump_status(I, b);
}

static int ck_process(void *p, const uint8_t *m, int len, uint8_t out[][3], int lens[], int max) {
    inst_t *I = p;
    if (!I || len < 1 || max < 1) return 0;
    int st = m[0] & 0xF0;
    int is_note = (st == 0x90 || st == 0x80) && len >= 3;
    if (!is_note || m[1] < NOTE_BASE || m[1] >= NOTE_BASE + NPADS) {
        if (m[0] == 0xF8) {                                    /* MIDI clock: derive tempo */
            if (I->clock_n == 0) I->clock_mark = I->total;
            if (++I->clock_n == 25) {
                double el = (I->total - I->clock_mark) / I->sample_rate;
                if (el > 0.05) {
                    double b = 60.0 / el;
                    if (b >= 30 && b <= 300) I->clock_bpm = I->clock_seen > 0 ? 0.5 * I->clock_bpm + 0.5 * b : b;
                    I->clock_seen = I->total > 0 ? I->total : 1;
                }
                I->clock_n = 1; I->clock_mark = I->total;
            }
        } else if (m[0] == 0xFC || (st == 0xB0 && len >= 2 && (m[1] == 123 || m[1] == 120))) {
            panic_all(I);                                      /* transport stop / all notes off */
        }
        q_push(I, m, len, st == 0x80);
        return q_drain(I, out, lens, max);
    }
    int pad = m[1] - NOTE_BASE, down = (st == 0x90 && m[2] > 0);
    pad_t d = g_pads[pad];
    I->pad_down[pad] = down;
    switch (d.role) {
    case R_KEY:
        if (down) key_press(I, pad, m[0] & 15, m[2]); else key_release(I, pad);
        break;
    case R_CHORD:
        stack_remove(I, d.arg);
        if (down && I->nstack < 12) I->stack[I->nstack++] = d.arg;
        revoice_held(I);
        break;
    case R_INV:   if (down) { I->inv_cycle = (I->inv_cycle + 1) % 4; revoice_held(I); } break;
    case R_STRUM: if (down) set_mode(I, I->mode == M_STRUM ? M_OFF : M_STRUM); break;
    case R_ARP:   if (down) set_mode(I, I->mode == M_ARP ? M_OFF : M_ARP); break;
    case R_BDROP: if (down) { I->bass_drop = (I->bass_drop + 1) % 3; revoice_held(I); } break;
    default: break;
    }
    return q_drain(I, out, lens, max);
}

static void fx_tick(inst_t *I) {
    if (I->fx_acc < (double)I->sample_rate / FX_HZ) return;
    I->fx_acc = 0;
    int emitted = 0;
    for (int t = 0; t < 5; t++) {
        double target = (t == I->fx_type) ? I->fx_amount * 127.0 / 100.0 : 0.0;
        I->fx_v[t] += 0.35 * (target - I->fx_v[t]);              /* one-pole smoothing */
        if (I->fx_v[t] - target < 0.5 && target - I->fx_v[t] < 0.5) I->fx_v[t] = target;
        int r = clampi((int)(I->fx_v[t] + 0.5), 0, 127);
        if (!emitted && r != I->fx_sent[t]) {                     /* max one CC per update => <= 30 Hz */
            uint8_t m[3] = { (uint8_t)(0xB0 | I->last_chan), (uint8_t)FX_CC[t], (uint8_t)r };
            if (q_push(I, m, 3, 0)) { I->fx_sent[t] = r; emitted = 1; }
        }
    }
}

static int ck_tick(void *p, int frames, int sr, uint8_t out[][3], int lens[], int max) {
    inst_t *I = p;
    if (!I) return 0;
    if (sr > 0) I->sample_rate = sr;
    I->total += frames; I->fx_acc += frames;
    for (int i = 0; i < I->npend; ) {
        pend_t *e = &I->pend[i];
        e->delay -= frames;
        if (e->delay <= 0) {
            key_t_ *K = &I->ky[e->key];
            if (K->active) voice_on(I, K, e->idx, e->vel);
            I->pend[i] = I->pend[--I->npend];
        } else i++;
    }
    for (int p2 = 0; p2 < NPADS; p2++) {
        key_t_ *K = &I->ky[p2];
        if (!K->active || eff_mode(I, K->nc) < M_ARP) continue;
        if (K->gate_left > 0 && (K->gate_left -= frames) <= 0) {
            K->gate_left = 0;
            for (int i = 0; i < K->nc; i++) voice_off(I, K, i);
        }
        K->timer -= frames;
        for (int g = 0; K->timer <= 0 && g < 8; g++) { step_fire(I, K); K->timer += step_samples(I); }
        if (K->timer <= 0) K->timer = step_samples(I);
    }
    fx_tick(I);
    return q_drain(I, out, lens, max);
}

static int parse_val(const prm_t *p, const char *v) {
    if (p->opts) for (int i = 0; i <= p->hi - p->lo; i++) if (!strcmp(v, p->opts[i])) return p->lo + i;
    return atoi(v);
}

static void set_one(inst_t *I, const char *k, const char *v, int notify) {
    for (int i = 0; i < NPRM; i++) {
        const prm_t *p = &PRM[i];
        if (strcmp(k, p->key)) continue;
        int nv = clampi(parse_val(p, v), p->lo, p->hi), old = PV(I, p);
        if (nv == old) return;
        if (!strcmp(k, "mode")) { PV(I, p) = nv; restart_held(I); }
        else {
            PV(I, p) = nv;
            if (!strcmp(k, "voicing") || !strcmp(k, "bass") || !strcmp(k, "octave") || !strcmp(k, "root") ||
                !strcmp(k, "scale") || !strcmp(k, "inv_cycle") || !strcmp(k, "bass_drop")) revoice_held(I);
        }
        if (notify && i < 8) {
            char b[40];
            if (!strcmp(k, "ctx")) {
                if (I->mode >= M_ARP) snprintf(b, sizeof b, "Gate: %d%%", gate_pct(I));
                else snprintf(b, sizeof b, "Strum: %dms", strum_ms(I));
            } else if (p->opts) snprintf(b, sizeof b, "%s: %s", p->label, p->opts[nv - p->lo]);
            else snprintf(b, sizeof b, "%s: %d%s", p->label, nv, !strcmp(k, "fx_amount") ? "%" : "c");
            bump_status(I, b);
        }
        return;
    }
}

static void ck_set(void *p, const char *k, const char *v) {
    inst_t *I = p;
    if (!I || !k || !v) return;
    if (!strcmp(k, "panic")) { panic_all(I); return; }
    if (!strcmp(k, "state")) {
        for (int i = 0; i < NPRM; i++) {
            char q[40]; snprintf(q, sizeof q, "\"%s\":", PRM[i].key);
            const char *f = strstr(v, q);
            if (f) { char b[16]; snprintf(b, sizeof b, "%d", atoi(f + strlen(q))); set_one(I, PRM[i].key, b, 0); }
        }
        return;
    }
    set_one(I, k, v, 1);
}

/* palette indices (same as movy-looper) */
enum { L_OFF = 0, L_ORANGE = 3, L_YELLOW = 7, L_BRIGHT_YELLOW = 8, L_LIME = 9, L_CYAN = 14, L_PURPLE = 20,
       L_PINK = 26, L_ROYAL_BLUE = 17, L_BLUE = 125, L_GREEN_PLAY = 126, L_LIGHT_GREY = 118, L_DARK_GREY = 119,
       L_WHITE = 120 };

static int pad_color(const inst_t *I, int pad) {
    pad_t d = g_pads[pad];
    switch (d.role) {
    case R_KEY: {
        int root = (d.arg % 7) == 0;
        if (I->ky[pad].active) return L_WHITE;
        return root ? L_ROYAL_BLUE : L_LIGHT_GREY;
    }
    case R_CHORD: {
        static const int br[3] = { L_YELLOW, L_CYAN, L_PINK }, di[3] = { 77, 92, 115 };
        int on = 0;
        for (int i = 0; i < I->nstack; i++) on |= I->stack[i] == d.arg;
        return on ? br[d.arg / 4] : di[d.arg / 4];
    }
    case R_INV:   return I->inv_cycle ? L_BRIGHT_YELLOW : 74;
    case R_STRUM: return I->mode == M_STRUM ? L_GREEN_PLAY : L_DARK_GREY;
    case R_ARP:   return I->mode == M_ARP ? L_GREEN_PLAY : L_DARK_GREY;
    case R_BDROP: return I->bass_drop ? L_PURPLE : L_DARK_GREY;
    default: return L_OFF;
    }
}

static int ck_get(void *p, const char *k, char *buf, int len) {
    inst_t *I = p;
    if (!I || !k || !buf || len < 1) return -1;
#define RET(...) return snprintf(buf, len, __VA_ARGS__)
    for (int i = 0; i < NPRM; i++)
        if (!strcmp(k, PRM[i].key)) {
            if (PRM[i].opts) RET("%s", PRM[i].opts[PV(I, &PRM[i]) - PRM[i].lo]);
            RET("%d", PV(I, &PRM[i]));
        }
    if (!strcmp(k, "bpm_eff")) RET("%d", (int)(60.0 * I->sample_rate / step_samples(I) * RATE_BEATS[I->rate] + 0.5));
    if (!strcmp(k, "queued")) RET("%d", I->qn);
    if (!strcmp(k, "status_text")) RET("%u:%s", I->status_seq, I->status);
    if (!strcmp(k, "pad_leds")) {
        char hx[NPADS * 2 + 1];
        for (int v = 0; v < NPADS; v++) snprintf(hx + v * 2, 3, "%02X", pad_color(I, v));
        RET("%s", hx);
    }
    if (!strcmp(k, "state")) {
        int n = snprintf(buf, len, "{");
        for (int i = 0; i < NPRM && n < len; i++)
            n += snprintf(buf + n, len - n, "%s\"%s\":%d", i ? "," : "", PRM[i].key, PV(I, &PRM[i]));
        if (n < len) n += snprintf(buf + n, len - n, "}");
        return n;
    }
    if (!strcmp(k, "chain_params")) {
        int n = snprintf(buf, len, "[");
        for (int i = 0; i < NPRM && n < len; i++) {
            const prm_t *q = &PRM[i];
            n += snprintf(buf + n, len - n, "%s{\"key\":\"%s\",\"name\":\"%s\",", i ? "," : "", q->key, q->label);
            if (q->opts) {
                n += snprintf(buf + n, len - n, "\"type\":\"enum\",\"options\":[");
                for (int j = 0; j <= q->hi - q->lo && n < len; j++)
                    n += snprintf(buf + n, len - n, "%s\"%s\"", j ? "," : "", q->opts[j]);
                n += snprintf(buf + n, len - n, "]}");
            } else n += snprintf(buf + n, len - n, "\"type\":\"int\",\"min\":%d,\"max\":%d,\"step\":1}", q->lo, q->hi);
        }
        if (n < len) n += snprintf(buf + n, len - n, "]");
        return n;
    }
#undef RET
    return -1;
}

static midi_fx_api_v1_t g_api = {
    .api_version = MIDI_FX_API_VERSION,
    .create_instance = ck_create, .destroy_instance = ck_destroy,
    .process_midi = ck_process, .tick = ck_tick,
    .set_param = ck_set, .get_param = ck_get
};

midi_fx_api_v1_t *move_midi_fx_init(const struct host_api_v1 *host) { (void)host; return &g_api; }
