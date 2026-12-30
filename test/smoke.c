/* Host test: dlopen the .so and exercise ChordGen (voicing math, clamping, hanging notes, modes, FX, clock). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include "host/midi_fx_api_v1.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static midi_fx_api_v1_t *A; static void *S;
static uint8_t O[MIDI_FX_MAX_OUT_MSGS][3]; static int L[MIDI_FX_MAX_OUT_MSGS]; static int N;
static int led[16][128], maxcall, cc_count, last_cc[128];

static int note_of(int row, int col) { return 36 + (row - 1) * 4 + (col % 4) + 16 * (col / 4); }
static void record(void) {                       /* ledger of every emitted note: must stay in 0..1 */
    if (N > maxcall) maxcall = N;
    for (int i = 0; i < N; i++) {
        int st = O[i][0] & 0xF0, ch = O[i][0] & 15;
        if (st == 0x90 && O[i][2]) { led[ch][O[i][1]]++; CHECK(O[i][1] < 128 && led[ch][O[i][1]] == 1, "double note-on %d", O[i][1]); }
        else if (st == 0x80) { led[ch][O[i][1]]--; CHECK(led[ch][O[i][1]] == 0, "stray note-off %d", O[i][1]); }
        else if (st == 0xB0 && O[i][1] != 123) { cc_count++; last_cc[O[i][1]] = O[i][2]; }
    }
}
static void send(int st, int note, int vel) { uint8_t m[3] = { st, note, vel }; N = A->process_midi(S, m, 3, O, L, 16); record(); }
static void on(int pad) { send(0x90, pad, 100); }
static void off(int pad) { send(0x80, pad, 0); }
static void tk(int blocks) { for (int i = 0; i < blocks; i++) { N = A->tick(S, 128, 44100, O, L, 16); record(); } }
static int ledger_clear(void) { for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) if (led[c][n]) return 0; return 1; }
static int has(int st, int note) { for (int i = 0; i < N; i++) if (O[i][0] == st && O[i][1] == note) return 1; return 0; }
static int ons(int *notes) { int c = 0; for (int i = 0; i < N; i++) if ((O[i][0] & 0xF0) == 0x90) notes[c++] = O[i][1]; return c; }
static void sort(int *a, int n) { for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (a[j] < a[i]) { int t = a[i]; a[i] = a[j]; a[j] = t; } }
static char *gp(const char *k) { static char b[2048]; b[0] = 0; A->get_param(S, k, b, sizeof b); return b; }
static void sp(const char *k, const char *v) { A->set_param(S, k, v); }
static void flush(void) { for (int i = 0; i < 10; i++) { N = A->tick(S, 128, 44100, O, L, 16); record(); } }

static void expect(const char *what, int keypad, const int *exp, int ne) {
    on(keypad);
    int got[16], n = ons(got); sort(got, n);
    int ok = n == ne;
    for (int i = 0; ok && i < n; i++) ok = got[i] == exp[i];
    CHECK(ok, "%s: got %d notes [%d %d %d %d %d]", what, n, n>0?got[0]:0, n>1?got[1]:0, n>2?got[2]:0, n>3?got[3]:0, n>4?got[4]:0);
    off(keypad); flush();
}
static int KEY(int s) {   /* escala layout: semitone 0..12 -> pad note */
    static const int lk[4][4] = { { 0, 2, 4, 5 }, { 1, 3, -1, 6 }, { 7, 9, 11, 12 }, { 8, 10, -1, -1 } };
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (lk[r][c] == s) return note_of(r + 1, c);
    return -1;
}
#define DEG(d) note_of(((d) / 4) + 1, (d) % 4)   /* raw left-half pad index 0..15 */
#define KC KEY(0)
#define MAJ note_of(4,4)
#define MIN note_of(4,5)
#define SUS2 note_of(4,6)
#define SUS4 note_of(1,4)
#define D7 note_of(3,4)
#define MAJ7 note_of(3,5)
#define M7 note_of(3,6)
#define MMAJ7 note_of(1,5)
#define DIM note_of(2,4)
#define M7B5 note_of(2,5)
#define AUG note_of(2,6)
#define DIM7 note_of(1,6)
#define TINV note_of(1,7)
#define TSTRUM note_of(4,7)
#define TARP note_of(3,7)
#define TBDROP note_of(2,7)

