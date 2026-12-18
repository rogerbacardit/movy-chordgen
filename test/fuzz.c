/* Fuzz: random pad/param/mode/octave activity, then release everything; no note may stay on. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include "host/midi_fx_api_v1.h"
static midi_fx_api_v1_t *A; static void *S;
static uint8_t O[16][3]; static int L[16], N, led[16][128];

static int cc123;
static void rec(void) {
    for (int i = 0; i < N; i++) {
        if (O[i][0] >> 4 == 0xB && O[i][1] == 123) cc123++;
        int st = O[i][0] & 0xF0, ch = O[i][0] & 15;
        if (st == 0x90 && O[i][2]) led[ch][O[i][1]]++;
        else if (st == 0x80 || (st == 0x90)) led[ch][O[i][1]]--;
    }
}
static void send(int st, int note, int vel, int ch) { uint8_t m[3] = { st | ch, note, vel }; N = A->process_midi(S, m, 3, O, L, 16); rec(); }
static void tk(int n) { for (int i = 0; i < n; i++) { N = A->tick(S, 128, 44100, O, L, 16); rec(); } }
static void sp(const char *k, const char *v) { A->set_param(S, k, v); }
int main(int argc, char **argv) {
    void *h = dlopen(argv[1], RTLD_NOW); if (!h) { puts(dlerror()); return 2; }
    A = ((midi_fx_api_v1_t *(*)(const void *))dlsym(h, "move_midi_fx_init"))(NULL);
    int seeds = argc > 2 ? atoi(argv[2]) : 300, fails = 0;
    const char *modes[] = {"off","strum","arp","slop","pattern","harp"};
    for (int seed = 1; seed <= seeds; seed++) {
        srand(seed); memset(led, 0, sizeof led);
        S = A->create_instance(".", NULL);
        int chan = rand() % 4, held[32] = {0};
        for (int step = 0; step < 400; step++) {
            char v[16]; int r = rand() % 26; if (getenv("SKIP") && strchr(getenv("SKIP"), (char)(65 + r))) r = 19;
            if (r < 6) { int p = rand() % 32; if (held[p]) { send(0x80, 36 + p, 0, chan); held[p] = 0; } else { send(0x90, 36 + p, 1 + rand() % 127, chan); held[p] = 1; } }
            else if (r == 6) { snprintf(v, 16, "%d", rand() % 7 - 3); sp("octave", v); }
            else if (r == 7) sp("mode", modes[rand() % 6]);
            else if (r == 8) { sp("octave_step", rand() % 2 ? "1" : "-1"); }
            else if (r == 9) { snprintf(v, 16, "%d", rand() % 4); sp("voicing", v); }
            else if (r == 10) { snprintf(v, 16, "%d", rand() % 4); sp("bass", v); }
            else if (r == 11) sp("hold", rand() % 2 ? "on" : "off");
            else if (r == 12) { snprintf(v, 16, "%d", rand() % 3); sp("bass_drop", v); }
            else if (r == 13) { snprintf(v, 16, "%d", rand() % 4); sp("inv_cycle", v); }
            else if (r == 14) { snprintf(v, 16, "%d", rand() % 5); sp("layout", v); }
            else if (r == 15) { snprintf(v, 16, "%d", rand() % 12); sp("root", v); }
            else if (r == 16) { snprintf(v, 16, "%d", rand() % 4); sp("chordset", v); }
            else if (r == 17) { snprintf(v, 16, "%d", rand() % 7); sp("rate", v); }
            else if (r == 19) tk(1 + rand() % 40);
            else if (r == 20) sp("step_bank", rand() % 2 ? "1" : "-1");
            else if (r == 21) { snprintf(v, 16, "%d", rand() % 61); sp("mod", v); }
            else if (r == 22) { char st[200]; snprintf(st, sizeof st, "{\"octave\":%d,\"mode\":%d,\"bass\":%d,\"voicing\":%d,\"hold\":%d}", rand() % 7 - 3, rand() % 6, rand() % 4, rand() % 4, rand() % 2); sp("state", st); }
            else if (r == 23) { for (int k = 0; k < 24; k++) { uint8_t c = 0xF8; N = A->process_midi(S, &c, 1, O, L, 16); rec(); tk(1); } }
            else if (r == 24) { snprintf(v, 16, "%d", 40 + rand() % 200); sp("bpm", v); }
            else { N = A->tick(S, 128 * (1 + rand() % 16), 44100, O, L, 16); rec(); }
            /* the host may drain by tick only */
            if (rand() % 3 == 0) tk(1);
        }
        for (int p = 0; p < 32; p++) if (held[p]) send(0x80, 36 + p, 0, chan);
        sp("hold", "off"); tk(400);
        int stuck = 0;
        for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) if (led[c][n]) { if (!stuck) printf("seed %d stuck: ch%d note %d count %d\n", seed, c, n, led[c][n]); stuck++; }
        if (stuck) fails++;
        A->destroy_instance(S);
    }
    /* idle sweep: held key = no All Notes Off; silence = exactly one per used channel */
    S = A->create_instance(".", NULL); memset(led, 0, sizeof led); cc123 = 0;
    send(0x90, 36, 100, 2); tk(400);
    if (cc123) { puts("sweep fired while a key is held"); fails++; }
    send(0x80, 36, 0, 2); tk(400);
    if (cc123 != 1) { printf("sweep: expected 1 All Notes Off after silence, got %d\n", cc123); fails++; }
    tk(400); if (cc123 != 1) { puts("sweep repeated"); fails++; }
    A->destroy_instance(S);
    /* OCR direct inversion pads: rows 4/3, cols 5/6 = Inv 0,1 / 2,3 */
    S = A->create_instance(".", NULL); sp("layout", "OCR");
    { int note_of_[4];
      for (int k = 0; k < 4; k++) { int row = 4 - k / 2, col = 5 + k % 2; note_of_[k] = 36 + (row - 1) * 4 + (col % 4) + 16 * (col / 4); }
      for (int k = 3; k >= 0; k--) { send(0x90, note_of_[k], 100, 0); send(0x80, note_of_[k], 0, 0);
          char b[16] = ""; A->get_param(S, "inv_cycle", b, sizeof b);
          if (atoi(b) != k) { printf("OCR inversion pad %d gave inv_cycle %s\n", k, b); fails++; } } }
    A->destroy_instance(S);
    /* CHO block, SCL toggle pads, mode-cycle pad (col 7 row 2) */
    {
        #define NOTE(r, c) (36 + ((r) - 1) * 4 + ((c) % 4) + 16 * ((c) / 4))
        char b[16];
        S = A->create_instance(".", NULL); sp("layout", "CHO");
        for (int k = 3; k >= 0; k--) { int n = NOTE(4 - k / 2, 5 + k % 2); send(0x90, n, 100, 0); send(0x80, n, 0, 0);
            A->get_param(S, "inv_cycle", b, sizeof b); if (atoi(b) != k) { printf("CHO inv pad %d -> %s\n", k, b); fails++; } }
        A->destroy_instance(S);
        S = A->create_instance(".", NULL); sp("layout", "SCL");
        int sn[3] = { NOTE(4, 2), NOTE(4, 3), NOTE(2, 2) };
        for (int k = 0; k < 3; k++) { send(0x90, sn[k], 100, 0); send(0x80, sn[k], 0, 0);
            A->get_param(S, "inv_cycle", b, sizeof b); if (atoi(b) != k + 1) { printf("SCL inv pad %d -> %s\n", k + 1, b); fails++; }
            send(0x90, sn[k], 100, 0); send(0x80, sn[k], 0, 0);
            A->get_param(S, "inv_cycle", b, sizeof b); if (atoi(b) != 0) { printf("SCL inv pad %d did not toggle back (%s)\n", k + 1, b); fails++; } }
        for (int k = 1; k <= 6; k++) { send(0x90, NOTE(2, 7), 100, 0); send(0x80, NOTE(2, 7), 0, 0);
            A->get_param(S, "mode", b, sizeof b);
            static const char *nm[] = { "off", "strum", "slop", "arp", "pattern", "harp" };
            if (strcmp(b, nm[k % 6])) { printf("mode pad press %d -> %s\n", k, b); fails++; } }
        A->destroy_instance(S);
    }
    printf("fuzz: %d/%d seeds with stuck/unbalanced notes\n", fails, seeds);
    return fails != 0;
}
