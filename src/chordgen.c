/*
 * ChordGen (module id "chordgen") - Schwung MIDI FX for Ableton Move, Movy drums pad layout.
 *
 * Pads (notes 36..67, note_of(row,col) = 36 + (row-1)*4 + (col%4) + 16*(col/4),
 * row 1 = bottom, col 0..7). Five pad layouts (param "layout": SCALE, KEYBOARD, HARMONIZER, CHORDSET, OCR),
 * all driving the same engine (voicing, perform modes, bass, bass drop). In every layout the last column
 * (col 7, top to bottom) is Strum, Arp, Bass Drop, Hold (red LEDs). Inversion = Move < > buttons, octave = Move +/-,
 * root = step buttons 1-12.
 * Layout "SCALE": LEFT (cols 0-3) = chromatic keyboard (C = C3 + 12*octave; root/scale only colour the LEDs),
 *   RIGHT (cols 4-6) = 12 chord types (rows 4..2: Maj Min Sus2 / 7 Maj7 m7 / Dim m7b5 Aug), Sus4 / mMaj7 / Dim7 on row 1.
 * Layout "KEYBOARD": piano keys on rows 1-2 (white keys row 1, black keys row 2), buttons held on top:
 *   row 4: Dim Min Maj Sus | 5    Sus2 b9   Strum    (qualities held)
 *   row 3: 6   m7  M7  9   | Aug  add11 13  Strum    (extensions held; Aug = quality)
 * Layout "HARMONIZER": every pad is a diatonic chord from root/scale. col = degree I..VII + I',
 *   row 1 = triad, 2 = 7th, 3 = sus2, 4 = sus4 (diatonic stacking follows the scale; sus fixed intervals).
 * Layout "CHORDSET": param chordset (pop|jazz|ambient|drama) = bank of 16 chords on the
 *   left half (row 2 stable, 3 movement, 4 colour, row 1 extras); right half repeats them one octave up. Row 1:
 *   4 extra chords per bank. Inversion = Move < > buttons. Root/scale transpose and re-colour the bank.
 * Layout "OCR": like KEYBOARD (same keys, same last column) but only 8 buttons on top: row 4 cols 0-3 Dim Min Maj Sus,
 *   row 3 cols 0-3 6 m7 M7 9 (Orchid-style: type + extensions held, key = root). Every other top pad is empty.
 * Switching layout releases every held note and clears held buttons.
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
#include "host/plugin_api_v1.h"

#define NPADS 32
#define NOTE_BASE 36
#define KEY_BASE 48          /* C3: note of scale degree 0 at octave 0, root C */
#define MAXN 10          /* up to 8 chord tones (piano extensions) + bass */
#define MAXPEND 128
#define QMAX 1024
#define QRESERVE 64          /* note-ons need this much free queue; note-offs may use it */
#define OUT_CAP MIDI_FX_MAX_OUT_MSGS

enum { R_NONE, R_KEY, R_CHORD, R_INV, R_STRUM, R_ARP, R_BDROP,
       R_PKEY, R_QUAL, R_EXT, R_INVM, R_INVP, R_OCTM, R_OCTP,
       R_DIA, R_SET, R_HOLD, R_INVN, R_MODEN };   /* R_INVN: direct inversion pad (arg 0-3, +4 = press again to go back to 0); R_MODEN: next perform mode */      /* R_DIA: harmonizer degree chord; R_SET: chord-set slot */      /* R_PKEY.. : piano layout */
enum { LAY_ESCALA, LAY_PIANO, LAY_HARM, LAY_SET, LAY_OCR, NLAY };   /* OCR: 8 type/extension pads + piano keys */
enum { K_TRI, K_SEV, K_SUS2, K_SUS4, K_NINE, NKIND };   /* diatonic chord kinds */
enum { Q_DIM, Q_MIN, Q_MAJ, Q_SUS, Q_AUG, Q_P5, Q_SUS2, NQ };   /* Q_P5 = power chord (no 3rd) */
enum { E_6, E_M7M, E_M7, E_9, E_11, E_13, E_B9, NEXT };   /* E_M7M = minor 7th ("m7"), E_M7 = major 7th ("M7") */
enum { M_OFF, M_STRUM, M_SLOP, M_ARP, M_PATTERN, M_HARP };

typedef struct { int role, arg; } pad_t;


static const struct { const char *sfx; int n; int iv[4]; } CH[12] = {
    { "",     3, { 0, 4, 7 } },     { "m",    3, { 0, 3, 7 } },
    { "sus2", 3, { 0, 2, 7 } },     { "sus4", 3, { 0, 5, 7 } },
    { "7",    4, { 0, 4, 7, 10 } }, { "maj7", 4, { 0, 4, 7, 11 } },
    { "m7",   4, { 0, 3, 7, 10 } }, { "mMaj7",4, { 0, 3, 7, 11 } },
    { "dim",  3, { 0, 3, 6 } },     { "m7b5", 4, { 0, 3, 6, 10 } },
    { "aug",  3, { 0, 4, 8 } },     { "dim7", 4, { 0, 3, 6, 9 } } };

static const int SCALES[5][7] = { { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,10 }, { 0,2,3,5,7,9,10 },
                                  { 0,2,4,5,7,9,10 }, { 0,2,3,5,7,8,11 } };
/* Chord Set banks: 16 slots = 4 rows x 4 (row 2 stable, row 3 movement, row 4 colour, row 1 extras), each
 * { scale degree 0..6, kind }. Built from the scale, so root/scale transpose and re-colour them. */
#define SL(d, k) { d, k }
static const struct { int deg, kind; } BANKS[4][16] = {
  /* pop    */ { SL(0,K_TRI), SL(5,K_TRI), SL(3,K_TRI), SL(4,K_TRI),  SL(1,K_TRI), SL(2,K_TRI), SL(3,K_SUS2), SL(4,K_SUS4),
                 SL(0,K_SEV), SL(3,K_SEV), SL(5,K_SEV), SL(4,K_SEV),
                 SL(1,K_SEV), SL(2,K_SEV), SL(6,K_TRI), SL(0,K_SUS2) },
  /* jazz   */ { SL(0,K_SEV), SL(5,K_SEV), SL(3,K_SEV), SL(4,K_SEV),  SL(1,K_SEV), SL(2,K_SEV), SL(4,K_NINE), SL(6,K_SEV),
                 SL(0,K_NINE), SL(3,K_NINE), SL(1,K_NINE), SL(5,K_NINE),
                 SL(2,K_NINE), SL(6,K_NINE), SL(4,K_SUS4), SL(0,K_SUS4) },
  /* ambient*/ { SL(0,K_SUS2), SL(3,K_SUS2), SL(5,K_SEV), SL(0,K_SUS4), SL(1,K_SUS2), SL(4,K_SUS2), SL(2,K_SEV), SL(3,K_SUS4),
                 SL(0,K_NINE), SL(3,K_NINE), SL(5,K_NINE), SL(4,K_SUS4),
                 SL(1,K_SEV), SL(2,K_SUS4), SL(5,K_SUS2), SL(1,K_NINE) },
  /* drama  */ { SL(0,K_TRI), SL(5,K_TRI), SL(3,K_TRI), SL(2,K_TRI),  SL(6,K_TRI), SL(4,K_TRI), SL(1,K_TRI), SL(3,K_SEV),
                 SL(0,K_SEV), SL(5,K_SEV), SL(4,K_SEV), SL(1,K_SEV),
                 SL(6,K_SEV), SL(2,K_SEV), SL(0,K_SUS4), SL(4,K_SUS4) } };
#undef SL
/* Arp/Pattern rate in beats (quarter notes): 1/4 1/8 1/8T 1/16 1/16T 1/32 1/32T */
static const double RATE_BEATS[7] = { 1.0, 0.5, 1.0 / 3, 0.25, 1.0 / 6, 0.125, 1.0 / 12 };
static const int PATTERN[8] = { 1, 0, 1, 1, 0, 1, 1, 0 };     /* chord hits per step */