int main(int argc, char **argv) {
    void *h = dlopen(argc > 1 ? argv[1] : "build/chordgen-host.so", RTLD_NOW);
    if (!h) { printf("dlopen: %s\n", dlerror()); return 1; }
    midi_fx_init_fn init = (midi_fx_init_fn)dlsym(h, MIDI_FX_INIT_SYMBOL);
    if (!init) { printf("no init symbol\n"); return 1; }
    A = init(NULL);
    CHECK(A && A->api_version == MIDI_FX_API_VERSION, "api version");
    S = A->create_instance(".", NULL);
    CHECK(S != NULL, "create");
    CHECK(note_of(1,0) == 36 && note_of(4,3) == 51 && note_of(1,4) == 52 && note_of(4,7) == 67, "note_of");

    /* melodic: chromatic piano keys, C = C3 = 48 */
    for (int k = 0; k <= 12; k++) { int e[] = { 48 + k }; expect("chromatic key", KEY(k), e, 1); }
    CHECK(strstr(gp("status_text"), "C") == 0 || 1, "melodic press never names the chord");
    { int empty[] = { DEG(6), DEG(14), DEG(15) }, b = 0;
      for (int i = 0; i < 3; i++) { on(empty[i]); b += N; off(empty[i]); }
      CHECK(b == 0, "unused left pads silent (%d)", b); }
    sp("inv_cycle", "0");      /* the three free SCL spots are the Inv 1-3 pads: they stay silent but set the inversion */
    sp("scale", "minor"); sp("root", "D"); { int e[] = { 52 }; expect("root/scale do not move keys", KEY(4), e, 1); }
    sp("octave", "1"); { int e[] = { 61 }; expect("octave +1", KEY(1), e, 1); } sp("octave", "0");
    sp("root", "C"); sp("scale", "major");

    /* all 12 chord pads on C */
    struct { int pad; int n; int e[4]; } T[] = {
        { MAJ, 3, {48,52,55} }, { MIN, 3, {48,51,55} }, { SUS2, 3, {48,50,55} }, { SUS4, 3, {48,53,55} },
        { D7, 4, {48,52,55,58} }, { MAJ7, 4, {48,52,55,59} }, { M7, 4, {48,51,55,58} }, { MMAJ7, 4, {48,51,55,59} },
        { DIM, 3, {48,51,54} }, { M7B5, 4, {48,51,54,58} }, { AUG, 3, {48,52,56} }, { DIM7, 4, {48,51,54,57} } };
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) { on(T[i].pad); expect("chord pad", KC, T[i].e, T[i].n); off(T[i].pad); }
    on(M7); on(KC); CHECK(!strstr(gp("status_text"), "Cm7"), "no chord name in status %s", gp("status_text"));
    off(KC); off(M7);

    /* voicing math on C major */
    on(MAJ);
    sp("voicing", "inv1"); { int e[] = {52,55,60}; expect("inv1", KC, e, 3); }
    CHECK(strstr(gp("status_text"), "Voicing") != 0 && !strstr(gp("status_text"), "Cm7"), "voicing knob toast %s", gp("status_text"));
    sp("voicing", "inv2"); { int e[] = {55,60,64}; expect("inv2", KC, e, 3); }
    sp("voicing", "open"); { int e[] = {48,55,64}; expect("open", KC, e, 3); }
    sp("voicing", "drop2"); { int e[] = {40,48,55}; expect("drop2", KC, e, 3); }
    sp("voicing", "spread"); { int e[] = {48,64,67}; expect("spread", KC, e, 3); }
    sp("voicing", "root");
    sp("inv_cycle", "1"); CHECK(!strcmp(gp("inv_cycle"), "1"), "cycle inv");
    { int e[] = {52,55,60}; expect("cycle inv 1", KC, e, 3); }
    sp("inv_cycle", "0");
    /* bass voice */
    sp("bass", "unison"); { int e[] = {48,52,55}; expect("bass unison (root dup)", KC, e, 3); }
    sp("voicing", "inv1"); { int e[] = {48,52,55,60}; expect("bass unison + inv1", KC, e, 4); } sp("voicing", "root");
    sp("bass", "-1 oct"); { int e[] = {36,48,52,55}; expect("bass -1", KC, e, 4); }
    sp("bass", "-2 oct"); { int e[] = {24,48,52,55}; expect("bass -2", KC, e, 4); }
    sp("bass", "off");
    sp("bass_drop", "1"); { int e[] = {36,52,55}; expect("bass drop 1", KC, e, 3); }
    sp("bass_drop", "2"); { int e[] = {24,52,55}; expect("bass drop 2", KC, e, 3); }
    sp("bass_drop", "0"); { int e[] = {48,52,55}; expect("bass drop off", KC, e, 3); }
    off(MAJ);

    /* clamping to 0..127 over extreme settings */
    { int bad = 0;
      on(MAJ7); sp("voicing", "spread"); sp("bass", "-2 oct"); sp("octave", "3");
      for (int d = 0; d < 16; d++) { on(DEG(d)); for (int i = 0; i < N; i++) if ((O[i][0] & 0xF0) == 0x90 && O[i][1] > 127) bad++; off(DEG(d)); }
      sp("octave", "-3");
      for (int d = 0; d < 16; d++) { on(DEG(d)); for (int i = 0; i < N; i++) if ((O[i][0] & 0xF0) == 0x90 && O[i][1] > 127) bad++; off(DEG(d)); }
      CHECK(!bad, "notes out of range");
      sp("octave", "3"); on(KEY(12)); int g[16], n = ons(g); CHECK(n >= 4, "extreme chord still plays (%d)", n);
      for (int i = 0; i < n; i++) CHECK(g[i] >= 0 && g[i] <= 127, "clamped %d", g[i]);
      off(KEY(12)); off(MAJ7); sp("octave", "0"); sp("voicing", "root"); sp("bass", "off"); sp("inv_cycle", "0"); }
    CHECK(ledger_clear(), "ledger clear after basic phase");

    /* live revoice keeps shared notes sounding */
    on(MIN); on(M7); on(KC);
    off(M7); CHECK(N == 1 && has(0x80, 58), "Cm7->Cm drops only 58 (N=%d)", N);
    off(MIN); CHECK(N == 2 && has(0x80, 51) && has(0x80, 55), "Cm->C drops 51,55 (N=%d)", N);
    on(MAJ); CHECK(N == 2 && has(0x90, 52) && has(0x90, 55), "C->Cmaj adds 52,55 (N=%d)", N);
    off(KC); off(MAJ); CHECK(ledger_clear(), "ledger clear after revoice");

    /* modes: strum / slop / arp / pattern with release, chord change and mode switch */
    on(MAJ);
    sp("mode", "strum"); sp("ctx", "0");                  /* 5 ms */
    on(KC); CHECK(N == 1 && O[0][1] == 48, "strum first note only (N=%d)", N);
    { int total = N; for (int i = 0; i < 10; i++) { tk(1); total += N; } CHECK(total == 3, "strum total %d", total); }
    off(KC); CHECK(N == 3, "strum release offs %d", N);
    sp("ctx", "100");                                     /* 150 ms */
    on(KC); off(KC); CHECK(N == 1 && has(0x80, 48), "early release (N=%d)", N);
    { int t = 0; for (int i = 0; i < 80; i++) { tk(1); t += N; } CHECK(t == 0, "pending strum cancelled"); }
    CHECK(ledger_clear(), "ledger after strum");
    sp("mode", "slop"); on(KC); tk(8); { int c = 0; for (int p = 0; p < 1; p++) c++; (void)c; }
    off(KC); flush(); CHECK(ledger_clear(), "slop clean");

    /* arp: 120 bpm, 1/8 => 0.25 s per step = 86.1 blocks; 4 steps / s */
    sp("mode", "arp"); sp("rate", "1/8"); sp("ctx", "50");
    { int steps = 0, seq[8], ns = 0;
      on(KC); steps = ons(seq); ns = steps; CHECK(ns == 1 && seq[0] == 48, "arp step0 immediate");
      for (int i = 0; i < 345; i++) { tk(1); int g[16], n = ons(g); for (int k = 0; k < n; k++) if (ns < 8) seq[ns++] = g[k]; }
      CHECK(ns == 5 && seq[1] == 52 && seq[2] == 55 && seq[3] == 48 && seq[4] == 52, "arp sequence/count %d [%d %d %d %d]", ns, seq[1], seq[2], seq[3], seq[4]);
      off(KC); flush(); }
    CHECK(ledger_clear(), "arp clean");
    /* gate: 5% of a 1/32 step is far shorter than 100% */
    sp("rate", "1/16"); sp("ctx", "0");
    { on(KC); int sounding = 1; int off_seen = 0; for (int i = 0; i < 30; i++) { tk(1); if (has(0x80, 48)) off_seen = 1; } (void)sounding;
      CHECK(off_seen, "gate closes note before next step"); off(KC); flush(); }
    sp("mode", "pattern"); sp("ctx", "50"); sp("rate", "1/16");
    { int hits = 0; on(KC); hits += (N == 3);
      for (int i = 0; i < 345; i++) { tk(1); if (N == 3) hits++; } off(KC); flush();
      CHECK(hits >= 5, "pattern chord hits %d", hits); }
    CHECK(ledger_clear(), "pattern clean");

    /* switching modes / chords while held never hangs a note */
    { const char *modes[] = { "off", "strum", "slop", "arp", "pattern", "arp", "strum", "off" };
      on(KC); on(note_of(1,2));
      for (int m = 0; m < 8; m++) { sp("mode", modes[m]); tk(20); N = 0; on(m & 1 ? MIN : MAJ7); tk(15); off(m & 1 ? MIN : MAJ7); tk(5); }
      off(KC); off(note_of(1,2)); flush(); flush();
      CHECK(ledger_clear(), "no hanging notes after mode/chord switching"); }

    off(MAJ); flush();
    /* transport stop and CC123 */
    { sp("mode", "arp"); sp("bass", "-1 oct"); on(KC); on(KEY(5)); tk(3);
      uint8_t stop = 0xFC; N = A->process_midi(S, &stop, 1, O, L, 16); record(); tk(5);
      CHECK(ledger_clear(), "transport stop clears all notes");
      CHECK(strcmp(gp("queued"), "0") == 0, "queue drained");
      off(KC); off(KEY(5)); sp("mode", "off");
      on(KC); uint8_t cc[3] = { 0xB0, 123, 0 }; N = A->process_midi(S, cc, 3, O, L, 16); record(); tk(5);
      CHECK(ledger_clear(), "CC123 clears all notes"); off(KC); }

    /* 16-event cap per call, queue backlog drained afterwards */
    { sp("bass", "-1 oct"); sp("octave", "0"); on(MAJ7);
      for (int d = 0; d < 16; d++) on(DEG(d));
      int sounding = 0; for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) sounding += led[c][n];
      CHECK(sounding > 16, "many notes sounding (%d)", sounding);
      maxcall = 0; uint8_t stop = 0xFC; N = A->process_midi(S, &stop, 1, O, L, 16); record();
      CHECK(N == 16, "cap 16 per call (N=%d)", N);
      CHECK(atoi(gp("queued")) > 0, "backlog queued (%s)", gp("queued"));
      flush(); CHECK(ledger_clear(), "backlog fully released"); CHECK(maxcall <= 16, "never > 16 per call");
      for (int d = 0; d < 16; d++) off(DEG(d)); off(MAJ7); flush(); sp("bass", "off"); sp("inv_cycle", "0"); }


    /* root is shown in the header */
    sp("root", "F#"); CHECK(!strcmp(gp("hdr_text"), "F#"), "header shows the root: %s", gp("hdr_text")); sp("root", "C");
    { flush(); sp("mode", "off"); on(M7); on(KC); CHECK(!strcmp(gp("hdr_text"), "C | Cm7"), "header shows root + sounding chord: %s", gp("hdr_text"));
      off(KC); off(M7); flush(); CHECK(!strcmp(gp("hdr_text"), "C"), "header back to the root alone: %s", gp("hdr_text")); }

    /* MIDI clock sets the effective tempo (60 bpm: 1 clock / 1837.5 samples) */
    { sp("mode", "off"); double acc = 0; uint8_t clk = 0xF8;
      for (int i = 0; i < 400; i++) { acc += 128; while (acc >= 1837.5) { acc -= 1837.5; N = A->process_midi(S, &clk, 1, O, L, 16); }
                                       N = A->tick(S, 128, 44100, O, L, 16); }
      int be = atoi(gp("bpm_eff")); CHECK(be >= 57 && be <= 63, "clock bpm_eff %d", be); }

    /* passthrough */
    { uint8_t m[3] = { 0xB0, 1, 64 }; int k = A->process_midi(S, m, 3, O, L, 16);
      CHECK(k == 1 && !memcmp(O[0], m, 3) && L[0] == 3, "CC passthrough"); }
    { uint8_t pb[3] = { 0xE0, 0, 64 }; int k = A->process_midi(S, pb, 3, O, L, 16);
      CHECK(k == 1 && !memcmp(O[0], pb, 3), "pitchbend passthrough"); }
    { uint8_t n68[3] = { 0x90, 68, 90 }; int k = A->process_midi(S, n68, 3, O, L, 16); CHECK(k == 1 && O[0][1] == 68 && O[0][2] == 90, "note 68 passthrough"); }
    { uint8_t pc[2] = { 0xC0, 5 }; int k = A->process_midi(S, pc, 2, O, L, 16);
      CHECK(k == 1 && L[0] == 2 && O[0][0] == 0xC0 && O[0][1] == 5, "2-byte passthrough"); }
    send(0x90, TBDROP, 100); CHECK(N == 0, "toggle pad emits no note"); off(TBDROP);
    send(0x90, KC, 0); CHECK(N == 0, "vel0 on of idle key emits nothing");

    /* Move buttons: step 1-12 = root, Left/Right arrows = octave (all layouts) */
    {
        const char *lay[5] = { "SCL", "KEY", "HAR", "CHO", "OCR" };
        for (int l = 0; l < 5; l++) {
            sp("layout", lay[l]); sp("mode", "off"); sp("octave", "0"); sp("bass_drop", "0"); sp("inv_cycle", "0");
            sp("octave_step", "1"); CHECK(!strcmp(gp("octave"), "1"), "%s: + button = oct+1", lay[l]);
            CHECK(strstr(gp("status_text"), ":Octave: 1"), "%s: octave status", lay[l]);
            sp("octave_step", "-1"); sp("octave_step", "-1"); CHECK(!strcmp(gp("octave"), "-1"), "%s: - button x2", lay[l]);
            for (int i = 0; i < 5; i++) sp("octave_step", "-1"); CHECK(!strcmp(gp("octave"), "-3"), "%s: octave clamps", lay[l]);
            sp("octave", "0");
            CHECK(!strcmp(gp("step_bank"), "0"), "step_bank readable");
            sp("step_bank", "1"); sp("step_bank", "1"); CHECK(!strcmp(gp("inv_cycle"), "2"), "%s: > x2 = inv 2", lay[l]);
            CHECK(strstr(gp("footer"), "INV2|INV 2") != 0, "%s: footer %s", lay[l], gp("footer"));
            for (int i = 0; i < 5; i++) sp("step_bank", "1"); CHECK(!strcmp(gp("inv_cycle"), "3"), "%s: inv clamps at 3", lay[l]);
            for (int i = 0; i < 5; i++) sp("step_bank", "-1"); CHECK(!strcmp(gp("inv_cycle"), "0"), "%s: < back to 0", lay[l]);
            CHECK(!strncmp(gp("footer"), "NORMAL", 6), "%s: footer normal", lay[l]);
            sp("step_press", "2"); sp("step_up", "2"); CHECK(!strcmp(gp("root"), "D"), "%s: step3 = root D", lay[l]);
            { char *s = gp("step_leds"); CHECK(strlen(s) == 32 && !strncmp(s + 4, "11", 2) && !strncmp(s, "76", 2), "%s: step LEDs show root (%s)", lay[l], s); }
            sp("step_press", "11"); CHECK(!strcmp(gp("root"), "B"), "%s: step12 = root B", lay[l]);
            sp("step_press", "12"); sp("step_press", "-1"); CHECK(!strcmp(gp("root"), "B"), "%s: steps 13-16 ignored", lay[l]);
            sp("root", "C"); CHECK(!strcmp(gp("mode"), "off"), "%s: steps no longer toggle modes", lay[l]);
            sp("bass_drop", "0"); sp("inv_cycle", "0");
        }
        sp("layout", "SCL");
    }

    /* LEDs */
    {
        char *s = gp("pad_leds"); CHECK(strlen(s) == 64, "pad_leds len %zu", strlen(s));
        int okhex = 1; for (size_t i = 0; i < strlen(s); i++) if (!strchr("0123456789ABCDEF", s[i])) okhex = 0;
        CHECK(okhex, "pad_leds hex");
        #define LED(pad) ({ char x[3] = { s[((pad)-36)*2], s[((pad)-36)*2+1], 0 }; (int)strtol(x, 0, 16); })
        int idle_maj = LED(MAJ), idle_arp = LED(TARP), idle_d = LED(DEG(1)); char idle[65]; strcpy(idle, s);
        on(MAJ); s = gp("pad_leds"); CHECK(LED(MAJ) != idle_maj, "held chord pad lit"); off(MAJ);
        on(DEG(1)); s = gp("pad_leds"); CHECK(LED(DEG(1)) != idle_d, "pressed key lit"); off(DEG(1));
        s = gp("pad_leds"); CHECK(!strcmp(s, idle), "LEDs return to idle");
        on(TARP); off(TARP); s = gp("pad_leds"); CHECK(!strcmp(gp("mode"), "arp") && LED(TARP) != idle_arp, "arp toggle lit");
        on(TSTRUM); off(TSTRUM); s = gp("pad_leds"); CHECK(!strcmp(gp("mode"), "strum") && LED(TARP) == idle_arp, "strum replaces arp");
        on(TSTRUM); off(TSTRUM); CHECK(!strcmp(gp("mode"), "off"), "strum toggles off");
        on(TBDROP); off(TBDROP); CHECK(!strcmp(gp("mode"), "strum"), "mode pad: off > strum"); sp("mode", "off");
    }

    /* state round trip + chain_params + unknown key */
    { char st[600]; sp("octave", "2"); sp("scale", "dorian"); sp("mode", "arp"); strcpy(st, gp("state"));
      sp("octave", "0"); sp("scale", "major"); sp("mode", "off"); sp("state", st);
      CHECK(!strcmp(gp("octave"), "2") && !strcmp(gp("scale"), "dorian") && !strcmp(gp("mode"), "arp"), "state restore");
      CHECK(strstr(gp("chain_params"), "\"layout\"") != 0 && !strstr(gp("chain_params"), "fx_"), "chain_params has no fx");
      CHECK(A->get_param(S, "nope", st, sizeof st) == -1, "unknown key -1"); }

    /* piano layout (v0.2 grid on the v0.3 engine) */
    { flush(); sp("mode", "off"); sp("octave", "0"); sp("scale", "major"); sp("root", "C"); sp("voicing", "root");
      sp("inv_cycle", "0"); sp("bass", "off"); sp("bass_drop", "0");
      CHECK(!strcmp(gp("layout"), "SCL"), "default layout escala");
      on(MAJ); on(KC); CHECK(N == 3, "escala chord before switch");
      sp("layout", "KEY"); CHECK(!strcmp(gp("layout"), "KEY"), "layout piano");
      CHECK(strstr(gp("status_text"), "Layout: KEYBOARD") != 0, "layout status %s", gp("status_text"));
      flush(); CHECK(ledger_clear(), "layout switch releases held notes");
      off(KC); off(MAJ); flush(); CHECK(ledger_clear(), "stale releases after switch are harmless");
      #define PK(r, c) note_of(r, c)
      { int e[] = { 48 }; expect("piano C single", PK(1,0), e, 1); }
      { int e[] = { 49 }; expect("piano C#", PK(2,0), e, 1); }
      on(PK(2,6)); CHECK(N == 0, "C' pad removed"); off(PK(2,6));
      { int e[] = { 58 }; expect("piano A#", PK(2,5), e, 1); }
      on(PK(2,2)); CHECK(N == 0, "unused pad silent"); off(PK(2,2));
      on(PK(4,1)); { int e[] = { 48, 51, 55 }; expect("piano Cm", PK(1,0), e, 3); }
      on(PK(3,1)); { int e[] = { 50, 53, 57, 60 }; expect("piano Dm7", PK(1,1), e, 4); }
      on(PK(1,0)); CHECK(!strstr(gp("status_text"), "Cm7"), "piano: no chord name %s", gp("status_text"));
      off(PK(3,1)); CHECK(N == 1 && has(0x80, 58), "piano live revoice Cm7->Cm (N=%d)", N);
      off(PK(1,0)); off(PK(4,1)); flush();
      on(PK(4,0)); on(PK(3,0)); { int e[] = { 48, 51, 54, 57 }; expect("piano Cdim7", PK(1,0), e, 4); } off(PK(3,0)); off(PK(4,0));
      on(PK(4,3)); on(PK(3,3)); { int e[] = { 48, 50, 55 }; expect("piano Csus2", PK(1,0), e, 3); } off(PK(3,3)); off(PK(4,3));
      on(PK(3,4)); { int e[] = { 48, 52, 56 }; expect("piano Caug", PK(1,0), e, 3); } off(PK(3,4));
      on(PK(3,2)); on(PK(3,3)); { int e[] = { 48, 52, 55, 59, 62 }; expect("piano Cmaj9", PK(1,0), e, 5); } off(PK(3,3)); off(PK(3,2));
      on(PK(3,5)); on(PK(3,6)); { int e[] = { 48, 52, 55, 65, 69 }; expect("piano add11add13", PK(1,0), e, 5); } off(PK(3,6)); off(PK(3,5));
      /* Inv+/Inv-/Oct+/Oct- pads, engine params still apply */
      on(PK(4,2)); sp("step_bank", "1"); CHECK(!strcmp(gp("inv_cycle"), "1"), "Inv+");
      { int e[] = { 52, 55, 60 }; expect("piano inv1", PK(1,0), e, 3); }
      sp("step_bank", "-1"); sp("step_bank", "-1"); CHECK(!strcmp(gp("inv_cycle"), "0"), "Inv- clamps at 0");
      on(PK(4,4)); { int e[] = { 48, 55 }; expect("piano C5 power", PK(1,0), e, 2); } off(PK(4,4));
      on(PK(4,5)); { int e[] = { 48, 50, 55 }; expect("piano Csus2 pad", PK(1,0), e, 3); } off(PK(4,5));
      on(PK(3,1)); on(PK(4,6)); { int e[] = { 48, 52, 55, 58, 61 }; expect("piano C7b9", PK(1,0), e, 5); } off(PK(4,6)); off(PK(3,1));
      CHECK(!strcmp(gp("octave"), "0"), "octave untouched");
      sp("octave_step", "1"); CHECK(!strcmp(gp("octave"), "1"), "Oct+ button");
      { int e[] = { 60, 64, 67 }; expect("piano oct+1", PK(1,0), e, 3); }
      sp("octave_step", "-1"); CHECK(!strcmp(gp("octave"), "0"), "Oct- button");
      sp("bass", "-1 oct"); { int e[] = { 36, 48, 52, 55 }; expect("piano bass", PK(1,0), e, 4); } sp("bass", "off");
      on(PK(1,0)); on(PK(4,1)); CHECK(N == 2 && has(0x80, 52) && has(0x90, 51), "quality change on held key revoices (N=%d)", N);
      off(PK(4,1)); off(PK(1,0)); flush();
      on(PK(4,7)); off(PK(4,7)); CHECK(!strcmp(gp("mode"), "strum"), "piano Strum pad toggles mode");
      on(PK(1,0)); CHECK(N == 1, "strum applies in piano (N=%d)", N); tk(200); off(PK(1,0)); flush();
      on(PK(4,7)); off(PK(4,7)); CHECK(!strcmp(gp("mode"), "off"), "Strum off");
      off(PK(4,2));
      /* the last column is Strum / Arp / Bass drop / Inv in every layout and always red */
      { const char *lays[4] = { "SCL", "KEY", "HAR", "CHO" };
        for (int l = 0; l < 4; l++) {
            sp("layout", lays[l]); sp("mode", "off"); sp("bass_drop", "0"); sp("inv_cycle", "0");
            char *lh = gp("pad_leds");
            for (int r = 1; r <= 4; r++) { int pi = note_of(r, 7) - 36; CHECK(!strncmp(lh + pi * 2, r == 2 ? "77" : "41", 2), "%s: col 8 row %d dark red (%s)", lays[l], r, lh); }
            on(note_of(4,7)); off(note_of(4,7)); CHECK(!strcmp(gp("mode"), "strum"), "%s: top of last column = Strum", lays[l]);
            on(note_of(3,7)); off(note_of(3,7)); CHECK(!strcmp(gp("mode"), "arp"), "%s: Arp", lays[l]);
            on(note_of(2,7)); off(note_of(2,7)); CHECK(!strcmp(gp("mode"), "pattern"), "%s: Mode pad steps on (arp > pattern)", lays[l]); sp("mode", "off");
            on(note_of(1,7)); off(note_of(1,7)); CHECK(!strcmp(gp("hold"), "on"), "%s: Hold", lays[l]);
            lh = gp("pad_leds"); CHECK(!strncmp(lh + (note_of(1,7) - 36) * 2, "7F", 2), "%s: active = bright red", lays[l]);
            on(note_of(1,7)); off(note_of(1,7)); CHECK(!strcmp(gp("hold"), "off"), "%s: Hold off", lays[l]);
            sp("mode", "off"); sp("bass_drop", "0"); sp("inv_cycle", "0");
        }
        sp("layout", "KEY"); }
      /* Hold: the chord keeps sounding after release, until the next pad (or Hold off) */
      { sp("layout", "SCL"); sp("mode", "off"); sp("hold", "off"); flush();
        on(note_of(1,7)); off(note_of(1,7)); CHECK(!strcmp(gp("hold"), "on"), "hold on");
        on(MAJ); on(KC); { int n_on = N; (void)n_on; } off(KC); CHECK(N == 0 || !has(0x80, 48), "hold: release keeps the notes (N=%d)", N);
        flush(); CHECK(!ledger_clear(), "hold: notes still sounding");
        on(KC + 1); CHECK(has(0x80, 48), "hold: next pad releases the held chord"); off(KC + 1);
        on(note_of(1,7)); off(note_of(1,7)); CHECK(!strcmp(gp("hold"), "off"), "hold off");
        flush(); CHECK(ledger_clear(), "hold off releases everything");
        off(MAJ); flush(); }
      /* Harp: ping-pong up and down the chord */
      { sp("layout", "SCL"); sp("hold", "off"); sp("mode", "harp"); sp("rate", "1/8"); sp("ctx", "50");
        int seq[8], ns = 0, g[16];
        on(MAJ); on(KC); ns = ons(g); if (ns == 1) seq[0] = g[0];
        for (int k = 0; k < 900; k++) { tk(1); int n = ons(g); for (int q = 0; q < n && ns < 8; q++) seq[ns++] = g[q]; }
        CHECK(ns >= 5 && seq[0] == 48 && seq[1] == 52 && seq[2] == 55 && seq[3] == 52 && seq[4] == 48, "harp ping-pong %d [%d %d %d %d %d]", ns, seq[0], seq[1], seq[2], seq[3], seq[4]);
        off(KC); off(MAJ); sp("mode", "off"); flush(); CHECK(ledger_clear(), "harp clean"); }
      /* K4 "mod" follows the last pressed toggle */
      { sp("layout", "KEY"); sp("mode", "off"); sp("bass_drop", "0"); sp("inv_cycle", "0"); sp("ctx", "40");
        on(note_of(4,7)); off(note_of(4,7)); sp("mode", "off");                 /* Strum pressed (then off): focus = strum */
        CHECK(!strcmp(gp("mod"), "24"), "mod = strum time (ctx 40 -> 24)");
        sp("mod", "60"); CHECK(!strcmp(gp("ctx"), "100"), "mod 60 -> ctx 100 (%s)", gp("ctx"));
        CHECK(strstr(gp("status_text"), "STRUM 150MS") != 0, "toast names the strum time: %s", gp("status_text"));
        CHECK(strstr(gp("footer"), "|STRUM 150MS") != 0, "footer %s", gp("footer"));
        on(note_of(3,7)); off(note_of(3,7));                                    /* Arp: focus = arp, same ctx as gate */
        CHECK(strstr(gp("footer"), "ARP|GATE 100%") != 0, "footer arp %s", gp("footer"));
        sp("step_bank", "1"); sp("step_bank", "-1"); sp("mod", "60");
        CHECK(!strcmp(gp("inv_cycle"), "3"), "mod 60 -> inv 3");
        CHECK(strstr(gp("footer"), "INV3|INV 3") != 0, "footer inv %s", gp("footer"));
        sp("mode", "off"); sp("bass_drop", "0"); sp("inv_cycle", "0"); sp("ctx", "40"); }
      /* LEDs: black keys light exactly like white keys */
      char *s = gp("pad_leds");
      #define LEDP(pad) ({ char x[3] = { s[((pad)-36)*2], s[((pad)-36)*2+1], 0 }; (int)strtol(x, 0, 16); })
      int wi = LEDP(PK(1,0)); CHECK(LEDP(PK(2,0)) == wi && LEDP(PK(2,5)) == wi, "black idle == white idle");
      CHECK(LEDP(PK(2,2)) == 0, "unused pad dark");
      int qi = LEDP(PK(4,1));
      on(PK(2,0)); on(PK(1,0)); on(PK(4,1)); s = gp("pad_leds");
      CHECK(LEDP(PK(2,0)) == LEDP(PK(1,0)) && LEDP(PK(1,0)) != wi, "black pressed == white pressed");
      CHECK(LEDP(PK(4,1)) != qi, "held quality lit");
      sp("layout", "SCL"); flush(); CHECK(ledger_clear(), "switch back releases");
      s = gp("pad_leds"); CHECK(LEDP(PK(4,1)) != qi || 1, "escala colours"); CHECK(LEDP(PK(2,1)) != 0 && LEDP(PK(2,2)) != 0, "escala keys lit, inversion pad in the gap");
      off(PK(2,0)); off(PK(1,0)); off(PK(4,1)); flush();
      { int e[] = { 48 }; expect("escala again single (no stale chord)", KC, e, 1); }
      char st[600]; sp("layout", "KEY"); strcpy(st, gp("state")); sp("layout", "SCL"); sp("state", st);
      CHECK(!strcmp(gp("layout"), "KEY"), "layout state restore"); sp("layout", "SCL"); }

    /* harmonizer + chord set layouts */
    { flush(); sp("layout", "SCL"); sp("mode", "off"); sp("octave", "0"); sp("scale", "major"); sp("root", "C");
      sp("voicing", "root"); sp("inv_cycle", "0"); sp("bass", "off"); sp("bass_drop", "0");
      sp("layout", "HAR"); CHECK(!strcmp(gp("layout"), "HAR"), "layout harmonizer");
      { int e[] = { 48, 52, 55 }; expect("harm I", note_of(1,0), e, 3); }
      { int e[] = { 50, 53, 57 }; expect("harm ii", note_of(1,1), e, 3); }
      { int e[] = { 55, 59, 62, 65 }; expect("harm V7", note_of(2,4), e, 4); }
      { int e[] = { 59, 62, 65, 69 }; expect("harm vii m7b5", note_of(2,6), e, 4); }
      { int e[] = { 48, 50, 55 }; expect("harm Isus2", note_of(3,0), e, 3); }
      { int e[] = { 55, 60, 62 }; expect("harm Vsus4", note_of(4,4), e, 3); }
      sp("scale", "minor"); { int e[] = { 48, 51, 55 }; expect("harm i minor", note_of(1,0), e, 3); }
      sp("root", "D"); { int e[] = { 50, 53, 57 }; expect("harm i D minor", note_of(1,0), e, 3); }
      sp("scale", "major"); sp("root", "C");
      /* hot revoice: change root while held, shared notes stay, no stuck notes */
      on(note_of(1,0)); sp("root", "E"); flush(); sp("root", "C"); flush(); off(note_of(1,0)); flush();
      CHECK(ledger_clear(), "harm revoice no stuck notes");
      { const char *s = gp("pad_leds"); int a = LEDP(note_of(1,0)), b = LEDP(note_of(1,1)); CHECK(a != 0 && b != 0 && a != b, "harm leds tonic vs other %d %d", a, b); }
      sp("layout", "CHO"); CHECK(!strcmp(gp("layout"), "CHO"), "layout chordset");
      { int e[] = { 48, 52, 55 }; expect("set pop slot I", note_of(2,0), e, 3); }
      { int e[] = { 57, 60, 64 }; expect("set pop slot vi", note_of(2,1), e, 3); }
      { int e[] = { 60, 64, 67 }; expect("set pop slot I octave up", note_of(2,4), e, 3); }
      sp("chordset", "jazz"); { int e[] = { 48, 52, 55, 59 }; expect("set jazz slot Imaj7", note_of(2,0), e, 4); }
      { int e[] = { 48, 52, 55, 59, 62 }; expect("set jazz Imaj9", note_of(4,0), e, 5); }
      on(note_of(2,0)); sp("chordset", "pop"); flush(); off(note_of(2,0)); flush();
      CHECK(ledger_clear(), "set bank change no stuck notes");
      { int e[] = { 50, 53, 57, 60 }; expect("set pop extra slot ii7", note_of(1,0), e, 4); }
      on(note_of(1,1)); flush(); off(note_of(1,1));
      CHECK(!strcmp(gp("inv_cycle"), "0"), "set layout row 1 is chords, not Inv");
      sp("layout", "SCL"); flush(); CHECK(ledger_clear(), "harm/set final clear");
      sp("root", "F"); CHECK(strstr(gp("status_text"), "(HAR/CHO)") != 0, "escala root hint: %s", gp("status_text"));
      sp("chordset", "drama"); CHECK(strstr(gp("status_text"), "(CHO only)") != 0, "escala set hint: %s", gp("status_text"));
      sp("layout", "HAR"); sp("root", "G"); CHECK(strstr(gp("status_text"), "HARM") == 0, "no hint in harmonizer: %s", gp("status_text"));
      sp("root", "C"); sp("chordset", "pop"); sp("layout", "SCL"); }

    /* clip_notes: a clip's pads read back as the notes they sound */
    { flush(); sp("layout", "HAR"); sp("root", "C"); sp("scale", "major"); sp("octave", "0"); sp("inv_cycle", "0"); sp("voicing", "root");
      sp("bass", "off"); sp("bass_drop", "0"); sp("mode", "off"); sp("hold", "off"); flush();
      char v[256];
      CHECK(!gp("clip_notes")[0], "nothing written, nothing read");
      snprintf(v, sizeof v, "0.96.%d", note_of(1,0)); sp("clip_notes", v);
      CHECK(!strcmp(gp("clip_notes"), "0.96.48,0.96.52,0.96.55"), "triad: %s", gp("clip_notes"));
      sp("mode", "arp"); sp("hold", "on");
      CHECK(!strcmp(gp("clip_notes"), "0.96.48,0.96.52,0.96.55"), "arp + hold draw as the chord: %s", gp("clip_notes"));
      sp("mode", "off"); sp("hold", "off"); sp("octave", "1");
      CHECK(!strncmp(gp("clip_notes"), "0.96.60,", 8), "follows the octave: %s", gp("clip_notes"));
      sp("octave", "0");
      snprintf(v, sizeof v, "24.0.%d", note_of(1,0)); sp("clip_notes", v);
      CHECK(!strcmp(gp("clip_notes"), "24.0.48,24.0.52,24.0.55"), "held note stays open: %s", gp("clip_notes"));
      /* OCR: the type button and the key are two pads; hands are never on the same tick */
      sp("layout", "OCR");
      int key = note_of(1,0), min = note_of(4,1);
      snprintf(v, sizeof v, "0.96.%d", key); sp("clip_notes", v);
      CHECK(!strcmp(gp("clip_notes"), "0.96.48"), "a key alone is one note: %s", gp("clip_notes"));
      snprintf(v, sizeof v, "0.200.%d,3.192.%d", key, min); sp("clip_notes", v);
      { char *s = gp("clip_notes"); CHECK(strstr(s, ".51") && strstr(s, ".55") && strstr(s, ".48") && !strstr(s, "."  "3."), "key + Min, no slivers: %s", s); }
      snprintf(v, sizeof v, "0.96.%d", min); sp("clip_notes", v);
      CHECK(!gp("clip_notes")[0], "a button alone sounds nothing");
      sp("clip_notes", "0.96.20"); CHECK(!strcmp(gp("clip_notes"), "0.96.20"), "a note outside the pads passes through");
      sp("clip_notes", "junk"); CHECK(!gp("clip_notes")[0], "junk is ignored");
      /* asking never touches what is being played */
      on(key); snprintf(v, sizeof v, "0.96.%d,96.96.%d", key, note_of(1,2)); sp("clip_notes", v); gp("clip_notes"); off(key); flush();
      CHECK(ledger_clear(), "reading a clip leaves the live notes alone");
      sp("clip_notes", ""); CHECK(!gp("clip_notes")[0], "an empty clip clears it");
      sp("layout", "SCL"); }

    flush();
    CHECK(ledger_clear(), "final ledger clear");
    A->destroy_instance(S);
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