static int note_of(int row, int col) { return NOTE_BASE + (row - 1) * 4 + (col % 4) + 16 * (col / 4); }

static pad_t g_pads[NLAY][NPADS];
static int g_pads_init;

static void init_pads(void) {
    if (g_pads_init) return;
    memset(g_pads, 0, sizeof g_pads);
    for (int r = 1; r <= 4; r++)
        for (int c = 0; c < 8; c++) {
            pad_t *p = &g_pads[LAY_ESCALA][note_of(r, c) - NOTE_BASE];
            if (c < 4) {
                static const int lk[4][4] = { { 0, 2, 4, 5 }, { 1, 3, -1, 6 }, { 7, 9, 11, 12 }, { 8, 10, -1, -1 } };
                int s = lk[r - 1][c];
                if (s >= 0) *p = (pad_t){ R_KEY, s };          /* arg = semitone 0..12 */
            }
            else if (r >= 2) *p = (pad_t){ R_CHORD, (4 - r) * 4 + (c - 4) };
            else *p = (pad_t){ R_INV + (c - 4), 0 };
        }
#define SET(r, c, ro, a) g_pads[LAY_PIANO][note_of(r, c) - NOTE_BASE] = (pad_t){ ro, a }
    SET(4,0,R_QUAL,Q_DIM); SET(4,1,R_QUAL,Q_MIN); SET(4,2,R_QUAL,Q_MAJ); SET(4,3,R_QUAL,Q_SUS);
    SET(4,4,R_QUAL,Q_P5); SET(4,5,R_QUAL,Q_SUS2); SET(4,6,R_EXT,E_B9);
    SET(3,0,R_EXT,E_6);    SET(3,1,R_EXT,E_M7M);  SET(3,2,R_EXT,E_M7);   SET(3,3,R_EXT,E_9);
    SET(3,4,R_QUAL,Q_AUG); SET(3,5,R_EXT,E_11); SET(3,6,R_EXT,E_13); SET(3,7,R_STRUM,0);
    static const int white[8] = { 0, 2, 4, 5, 7, 9, 11, 12 };
    for (int c = 0; c < 8; c++) SET(1, c, R_PKEY, white[c]);
    SET(2,0,R_PKEY,1); SET(2,1,R_PKEY,3); SET(2,3,R_PKEY,6); SET(2,4,R_PKEY,8); SET(2,5,R_PKEY,10);
#undef SET
    /* OCR: same keys and last column as KEY, but only 8 buttons on top (row 4 cols 0-3: Dim Min Maj Sus; row 3 cols 0-3: 6 m7 M7 9);
     * the free block rows 3-4 x cols 5-6 picks the inversion directly: top row Normal, Inv 1; second row Inv 2, Inv 3 */
    memcpy(g_pads[LAY_OCR], g_pads[LAY_PIANO], sizeof g_pads[LAY_OCR]);
    for (int r = 3; r <= 4; r++)
        for (int c = 4; c < 8; c++) g_pads[LAY_OCR][note_of(r, c) - NOTE_BASE] = (pad_t){ R_NONE, 0 };
    for (int k = 0; k < 4; k++) g_pads[LAY_OCR][note_of(4 - k / 2, 5 + k % 2) - NOTE_BASE] = (pad_t){ R_INVN, k };
    for (int r = 1; r <= 4; r++)
        for (int c = 0; c < 8; c++) {
            int pi = note_of(r, c) - NOTE_BASE;
            g_pads[LAY_HARM][pi] = (pad_t){ R_DIA, c | (r - 1) << 3 };      /* col = degree 0..7, row = kind */
            if (r >= 2) g_pads[LAY_SET][pi] = (pad_t){ R_SET, (r - 2) * 4 + (c % 4) + 16 * (c / 4) };
        }
    for (int c = 0; c < 4; c++) g_pads[LAY_SET][note_of(1, c) - NOTE_BASE] = (pad_t){ R_SET, 12 + c };   /* row 1 left: extra slots 12-15 */
#define PAD(l, r, c) g_pads[l][note_of(r, c) - NOTE_BASE]
    /* The last column is the same in every layout (top to bottom: Strum, Arp, Bass drop, Hold; red LEDs).
     * What used to live there moves to the bottom row (escala, chordset) (piano: the C' pad is gone, that pad stays empty);
     * the harmonizer drops its I' octave column. */
    for (int k = 0; k < 3; k++) {                       /* escala: Sus4 / mMaj7 / Dim7 (col 7, rows 4..2) -> row 1, cols 4..6 */
        PAD(LAY_ESCALA, 1, 4 + k) = PAD(LAY_ESCALA, 4 - k, 7);
        PAD(LAY_SET, 1, 4 + k) = PAD(LAY_SET, 4 - k, 7);   /* chordset: the octave-up copies of slots 3, 7, 11 */
    }
    for (int l = 0; l < NLAY; l++) {
        PAD(l, 4, 7) = (pad_t){ R_STRUM, 0 }; PAD(l, 3, 7) = (pad_t){ R_ARP, 0 };
        PAD(l, 2, 7) = (pad_t){ R_MODEN, 0 }; PAD(l, 1, 7) = (pad_t){ R_HOLD, 0 };
    }
    /* Direct inversion pads. CHO: rows 4/3 x cols 5/6 (the octave-up copies), same block as OCR.
     * SCL: only the three free black-key spots, so Inv 1-3 there and pressing the lit one again goes back to Normal. */
    for (int k = 0; k < 4; k++) PAD(LAY_SET, 4 - k / 2, 5 + k % 2) = (pad_t){ R_INVN, k };
    PAD(LAY_ESCALA, 4, 2) = (pad_t){ R_INVN, 4 + 1 }; PAD(LAY_ESCALA, 4, 3) = (pad_t){ R_INVN, 4 + 2 };
    PAD(LAY_ESCALA, 2, 2) = (pad_t){ R_INVN, 4 + 3 };
#undef PAD
    g_pads_init = 1;
}

typedef struct {
    int active, chan, vel, deg;
    int chord;                     /* >= 0 chord (escala: CH index), -1 melodic */
    char sfx[24];                  /* chord name suffix */
    int rootn, inv;                /* pressed root note (folded), effective inversion count */
    int n, nc;                     /* total voices, chord voices (rest = bass) */
    uint8_t note[MAXN], sounded[MAXN];
    int arp_step;
    double timer, gate_left;
} key_t_;

typedef struct { int key, idx, vel, delay; } pend_t;

typedef struct { const char *key, *label; size_t off; int lo, hi, def; const char *const *opts; } prm_t;

typedef struct {
    int voicing, mode, rate, ctx, bass;
    int octave, root, scale, bpm, inv_cycle, vel_tilt, bass_drop, layout; /* menu / toggles */
    int last_pad;                                                        /* pad pressed last (-1 = none yet) */
    int hold;                                                            /* chords keep sounding after the pad is released, until the next pad */
    uint8_t latched[NPADS];
    int btn_up;                                  /* set while the current button event is a release */
    int focus;                                                           /* K4 ("mod") edits the last pressed of R_STRUM / R_ARP / R_BDROP / R_INV */
    int usb_chan;                                                       /* 0 = auto (keep the note's channel), 1..16 = force on USB */
    int usb_out;                                                        /* mirror generated notes to the host over USB (External Port) */
    int chordset;                                                       /* Chord Set bank 0..3 */
    int q_held[NQ], e_held[NEXT];                                       /* piano: held buttons */
    int stack[12], nstack;                                              /* held chord pads */
    int pad_down[NPADS];
    key_t_ ky[NPADS];
    pend_t pend[MAXPEND];
    int npend;
    int cnt[16][128];
    uint8_t pt[16][128]; int pt_on;                 /* pass-through notes currently held (not ours to sweep) */
    unsigned used_ch; int sweep; double last_act;   /* idle sweep: channels we sounded on, pending flag, time of last note event */
    uint8_t q[QMAX][3]; int ql[QMAX]; int qh, qn;
    unsigned status_seq;
    char status[40];
    int sample_rate, last_chan;
    unsigned rng;
    double total;                                   /* samples elapsed (tick) */
    int clock_n; double clock_mark, clock_bpm, clock_seen;
    struct clip_view *view;                         /* clip_notes: the clip Movy wants drawn, and a scratch engine to play it on */
} inst_t;

/* A clip stores the pads that were pressed. To draw it as the chords that sound, Movy writes the pads
 * ("tick.gate.pitch,...") to clip_notes and reads the same key back as sounding notes. */
#define CLIP_MAX 256                                /* the answer is made on the audio thread: ~0.5 ms at most on the Move */
#define SLIVER 12                                   /* ticks (a 32nd): shorter leftovers of a chord change are not drawn */
typedef struct { int tick, gate, pitch; } clip_note_t;
typedef struct { int tick, order, i; } clip_ev_t;   /* order at one tick: key up, button up, button down, key down */
struct clip_view { clip_note_t n[CLIP_MAX]; int cnt; clip_ev_t ev[2 * CLIP_MAX]; inst_t sim; };

static const char *const O_VOI[] = { "root", "inv1", "inv2", "open", "drop2", "spread" };
static const char *const O_MODE[] = { "off", "strum", "slop", "arp", "pattern", "harp" };
static const char *const O_OFFON[] = { "off", "on" };
static const char *const O_RATE[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" };
static const char *const O_BASS[] = { "off", "unison", "-1 oct", "-2 oct" };
static const char *const O_ROOT[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
static const char *const O_SCALE[] = { "major", "minor", "dorian", "mixolydian", "harm minor" };
static const char *const O_LAYOUT[] = { "SCL", "KEY", "HAR", "CHO", "OCR" };            /* short names: shown on the Move screen */
static const char *const N_LAYOUT[] = { "SCALE", "KEYBOARD", "HARMONIZER", "CHORDSET", "OCR" };   /* long names: status line */
static const char *const O_UCH[] = { "auto","1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16" };
static const char *const O_SET[] = { "pop", "jazz", "ambient", "drama" };
#define F(f) offsetof(inst_t, f)
static const prm_t PRM[] = {      /* first 8 = knobs K1..K8 */
    { "root",      "Root",     F(root),      0, 11,  0,   O_ROOT },
    { "scale",     "Scale",    F(scale),     0, 4,   0,   O_SCALE },
    { "voicing",   "Voicing",  F(voicing),   0, 5,   0,   O_VOI },
    { "mode",      "Perform",  F(mode),      0, 5,   0,   O_MODE },
    { "hold",      "Hold",     F(hold),      0, 1,   0,   O_OFFON },
    { "rate",      "Rate",     F(rate),      0, 6,   3,   O_RATE },
    { "ctx",       "Time/Gate",F(ctx),       0, 100, 40,  NULL },
    { "bass",      "Bass",     F(bass),      0, 3,   0,   O_BASS },
    { "octave",    "Octave",   F(octave),    -3, 3,  0,   NULL },
    { "bpm",       "BPM",      F(bpm),       40, 240, 120, NULL },
    { "inv_cycle", "Inv cycle",F(inv_cycle), 0, 3,   0,   NULL },
    { "vel_tilt",  "Vel tilt", F(vel_tilt),  -50, 50, 0,  NULL },
    { "bass_drop", "Bass drop",F(bass_drop), 0, 2,   0,   NULL },
    { "layout",    "Layout",   F(layout),    0, 4,   0,   O_LAYOUT },
    { "chordset",  "Chord set",F(chordset),  0, 3,   0,   O_SET },
    { "usb_out",   "USB Out",  F(usb_out),   0, 1,   0,   O_OFFON },
    { "usb_chan",  "USB Ch",   F(usb_chan),  0, 16,  0,   O_UCH },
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
static const host_api_v1_t *g_host;   /* for the USB/external MIDI mirror of the generated notes */
static int q_drain(inst_t *I, uint8_t out[][3], int lens[], int max) {
    int n = 0;
    if (max > OUT_CAP) max = OUT_CAP;
    while (n < max && I->qn > 0) {
        memcpy(out[n], I->q[I->qh], 3); lens[n] = I->ql[I->qh];
        { const uint8_t *q = I->q[I->qh]; int t = q[0] & 0xF0;
          if (I->usb_out && g_host && g_host->midi_send_external && (t == 0x90 || t == 0x80)) {
              uint8_t st = I->usb_chan ? (uint8_t)(t | (I->usb_chan - 1)) : q[0];
              uint8_t pk[4] = { (uint8_t)(0x20 | (t >> 4)), st, q[1], q[2] };
              g_host->midi_send_external(pk, 4);
              pk[0] = (uint8_t)(t >> 4);
              g_host->midi_send_external(pk, 4);
          } }
        I->qh = (I->qh + 1) % QMAX; I->qn--; n++;
    }
    return n;
}

/* ---- voices (refcounted notes) -------------------------------------------- */

static void mark_act(inst_t *I, int chan) { I->used_ch |= 1u << (chan & 15); I->sweep = 1; I->last_act = I->total; }
static void voice_on(inst_t *I, key_t_ *K, int i, int vel) {
    if (K->sounded[i]) return;
    mark_act(I, K->chan);
    int *c = &I->cnt[K->chan][K->note[i]];
    if (*c == 0) {
        uint8_t m[3] = { (uint8_t)(0x90 | K->chan), K->note[i], (uint8_t)clampi(vel, 1, 127) };
        if (!q_push(I, m, 3, 0)) return;
    }
    (*c)++; K->sounded[i] = 1;
}
static void voice_off(inst_t *I, key_t_ *K, int i) {
    if (!K->sounded[i]) return;
    mark_act(I, K->chan);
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
    I->latched[pad] = 0;
    if (!I->ky[pad].active) return;
    key_stop(I, pad);
    I->ky[pad].active = 0;
}

/* Hold: let go of every chord that is only still sounding because of it. */
static void release_latched(inst_t *I) {
    for (int p = 0; p < NPADS; p++) if (I->latched[p]) key_release(I, p);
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
void chordgen_voice(int *m, int n, int inv, int form);
void chordgen_voice(int *m, int n, int inv, int form) {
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

static int in_scale(int scale, int root, int semi) {
    int pc = ((semi - root) % 12 + 12) % 12;
    for (int i = 0; i < 7; i++) if (SCALES[scale][i] == pc) return 1;
    return 0;
}

/* Piano layout (v0.2 rules): chord from the held quality/extension buttons. Returns the
 * number of intervals (1 = single note) and writes the name suffix. */
/* OCR name: triad + extensions as typed ("m7", "M7+9"); 3 extensions = JAZZ, 4 = WTF (Orchid style). */
static void ocr_name(const inst_t *I, const char *tri, char *sfx, int sl) {
    static const char *const en[4] = { "6", "m7", "M7", "9" };
    int idx[4] = { E_6, E_M7M, E_M7, E_9 }, n = 0;
    char ex[24] = "";
    for (int i = 0; i < 4; i++) if (I->e_held[idx[i]]) { n++; if (n <= 2) { if (ex[0]) strcat(ex, "+"); strcat(ex, en[i]); } }
    if (n >= 4) snprintf(sfx, sl, "%s WTF", tri);
    else if (n == 3) snprintf(sfx, sl, "%s JAZZ", tri);
    else if (n) snprintf(sfx, sl, "%s %s", tri, ex);
    else snprintf(sfx, sl, "%s", tri);
}

/* OCR "secret chords": two type buttons held at once. Returns the count or 0 when the pair is not a secret one. */
static int ocr_secret(const inst_t *I, int *iv, char *sfx, int sl) {
    int d = I->q_held[Q_DIM], mi = I->q_held[Q_MIN], ma = I->q_held[Q_MAJ], su = I->q_held[Q_SUS];
    if (d + mi + ma + su != 2) return 0;
    static const int b_su[] = { 0, 2, 5, 7 }, b_dm[] = { 0, 3, 6, 10 }, b_mm[] = { 0, 3, 4, 7 }, b_ds[] = { 0, 5, 6, 10, 21 };
    const int *b; int n; const char *tri;
    if (su && ma)      { b = b_su; n = 4; tri = "sus24"; }
    else if (d && mi)  { b = b_dm; n = 4; tri = "m7b5"; }
    else if (ma && mi) { b = b_mm; n = 4; tri = "m/M"; }
    else if (d && su)  { b = b_ds; n = 5; tri = "alt"; }
    else return 0;
    int k = 0;
    for (int i = 0; i < n; i++) iv[k++] = b[i];
    int add[4] = { I->e_held[E_6] ? 9 : -1, I->e_held[E_M7M] ? 10 : -1, I->e_held[E_M7] ? 11 : -1, I->e_held[E_9] ? 14 : -1 };
    if (add[2] >= 0) add[1] = -1;                         /* M7 wins over m7 */
    for (int a = 0; a < 4; a++) {
        if (add[a] < 0) continue;
        int dup = 0;
        for (int i = 0; i < k; i++) dup |= iv[i] == add[a];
        if (add[a] == 11) for (int i = 0; i < k; i++) if (iv[i] == 10) { iv[i] = 11; dup = 1; }
        if (!dup && k < MAXN - 2) iv[k++] = add[a];
    }
    ocr_name(I, tri, sfx, sl);
    return k;
}

static int piano_chord(const inst_t *I, int *iv, char *sfx, int sl) {
    if (I->layout == LAY_OCR) { int n = ocr_secret(I, iv, sfx, sl); if (n) return n; }
    int any_ext = 0;
    for (int e = 0; e < NEXT; e++) any_ext |= I->e_held[e];
    int q = -1;                       /* priority Sus2 > Sus > 5 > Dim > Min > Aug > Maj */
    if (I->q_held[Q_SUS2]) q = Q_SUS2;
    else if (I->q_held[Q_SUS]) q = Q_SUS;
    else if (I->q_held[Q_P5]) q = Q_P5;
    else if (I->q_held[Q_DIM]) q = Q_DIM;
    else if (I->q_held[Q_MIN]) q = Q_MIN;
    else if (I->q_held[Q_AUG]) q = Q_AUG;
    else if (I->q_held[Q_MAJ]) q = Q_MAJ;
    else if (any_ext) q = Q_MAJ;
    sfx[0] = 0;
    iv[0] = 0;
    if (q < 0) return 1;

    int e6 = I->e_held[E_6], m7 = I->e_held[E_M7M], M7 = I->e_held[E_M7], e9 = I->e_held[E_9];
    int e11 = I->e_held[E_11], e13 = I->e_held[E_13], b9 = I->e_held[E_B9];
    if (M7) m7 = 0;                                       /* M7 wins over m7 */
    int sev = M7 || m7;
    int third, fifth;
    switch (q) {
    case Q_DIM: third = 3; fifth = 6; break;
    case Q_MIN: third = 3; fifth = 7; break;
    case Q_SUS: third = 5; fifth = 7; break;
    case Q_SUS2: third = 2; fifth = 7; break;
    case Q_P5: third = -1; fifth = 7; break;
    case Q_AUG: third = 4; fifth = 8; break;
    default:    third = 4; fifth = 7; break;
    }
    int n = 0;
    iv[n++] = 0;
    int sus2 = (q == Q_SUS && e9 && !sev);               /* Sus+9 = sus2 (4th replaced) */
    if (third >= 0) iv[n++] = sus2 ? 2 : third;
    iv[n++] = fifth;
    int dim7 = (q == Q_DIM && e6 && !sev) || (I->layout == LAY_OCR && q == Q_DIM && m7 && !M7);   /* OCR: Dim + m7 = dim7 */
    int add6 = e6 && !dim7;
    if (dim7)                  iv[n++] = 9;
    else if (q == Q_DIM && m7) iv[n++] = 10;              /* half diminished */
    else if (sev)              iv[n++] = M7 ? 11 : 10;
    if (add6)                  iv[n++] = 9;
    if (e9 && !sus2)           iv[n++] = 14;
    if (b9)                    iv[n++] = 13;
    if (e11)                   iv[n++] = 17;
    if (e13)                   iv[n++] = 21;

    char nm[24] = "";
    switch (q) {
    case Q_MAJ:
        if (M7)       snprintf(nm, sizeof nm, "%s", e9 ? "maj9" : "maj7");
        else if (m7)  snprintf(nm, sizeof nm, "%s", e9 ? "9" : "7");
        else if (e6)  snprintf(nm, sizeof nm, "%s", e9 ? "6/9" : "6");
        else if (e9)  snprintf(nm, sizeof nm, "add9");
        add6 = add6 && sev;
        break;
    case Q_MIN:
        if (M7)       snprintf(nm, sizeof nm, "%s", e9 ? "mMaj9" : "mMaj7");
        else if (m7)  snprintf(nm, sizeof nm, "%s", e9 ? "m9" : "m7");
        else if (e6)  snprintf(nm, sizeof nm, "%s", e9 ? "m6/9" : "m6");
        else if (e9)  snprintf(nm, sizeof nm, "madd9");
        else          snprintf(nm, sizeof nm, "m");
        add6 = add6 && sev;
        break;
    case Q_DIM:
        if (dim7)     snprintf(nm, sizeof nm, "dim7");
        else if (m7)  snprintf(nm, sizeof nm, "%s", e9 ? "m9b5" : "m7b5");
        else if (M7)  snprintf(nm, sizeof nm, "dimM7");
        else          snprintf(nm, sizeof nm, "dim");
        if (e9 && !m7) strncat(nm, "add9", sizeof nm - strlen(nm) - 1);
        add6 = add6 && sev;
        break;
    case Q_SUS:
        if (sus2)     snprintf(nm, sizeof nm, "%s", e6 ? "6sus2" : "sus2");
        else if (M7)  snprintf(nm, sizeof nm, "%s", e9 ? "maj9sus4" : "maj7sus4");
        else if (m7)  snprintf(nm, sizeof nm, "%s", e9 ? "9sus4" : "7sus4");
        else if (e6)  snprintf(nm, sizeof nm, "6sus4");
        else          snprintf(nm, sizeof nm, "sus4");
        add6 = 0;
        break;
    case Q_SUS2:
        if (M7)       snprintf(nm, sizeof nm, "%s", e9 ? "maj9sus2" : "maj7sus2");
        else if (m7)  snprintf(nm, sizeof nm, "%s", e9 ? "9sus2" : "7sus2");
        else          snprintf(nm, sizeof nm, "%s", e6 ? "6sus2" : e9 ? "sus2add9" : "sus2");
        add6 = 0;
        break;
    case Q_P5:
        if (M7)       snprintf(nm, sizeof nm, "5maj7");
        else if (m7)  snprintf(nm, sizeof nm, "57");
        else          snprintf(nm, sizeof nm, "5");
        add6 = add6 && sev;
        break;
    default: /* aug */
        if (M7)       snprintf(nm, sizeof nm, "maj7#5");
        else if (m7)  snprintf(nm, sizeof nm, "aug7");
        else          snprintf(nm, sizeof nm, "aug");
        if (e6) strncat(nm, "6", sizeof nm - strlen(nm) - 1);
        if (e9) strncat(nm, "add9", sizeof nm - strlen(nm) - 1);
        add6 = 0;
        break;
    }
    if (add6) strncat(nm, "add6", sizeof nm - strlen(nm) - 1);
    if (b9) strncat(nm, sev ? "b9" : "addb9", sizeof nm - strlen(nm) - 1);
    if (e11) strncat(nm, "add11", sizeof nm - strlen(nm) - 1);
    if (e13) strncat(nm, sev ? "(13)" : "add13", sizeof nm - strlen(nm) - 1);
    snprintf(sfx, sl, "%s", nm);
    if (I->layout == LAY_OCR) ocr_name(I, q == Q_DIM ? "dim" : q == Q_MIN ? "m" : q == Q_SUS ? "sus" : "", sfx, sl);
    return n;
}

/* Diatonic chord (harmonizer / chord set): stacked scale thirds from `deg` (0..7, 7 = octave),
 * or fixed sus intervals from that degree's note. Fills m[] with intervals above the chord root,
 * returns the count; *rootn = chord root note, sfx = quality name. */
static int dia_chord(const inst_t *I, int up, int deg, int kind, int *m, int *rootn, char *sfx, int sl) {
    const int *sc = SCALES[I->scale];
    int base = KEY_BASE + 12 * I->octave + 12 * up + I->root;
    int r = base + sc[deg % 7] + 12 * (deg / 7), n;
    *rootn = fold(r);
    if (kind == K_SUS2 || kind == K_SUS4) {
        n = 3; m[0] = 0; m[1] = kind == K_SUS2 ? 2 : 5; m[2] = 7;
        snprintf(sfx, sl, "%s", kind == K_SUS2 ? "sus2" : "sus4");
        return n;
    }
    n = kind == K_TRI ? 3 : kind == K_SEV ? 4 : 5;
    for (int k = 0; k < n; k++) { int i = deg + 2 * k; m[k] = base + sc[i % 7] + 12 * (i / 7) - r; }
    int nm = n > 4 ? 4 : n;
    sfx[0] = 0;
    for (int c = 0; c < 12; c++) {
        if (CH[c].n != nm) continue;
        int ok = 1;
        for (int k = 0; k < nm; k++) ok &= CH[c].iv[k] == m[k];
        if (ok) { snprintf(sfx, sl, "%s%s", CH[c].sfx, n > 4 ? "+9" : ""); break; }
    }
    return n;
}

static int active_chord(const inst_t *I) { return I->nstack ? I->stack[I->nstack - 1] : -1; }

static void key_build(inst_t *I, key_t_ *K) {
    int piano = I->layout == LAY_PIANO || I->layout == LAY_OCR, dia = I->layout == LAY_HARM || I->layout == LAY_SET;
    int root = fold(KEY_BASE + 12 * I->octave + K->deg);          /* deg = semitone 0..12, both layouts */
    int m[MAXN], n, ch;
    memset(K->note, 0, sizeof K->note); memset(K->sounded, 0, sizeof K->sounded);
    K->sfx[0] = 0;
    if (dia) {
        int deg = K->deg & 7, kind = K->deg >> 3 & 7, up = 0;
        if (I->layout == LAY_SET) {
            int s = K->deg & 15; up = K->deg >> 4 & 1;
            deg = BANKS[I->chordset][s].deg; kind = BANKS[I->chordset][s].kind;
        }
        n = dia_chord(I, up, deg, kind, m, &root, K->sfx, sizeof K->sfx);
        ch = 0;
    } else if (piano) {
        n = piano_chord(I, m, K->sfx, sizeof K->sfx);
        ch = n > 1 ? 0 : -1;
    } else {
        ch = active_chord(I);
        n = ch >= 0 ? CH[ch].n : 1;
        if (ch >= 0) { snprintf(K->sfx, sizeof K->sfx, "%s", CH[ch].sfx); for (int i = 0; i < n; i++) m[i] = CH[ch].iv[i]; }
    }
    K->chord = ch; K->rootn = root; K->inv = 0;
    if (ch < 0) { K->note[0] = (uint8_t)root; K->n = K->nc = 1; return; }
    for (int i = 0; i < n; i++) m[i] += root;
    int inv = I->inv_cycle + (I->voicing == 1 ? 1 : I->voicing == 2 ? 2 : 0);
    chordgen_voice(m, n, inv, I->voicing);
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
    } else if (I->mode == M_HARP) {                     /* ping-pong sweep: up through the chord, then back down */
        int cyc = 2 * K->nc - 2, p = K->arp_step % cyc;
        int i = p < K->nc ? p : cyc - p;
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
/* The status text is the Movy toast: it shows which performance modes are on, never chord names. */
static void mode_text(const inst_t *I, char b[40]) {
    b[0] = 0;
    const char *sep = "";
    if (I->mode == M_STRUM) { strcat(b, "STRUM"); sep = " | "; }
    else if (I->mode == M_ARP) { strcat(b, "ARP"); sep = " | "; }
    else if (I->mode == M_SLOP) { strcat(b, "SLOP"); sep = " | "; }
    else if (I->mode == M_PATTERN) { strcat(b, "PATTERN"); sep = " | "; }
    else if (I->mode == M_HARP) { strcat(b, "HARP"); sep = " | "; }
    if (I->hold) { strcat(b, sep); strcat(b, "HOLD"); sep = " | "; }
    if (I->bass_drop) { size_t l = strlen(b); snprintf(b + l, 40 - l, "%sBASS DROP %d", sep, I->bass_drop); sep = " | "; }
    if (I->inv_cycle) { size_t l = strlen(b); snprintf(b + l, 40 - l, "%sINV %d", sep, I->inv_cycle); }
    if (!b[0]) snprintf(b, 40, "NORMAL");
}
static void bump_modes(inst_t *I) {
    char b[40];
    mode_text(I, b);
    bump_status(I, b);
}

static void key_press(inst_t *I, int pad, int chan, int vel) {
    key_release(I, pad);
    key_t_ *K = &I->ky[pad];
    memset(K, 0, sizeof *K);
    K->active = 1; K->chan = chan & 15; K->vel = vel; K->deg = g_pads[I->layout][pad].arg;
    I->last_chan = K->chan; I->last_pad = pad;
    key_build(I, K);
    key_trigger(I, pad);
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
}

static void revoice_held(inst_t *I) {
    for (int p = 0; p < NPADS; p++) if (I->ky[p].active) key_revoice(I, p);
}

/* Chord / quality / extension buttons only change keys still physically held: a latched (Hold) chord keeps its notes. */
static void revoice_live(inst_t *I) {
    if (I->hold && I->btn_up) return;                /* Hold: letting go of a button keeps the chord that is sounding */
    for (int p = 0; p < NPADS; p++) if (I->ky[p].active && !I->latched[p]) key_revoice(I, p);
}

static void set_mode(inst_t *I, int m);
static void set_one(inst_t *I, const char *k, const char *v, int notify);
/* Shared by the pads and the Move's own buttons (step row / arrows, Movy ui module-feedback). */
static void shift_octave(inst_t *I, int dir) {
    int v = clampi(I->octave + dir, -3, 3);
    if (v != I->octave) { I->octave = v; revoice_held(I); }
    char b[40]; snprintf(b, sizeof b, "Octave: %d", I->octave); bump_status(I, b);
}
static void toggle_role(inst_t *I, int role) {
    if (role == R_STRUM || role == R_ARP || role == R_BDROP || role == R_INV) I->focus = role;
    if (role == R_HOLD) { set_one(I, "hold", I->hold ? "off" : "on", 0); bump_modes(I); return; }
    switch (role) {
    case R_INV:   I->inv_cycle = (I->inv_cycle + 1) % 4; revoice_held(I); bump_modes(I); break;
    case R_STRUM: set_mode(I, I->mode == M_STRUM ? M_OFF : M_STRUM); break;
    case R_ARP:   set_mode(I, I->mode == M_ARP ? M_OFF : M_ARP); break;
    case R_BDROP: I->bass_drop = (I->bass_drop + 1) % 3; revoice_held(I); bump_modes(I); break;
    default: break;
    }
}
/* Step buttons 1-12 (index 0-11) = root note C..B (all layouts). */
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
    I->sample_rate = 44100; I->rng = 2463534242u; I->focus = R_STRUM; I->last_pad = -1;
    I->view = calloc(1, sizeof *I->view);
    return I;
}
static void ck_destroy(void *p) { if (p) free(((inst_t *)p)->view); free(p); }   /* no output channel here: callers should send CC123/stop first */

static void stack_remove(inst_t *I, int c) {
    for (int i = 0; i < I->nstack; i++)
        if (I->stack[i] == c) { memmove(I->stack + i, I->stack + i + 1, (I->nstack - i - 1) * sizeof(int)); I->nstack--; return; }
}

static void set_mode(inst_t *I, int m) {
    if (I->mode == m) return;
    I->mode = m;
    restart_held(I);
    bump_modes(I);
}

static int ck_process(void *p, const uint8_t *m, int len, uint8_t out[][3], int lens[], int max) {
    inst_t *I = p;
    if (!I || len < 1 || max < 1) return 0;
    int st = m[0] & 0xF0;
    int is_note = (st == 0x90 || st == 0x80) && len >= 3;
#ifdef CHORDGEN_STOCK_PADS
    uint8_t mm[3];
#endif
#ifdef CHORDGEN_STOCK_PADS
    { static int nlog; if (nlog < 400) { FILE *lf = fopen("/data/UserData/schwung/chordgen-debug.log", "a");
        if (lf) { fprintf(lf, "in len=%d %02x %02x %02x\n", len, m[0], len > 1 ? m[1] : 0, len > 2 ? m[2] : 0); fclose(lf); nlog++; } } }
    if (is_note && m[1] >= 68 && m[1] <= 99) {      /* stock Move pad notes (Schwung without Movy): 8 per row, bottom-left = 68 */
        int n = m[1] - 68;
        mm[0] = m[0]; mm[1] = (uint8_t)note_of(n / 8 + 1, n % 8); mm[2] = m[2];
        m = mm;
    }
#endif
    if (is_note && st == 0x90 && m[2] > 0 && (m[1] < NOTE_BASE || m[1] >= NOTE_BASE + NPADS)) {
    }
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
        if (is_note) {
            int on = st == 0x90 && m[2] > 0, c = m[0] & 15;
            if (on && !I->pt[c][m[1]]) { I->pt[c][m[1]] = 1; I->pt_on++; }
            else if (!on && I->pt[c][m[1]]) { I->pt[c][m[1]] = 0; I->pt_on--; }
        }
        q_push(I, m, len, st == 0x80);
        return q_drain(I, out, lens, max);
    }
    int pad = m[1] - NOTE_BASE, down = (st == 0x90 && m[2] > 0);
    pad_t d = g_pads[I->layout][pad];
    I->pad_down[pad] = down;
    switch (d.role) {
    case R_KEY: case R_PKEY: case R_DIA: case R_SET:
        if (down) { release_latched(I); key_press(I, pad, m[0] & 15, m[2]); }
        else if (I->hold && I->ky[pad].active) I->latched[pad] = 1;     /* hold: keep sounding until the next pad */
        else key_release(I, pad);
        break;
    case R_CHORD:
        I->btn_up = !down;
        stack_remove(I, d.arg);
        if (down && I->nstack < 12) I->stack[I->nstack++] = d.arg;
        revoice_live(I);
        break;
    case R_INV:   if (down) toggle_role(I, R_INV); break;
    case R_STRUM: case R_ARP: case R_BDROP: case R_HOLD: if (down) toggle_role(I, d.role); break;
    case R_QUAL:  I->q_held[d.arg] = down; I->btn_up = !down; revoice_live(I); break;
    case R_EXT:   I->e_held[d.arg] = down; I->btn_up = !down; revoice_live(I); break;
    case R_INVN:                                    /* direct inversion pad: arg 0..3 */
        if (down) {
            int v = d.arg & 3;
            if (d.arg & 4 && I->inv_cycle == v) v = 0;               /* toggle pad: press the lit one again = Normal */
            I->focus = R_INV;
            if (I->inv_cycle != v) { I->inv_cycle = v; revoice_held(I); }
            bump_modes(I);
        }
        break;
    case R_MODEN: if (down) set_mode(I, (I->mode + 1) % 6); break;      /* off > strum > slop > arp > pattern > harp */
    case R_INVM: case R_INVP:
        if (down) {
            I->focus = R_INV;
            int v = clampi(I->inv_cycle + (d.role == R_INVP ? 1 : -1), 0, 3);
            if (v != I->inv_cycle) { I->inv_cycle = v; revoice_held(I); }
            bump_modes(I);
        }
        break;
    default: break;
    }
    return q_drain(I, out, lens, max);
}

/* Safety net: once ChordGen has been completely silent for a moment (no key down or latched, nothing pending,
 * no refcount left, no pass-through note held), send All Notes Off on every channel it sounded on. A note-off that
 * a downstream synth or the host lost (fast octave / mode / arp changes) would otherwise hang until a reboot. */
static void idle_sweep(inst_t *I) {
    if (!I->sweep || I->npend || I->qn || I->pt_on) return;
    if (I->total - I->last_act < 0.4 * I->sample_rate) return;
    for (int p = 0; p < NPADS; p++) if (I->ky[p].active) return;
    for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) if (I->cnt[c][n]) return;
    for (int c = 0; c < 16; c++)
        if (I->used_ch >> c & 1) { uint8_t m[3] = { (uint8_t)(0xB0 | c), 123, 0 }; q_push(I, m, 3, 1); }
    I->used_ch = 0; I->sweep = 0;
}

static int ck_tick(void *p, int frames, int sr, uint8_t out[][3], int lens[], int max) {
    inst_t *I = p;
    if (!I) return 0;
    if (sr > 0) I->sample_rate = sr;
    I->total += frames;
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
    idle_sweep(I);
    return q_drain(I, out, lens, max);
}

/* ---- clip_notes: a clip's pads as the notes they sound ---------------------- */

static void clip_store(inst_t *I, const char *v) {
    struct clip_view *V = I->view;
    if (!V) return;
    V->cnt = 0;
    while (*v) {
        char *e; clip_note_t c;
        c.tick = (int)strtol(v, &e, 10); if (e == v || *e != '.') return;
        v = e + 1; c.gate = (int)strtol(v, &e, 10); if (e == v || *e != '.') return;
        v = e + 1; c.pitch = (int)strtol(v, &e, 10); if (e == v) return;
        if (V->cnt == CLIP_MAX) { V->cnt = 0; return; }            /* too long: answer nothing, Movy draws the pads */
        if (c.tick >= 0 && c.gate >= 0 && c.pitch >= 0 && c.pitch < 128) V->n[V->cnt++] = c;
        if (*e != ',') return;
        v = e + 1;
    }
}

static int clip_role(const inst_t *I, int pitch) {
    return pitch < NOTE_BASE || pitch >= NOTE_BASE + NPADS ? R_KEY : g_pads[I->layout][pitch - NOTE_BASE].role;
}
static int put_int(char *b, int v) {                /* snprintf is most of the cost here */
    char t[12]; int n = 0, k = 0;
    do t[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n) b[k++] = t[--n];
    return k;
}
static int put_note(char *b, int n, int len, int tick, int gate, int pitch) {
    if (len - n < 32) return n;
    if (n) b[n++] = ',';
    n += put_int(b + n, tick); b[n++] = '.';
    n += put_int(b + n, gate); b[n++] = '.';
    n += put_int(b + n, pitch); b[n] = 0;
    return n;
}
static int cmp_clip_ev(const void *a, const void *b) {
    const clip_ev_t *x = a, *y = b;
    return x->tick != y->tick ? (x->tick < y->tick ? -1 : 1) : x->order != y->order ? x->order - y->order : x->i - y->i;
}

/* Plays the stored pads on a copy of this instance (its layout, octave, inversion... as they are now) with the
 * perform mode and Hold off, so a strum or an arp draws as the chord it is made of. */
static int clip_render(inst_t *I, char *buf, int len) {
    struct clip_view *V = I->view;
    buf[0] = 0;
    if (!V || !V->cnt) return 0;
    inst_t *S = &V->sim;
    *S = *I; S->view = NULL; S->mode = M_OFF; S->hold = 0; S->usb_out = 0;
    S->npend = S->qn = S->qh = S->nstack = S->pt_on = S->btn_up = 0;
    memset(S->ky, 0, sizeof S->ky); memset(S->cnt, 0, sizeof S->cnt); memset(S->pt, 0, sizeof S->pt);
    memset(S->latched, 0, sizeof S->latched); memset(S->pad_down, 0, sizeof S->pad_down);
    memset(S->q_held, 0, sizeof S->q_held); memset(S->e_held, 0, sizeof S->e_held);
    int ne = 0;
    for (int i = 0; i < V->cnt; i++) {
        const clip_note_t *c = &V->n[i];
        int r = clip_role(I, c->pitch), key = r == R_KEY || r == R_PKEY || r == R_DIA || r == R_SET;
        if (r == R_NONE || r == R_STRUM || r == R_ARP || r == R_HOLD || r == R_MODEN) continue;
        V->ev[ne++] = (clip_ev_t){ c->tick, key ? 3 : 2, i };
        if (c->gate) V->ev[ne++] = (clip_ev_t){ c->tick + c->gate, key ? 0 : 1, i };
    }
    qsort(V->ev, ne, sizeof V->ev[0], cmp_clip_ev);
    int at[128], by_btn[128], n = 0;                 /* sounding notes: start tick (-1 = silent), started by a button */
    for (int i = 0; i < 128; i++) at[i] = -1;
    for (int k = 0; k < ne; k++) {
        const clip_ev_t *e = &V->ev[k];
        int down = e->order >= 2, btn = e->order == 1 || e->order == 2;
        uint8_t m[3] = { (uint8_t)(down ? 0x90 : 0x80), (uint8_t)V->n[e->i].pitch, (uint8_t)(down ? 100 : 0) };
        uint8_t out[OUT_CAP][3]; int lens[OUT_CAP];
        for (int c = ck_process(S, m, 3, out, lens, OUT_CAP); c > 0; c = q_drain(S, out, lens, OUT_CAP))
            for (int i = 0; i < c; i++) {
                int st = out[i][0] & 0xF0, p = out[i][1] & 127;
                if (st == 0x90 && out[i][2]) { if (at[p] < 0) { at[p] = e->tick; by_btn[p] = btn; } continue; }
                if (st != 0x80 && st != 0x90) continue;
                if (at[p] < 0) continue;
                int g = e->tick - at[p];
                if (g > 0 && (g >= SLIVER || !(btn || by_btn[p])))
                    n = put_note(buf, n, len, at[p], g, p);
                at[p] = -1;
            }
    }
    for (int p = 0; p < 128; p++)                    /* still held (being recorded): gate 0, as Movy writes it */
        if (at[p] >= 0) n = put_note(buf, n, len, at[p], 0, p);
    return n;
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
        else if (!strcmp(k, "hold")) { PV(I, p) = nv; if (!nv) release_latched(I); }
        else if (!strcmp(k, "layout")) {
            panic_all(I);                               /* release held notes, then forget held buttons */
            I->nstack = 0;
            memset(I->q_held, 0, sizeof I->q_held); memset(I->e_held, 0, sizeof I->e_held);
            memset(I->pad_down, 0, sizeof I->pad_down);
            PV(I, p) = nv;
            if (notify) { char b[40]; snprintf(b, sizeof b, "Layout: %s", N_LAYOUT[nv]); bump_status(I, b); }
            return;
        }
        else {
            PV(I, p) = nv;
            if (!strcmp(k, "voicing") || !strcmp(k, "bass") || !strcmp(k, "octave") || !strcmp(k, "root") ||
                !strcmp(k, "scale") || !strcmp(k, "chordset") || !strcmp(k, "inv_cycle") || !strcmp(k, "bass_drop")) revoice_held(I);
        }
        if (notify && (!strcmp(k, "mode") || !strcmp(k, "hold") || !strcmp(k, "inv_cycle") || !strcmp(k, "bass_drop"))) { bump_modes(I); return; }
        if (notify) {
            char b[40];
            if (!strcmp(k, "ctx")) {
                if (I->mode >= M_ARP) snprintf(b, sizeof b, "Gate: %d%%", gate_pct(I));
                else snprintf(b, sizeof b, "Strum: %dms", strum_ms(I));
            } else if (p->opts) snprintf(b, sizeof b, "%s: %s", p->label, p->opts[nv - p->lo]);
            else snprintf(b, sizeof b, "%s: %d%s", p->label, nv, "");
            if (!strcmp(k, "root") || !strcmp(k, "scale")) {       /* tell the user where it has no effect */
                if (I->layout != LAY_HARM && I->layout != LAY_SET) snprintf(b + strlen(b), sizeof b - strlen(b), " (HAR/CHO)");
            } else if (!strcmp(k, "chordset") && I->layout != LAY_SET) snprintf(b + strlen(b), sizeof b - strlen(b), " (CHO only)");
            bump_status(I, b);
        }
        return;
    }
}

/* K4 "mod": one knob whose meaning follows the last pressed toggle (0..60). Strum / Arp: the shared ctx
 * (strum ms / gate %, ~1.7 per step); Bass drop: 0-2; Inv: 0-3. The footer and the toast say which one it is. */
static int mod_get(const inst_t *I) {
    switch (I->focus) {
    case R_BDROP: return I->bass_drop * 30;
    case R_INV:   return I->inv_cycle * 20;
    default:      return (I->ctx * 60 + 50) / 100;
    }
}
static void mod_text(const inst_t *I, char *b, size_t n) {
    switch (I->focus) {
    case R_ARP:   snprintf(b, n, "GATE %d%%", gate_pct(I)); break;
    case R_BDROP: snprintf(b, n, "BDROP %d", I->bass_drop); break;
    case R_INV:   snprintf(b, n, "INV %d", I->inv_cycle); break;
    default:      snprintf(b, n, "STRUM %dMS", strum_ms(I)); break;
    }
}
static void footer_text(const inst_t *I, char b[56]) {
    char m[32] = "", k[24];
    const char *mo = I->mode == M_STRUM ? "STRUM" : I->mode == M_ARP ? "ARP" : I->mode == M_SLOP ? "SLOP" : I->mode == M_PATTERN ? "PAT" : I->mode == M_HARP ? "HARP" : "";
    size_t l = (size_t)snprintf(m, sizeof m, "%s", mo);
    if (I->hold) l += (size_t)snprintf(m + l, sizeof m - l, "%sHOLD", l ? " " : "");
    if (I->bass_drop) l += (size_t)snprintf(m + l, sizeof m - l, "%sBD%d", l ? " " : "", I->bass_drop);
    if (I->inv_cycle) snprintf(m + l, sizeof m - l, "%s" "INV%d", l ? " " : "", I->inv_cycle);
    mod_text(I, k, sizeof k);
    snprintf(b, 56, "%s|%s", m[0] ? m : "NORMAL", k);       /* <= 32 chars: the Move font is 4 px wide */
}
/* Header text (shown after the track label): the root, plus the chord that is sounding. */
static void header_text(const inst_t *I, char *b, size_t n) {
    int p = -1;
    if (I->last_pad >= 0 && I->ky[I->last_pad].active) p = I->last_pad;
    else for (int q = NPADS - 1; q >= 0; q--) if (I->ky[q].active) { p = q; break; }
    if (p < 0) { snprintf(b, n, "%s", O_ROOT[I->root]); return; }
    const key_t_ *K = &I->ky[p];
    char nm[40];
    size_t l = (size_t)snprintf(nm, sizeof nm, "%s%s", O_ROOT[((K->rootn % 12) + 12) % 12], K->chord >= 0 ? K->sfx : "");
    if (K->chord >= 0 && K->inv > 0 && l < sizeof nm - 6) snprintf(nm + l, sizeof nm - l, " /%d", K->inv);
    snprintf(b, n, "%s | %s", O_ROOT[I->root], nm);
}
static void set_one(inst_t *I, const char *k, const char *v, int notify);
static void mod_set(inst_t *I, int v) {
    v = clampi(v, 0, 60);
    char t[16];
    switch (I->focus) {
    case R_BDROP: snprintf(t, sizeof t, "%d", v * 3 / 61); set_one(I, "bass_drop", t, 0); break;
    case R_INV:   snprintf(t, sizeof t, "%d", v * 4 / 61); set_one(I, "inv_cycle", t, 0); break;
    default:      snprintf(t, sizeof t, "%d", (v * 100 + 30) / 60); set_one(I, "ctx", t, 0); break;
    }
    char b[40]; mod_text(I, b, sizeof b); bump_status(I, b);
}

static void ck_set(void *p, const char *k, const char *v) {
    inst_t *I = p;
    if (!I || !k || !v) return;
    if (!strcmp(k, "panic")) { panic_all(I); return; }
    if (!strcmp(k, "mod")) { mod_set(I, atoi(v)); return; }
    if (!strcmp(k, "state")) {
        for (int i = 0; i < NPRM; i++) {
            char q[40]; snprintf(q, sizeof q, "\"%s\":", PRM[i].key);
            const char *f = strstr(v, q);
            if (f) { char b[16]; snprintf(b, sizeof b, "%d", atoi(f + strlen(q))); set_one(I, PRM[i].key, b, 0); }
        }
        return;
    }
    /* Move's own buttons (Movy ui module-feedback): step press, release (ignored), Left/Right arrows = octave -/+ */
    if (!strcmp(k, "step_press")) { int b = atoi(v); if (b >= 0 && b < 12) { char t[8]; snprintf(t, sizeof t, "%d", b); set_one(I, "root", t, 1); } return; }
    if (!strcmp(k, "step_up")) return;
    if (!strcmp(k, "clip_notes")) { clip_store(I, v); return; }
    if (!strcmp(k, "step_bank")) {                      /* Move < / > buttons (ui bank arrows): inversion -/+ */
        int d = atoi(v);
        if (d) I->focus = R_INV;
        if (d) { int nv = clampi(I->inv_cycle + (d > 0 ? 1 : -1), 0, 3); if (nv != I->inv_cycle) { I->inv_cycle = nv; revoice_held(I); } bump_modes(I); }
        return;
    }
    if (!strcmp(k, "octave_step")) { int d = atoi(v); if (d) shift_octave(I, d > 0 ? 1 : -1); return; }   /* Move + / - buttons */
    set_one(I, k, v, 1);
}

/* palette indices (same as movy-looper) */
enum { L_OFF = 0, L_ORANGE = 3, L_YELLOW = 7, L_BRIGHT_YELLOW = 8, L_LIME = 9, L_CYAN = 14, L_PURPLE = 20,
       L_PINK = 26, L_ROYAL_BLUE = 17, L_BLUE = 125, L_GREEN_PLAY = 126, L_LIGHT_GREY = 118, L_DARK_GREY = 119,
       L_WHITE = 120, L_RED = 127, L_DEEP_RED = 65 };

static int pad_color(const inst_t *I, int pad) {
    pad_t d = g_pads[I->layout][pad];
    switch (d.role) {
    case R_STRUM: case R_ARP: case R_BDROP: case R_INV: case R_HOLD: {      /* last column: always red, bright when on */
        int on = d.role == R_STRUM ? I->mode == M_STRUM : d.role == R_ARP ? I->mode == M_ARP
               : d.role == R_BDROP ? I->bass_drop > 0 : d.role == R_HOLD ? I->hold : I->inv_cycle > 0;
        return on ? L_RED : L_DEEP_RED;
    }
    case R_PKEY: return I->ky[pad].active ? L_WHITE : L_LIGHT_GREY;    /* black keys lit like white ones */
    case R_DIA: case R_SET: {
        static const int kc[NKIND] = { 77, 92, 115, 99, 72 };
        int deg, kind;
        if (d.role == R_DIA) { deg = d.arg & 7; kind = d.arg >> 3 & 7; }
        else { int s = d.arg & 15; deg = BANKS[I->chordset][s].deg; kind = BANKS[I->chordset][s].kind; }
        if (I->ky[pad].active) return L_WHITE;
        return deg % 7 == 0 && kind <= K_SEV ? L_ROYAL_BLUE : kc[kind];
    }
    case R_QUAL: {
        static const int br[NQ] = { L_PINK, L_BLUE, L_YELLOW, L_LIME, L_ORANGE, L_WHITE, L_LIME };
        static const int di[NQ] = { 115, 99, 77, 81, 72, 118, 81 };
        return I->q_held[d.arg] ? br[d.arg] : di[d.arg];
    }
    case R_EXT:   return I->e_held[d.arg] ? L_CYAN : 92;
    /* lit = that direction does something now (Inv- only above 0, Inv+ only below 3) */
    case R_MODEN: return I->mode >= M_SLOP && I->mode != M_ARP ? L_ORANGE : L_DARK_GREY;   /* lit for slop / pattern / harp (strum and arp have their own pads) */
    case R_INVN: return I->inv_cycle == (d.arg & 3) ? L_BRIGHT_YELLOW : 74;
    case R_INVM: return I->inv_cycle > 0 ? L_BRIGHT_YELLOW : 74;
    case R_INVP: return I->inv_cycle < 3 ? L_BRIGHT_YELLOW : 74;
    case R_KEY:
        if (I->ky[pad].active) return L_WHITE;
        if (d.arg % 12 == I->root) return L_ROYAL_BLUE;
        return in_scale(I->scale, I->root, d.arg) ? L_LIGHT_GREY : L_DARK_GREY;
    case R_CHORD: {
        static const int br[3] = { L_YELLOW, L_CYAN, L_PINK }, di[3] = { 77, 92, 115 };
        int on = 0;
        for (int i = 0; i < I->nstack; i++) on |= I->stack[i] == d.arg;
        return on ? br[d.arg / 4] : di[d.arg / 4];
    }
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
    if (!strcmp(k, "hdr_text")) { char t[64]; header_text(I, t, sizeof t); RET("%s", t); }       /* shown at the top of the screen on every page */
    if (!strcmp(k, "footer")) { char t[56]; footer_text(I, t); RET("%s", t); }
    if (!strcmp(k, "mod")) RET("%d", mod_get(I));
    if (!strcmp(k, "clip_notes")) return clip_render(I, buf, len);
    if (!strcmp(k, "step_bank")) RET("0");               /* >= 0 tells the ui the < > arrows are ours (inversion) */
    if (!strcmp(k, "pad_leds")) {
        char hx[NPADS * 2 + 1];
        for (int v = 0; v < NPADS; v++) snprintf(hx + v * 2, 3, "%02X", pad_color(I, v));
        RET("%s", hx);
    }
    if (!strcmp(k, "step_leds")) {                       /* 16 buttons, hex palette index each; 1-12 = root C..B (selected blue, naturals grey, sharps dim) */
        char hx[33]; memset(hx, '0', 32); hx[32] = 0;
        static const int sharp[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
        for (int b = 0; b < 12; b++) {
            int c = b == I->root ? L_ROYAL_BLUE : sharp[b] ? L_DARK_GREY : L_LIGHT_GREY;
            char t[3]; snprintf(t, sizeof t, "%02X", c); memcpy(hx + b * 2, t, 2);
        }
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
        if (n < len) n += snprintf(buf + n, len - n, ",{\"key\":\"mod\",\"name\":\"Mod\",\"type\":\"int\",\"min\":0,\"max\":60,\"step\":1}]");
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

midi_fx_api_v1_t *move_midi_fx_init(const struct host_api_v1 *host) { g_host = (const host_api_v1_t *)host; return &g_api; }
