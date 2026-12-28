/* Relay edge cases found by a review: a relay must not build a frame that its own decoder rejects, and must not repeat what it already repeated.
 * Build: see the Makefile target hb3-edge. Every check prints FAIL on a miss; the exit status is the number of misses. */
#include "hb3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails = 0;
#define CHECK(name, cond) do { if (!(cond)) { printf("FAIL: %s\n", name); fails++; } } while (0)

static size_t unhex(const char *h, uint8_t *f) { size_t n = 0; unsigned x; while (h[0] && h[1]) { sscanf(h, "%2x", &x); f[n++] = (uint8_t)x; h += 2; } return n; }

int main(void)
{
    uint8_t f[300], o[300], tup[4] = { 50, 20, 45, 10 }; char t[700]; size_t n, r; hb3_info_t in;
    hb3_load_list("tools/hybrid/tables/tocall_dev2.txt");

    {
        const char *packet = "N0CALL>APLRG1,WIDE1-2:>ok";
        const uint8_t literal[] = {0xc7,'W','I','D','E','1','-','2'};
        CHECK("literal WIDE is valid text", hb3_path_ok(packet, strlen(packet)));
        n = hb3_encode(packet, strlen(packet), NULL, f, sizeof f, &in);
        CHECK("literal WIDE and CRC", n == 24 && !memcmp(f + 10, literal, sizeof literal)
              && f[19] == 0x05 && f[20] == 0x16);
        CHECK("no forwarding via malformed alias", !hb3_relay(f, n, "N0RLY-1", tup, o, sizeof o));
        packet = "N0CALL>APLRG1,WIDE7-7:>ok";
        n = hb3_encode(packet, strlen(packet), NULL, f, sizeof f, &in);
        CHECK("WIDE7-7 is compact", n > 10 && f[10] == 0x3f &&
              hb3_decode(f, n, t, sizeof t, &in) > 0 && !strcmp(t, packet));
        CHECK("WIDE7-7 outside built-in policy", !hb3_relay(f, n, "N0RLY-1", tup, o, sizeof o));
        int fields[7] = {5, 31, 7, 1, 0, -9, 3}, parsed[7];
        const uint8_t expected[] = {0xaf, 0xf4, 0x6e, 0x30};
        CHECK("exact capability bits", hb3_cap_pack(fields, f) && !memcmp(f, expected, 4));
        for (int power = HB3_POWER_UNKNOWN; power <= 63; power++) {
            fields[5] = power;
            CHECK("power packed", hb3_cap_pack(fields, f));
            hb3_cap_parse(f, parsed);
            CHECK("power unpacked", !memcmp(fields, parsed, sizeof fields));
        }
        fields[1] = HB3_PLAIN_ONLY;
        CHECK("plain only", hb3_cap_pack(fields, f));
        fields[1]++;
        CHECK("reserved model refused", !hb3_cap_pack(fields, f));
        const uint8_t partial[] = {89, 89, 93, 127};
        CHECK("RXT states", hb3_rxt_state(NULL, 0) == HB3_ABSENT &&
              hb3_rxt_state(partial, 0) == HB3_MEASURED && hb3_rxt_state(partial, 1) == HB3_UNMEASURED &&
              hb3_rxt_state(partial, 2) == HB3_UNMEASURED && hb3_rxt_state(partial, 3) == HB3_UNKNOWN);
        packet = "N0CALL>APLRG1,WIDE1-1,WIDE2-1:>ok";
        n = hb3_encode(packet, strlen(packet), NULL, f, sizeof f, NULL);
        r = hb3_relay(f, n, "N0RLY-1", partial, o, sizeof o);
        n = hb3_relay(o, r, "N0RLY-2", NULL, f, sizeof f);
        CHECK("second hop no measurement", n && hb3_decode(f, n, t, sizeof t, &in) > 0 &&
              in.rxt.n == 1 && in.rxt.idx[0] == 0 && !memcmp(partial, in.rxt.t[0], 4));
    }
    {
        const char *first = "N0CALL>APLRG1,N0ONE*,WIDE2-1:>ok";
        const char *next = "N0CALL>APLRG1,N0ONE,N0TWO*:>ok";
        hb3_rxt_t old = {1, {0}, {{50, 93, 127, 10}}};
        n = hb3_encode(first, strlen(first), &old, f, sizeof f, NULL);
        r = hb3_relay_to(f, n, next, strlen(next), "N0TWO", tup, o, sizeof o);
        CHECK("a single moving star preserves earlier measurements",
              r && hb3_decode(o, r, t, sizeof t, &in) > 0 && !strcmp(t, next) &&
              in.rxt.n == 2 && in.rxt.idx[0] == 0 && in.rxt.idx[1] == 1 &&
              !memcmp(in.rxt.t[0], old.t[0], 4) && !memcmp(in.rxt.t[1], tup, 4));
    }
    {
        const char *in1[2] = { "N0CALL>APLRG1,N0ONE,N0TWO*,WIDE2-1:>ok", "N0CALL>APLRG1,WIDE1-1,N0TWO*,WIDE2-1:>ok" };
        const char *out1[2] = { "N0CALL>APLRG1,N0ONE,N0TWO*,N0ME*:>ok", "N0CALL>APLRG1,WIDE1-1,N0TWO*,N0ME*:>ok" };
        for (int k = 0; k < 2; k++) {
            n = hb3_encode(in1[k], strlen(in1[k]), NULL, f, sizeof f, NULL);
            r = hb3_relay(f, n, "N0ME", tup, o, sizeof o);
            CHECK("relay starts after the last starred element", r && hb3_decode(o, r, t, sizeof t, &in) > 0 && !strcmp(t, out1[k]));
        }
    }
    /* 1. an earlier tuple whose element lands at the eighth place or later of the new path: it is left out (the mask has seven bits), the frame still decodes */
    { const char *packet = "K0TEST-7>APLRG1,WIDE1-1,WIDE2-2:hello world";
      r = hb3_encode(packet, strlen(packet), NULL, o, sizeof o, NULL);
      n = hb3_relay(o, r, "N0RLY-1", tup, f, sizeof f); }
    r = hb3_decode(f, n, t, sizeof t, &in);
    CHECK("edge 1: the vector decodes", r > 0 && in.has_rxt && in.rxt.n >= 1);
    if (!r || fails) return 1;
    { char *c = strchr(t, ':'), *g = strchr(t, '>'); char src[50], dst[50], nt[900]; const char *cm = strchr(g, ',');
      memcpy(src, t, (size_t)(g - t)); src[g - t] = 0; memcpy(dst, g + 1, (size_t)(cm - g - 1)); dst[cm - g - 1] = 0;
      snprintf(nt, sizeof nt, "%s>%s,X0*,X1*,X2*,X3*,X4*,X5*,X6*,N0RLY-1*,N0RLY-2*%s", src, dst, c);
      r = hb3_relay_to(f, n, nt, strlen(nt), "N0RLY-2", tup, o, sizeof o);
      CHECK("edge 1: relayed or refused, never a frame the decoder rejects", r == 0 || hb3_decode(o, r, t, sizeof t, 0) > 0);
      r = hb3_relay_to_passthrough(f, n, nt, strlen(nt), "N0RLY-2", tup, o, sizeof o);
      CHECK("edge 1: pass-through the same", r == 0 || hb3_decode(o, r, t, sizeof t, 0) > 0); }

    /* 2. a frame that has already been through this relay is not repeated again */
    n = hb3_encode("K0TEST-7>APLRG1,N0RLY-1*,WIDE2-1:hello world", 44, NULL, f, sizeof f, NULL);
    r = hb3_relay(f, n, "N0RLY-1", tup, o, sizeof o);
    CHECK("edge 2: not repeated by the same call again", r == 0);
    {
        const char *packet = "N0CALL>APLRG1,N0ME,N0TWO*,WIDE2-1:>ok";
        n = hb3_encode(packet, strlen(packet), NULL, f, sizeof f, NULL);
        CHECK("own call before the last star encodes", n > 0);
        CHECK("own call before the last star stops the relay",
              !hb3_relay(f, n, "N0ME", tup, o, sizeof o));
        CHECK("own call before the last star stops pass-through",
              !hb3_relay_passthrough(f, n, "N0ME", tup, o, sizeof o));
        const char *rewrite = "N0CALL>APLRG1,N0ME,N0TWO*,N0ME*:>ok";
        CHECK("caller-supplied path cannot repeat the same call",
              !hb3_relay_to(f, n, rewrite, strlen(rewrite), "N0ME", tup, o, sizeof o));
    }
    n = hb3_encode("K0TEST-7>APLRG1,WIDE1-1:hello world", 35, NULL, f, sizeof f, NULL);
    r = hb3_relay(f, n, "N0RLY-1", tup, o, sizeof o);
    CHECK("edge 2: the first relay still works", r > 0 && hb3_decode(o, r, t, sizeof t, &in) > 0 && in.rxt.n == 1 && in.rxt.idx[0] == 0);

    /* 3. refuse an out-of-range tuple but preserve a literal WIDE path */
    { uint8_t bad[4] = { 50, 200, 45, 10 };
      CHECK("edge 3: tuple byte >= 0x80 refused", hb3_relay(f, n, "N0RLY-1", bad, o, sizeof o) == 0); }
    { const char *nt = "K0TEST-7>APLRG1,N0RLY-1*,WIDE2-3:hello world";
      CHECK("edge 3: non-compliant WIDE carried as text", hb3_relay_to(f, n, nt, strlen(nt), "N0RLY-1", tup, o, sizeof o) > 0);
      CHECK("edge 3: pass-through the same", hb3_relay_to_passthrough(f, n, nt, strlen(nt), "N0RLY-1", tup, o, sizeof o) > 0); }

    /* 4. relay without the model forwards nothing that a full receiver drops for a reason other than a model or a destination code it does not hold:
     * every rejection vector must fail hb3_decode_front, except those whose stated reason is exactly that */
    { FILE *fp = fopen("test/vectors_hb3_reject_v2.txt", "r"); static char line[4000]; int seen = 0, kept = 0;
      CHECK("edge 4: the rejection vectors can be read", fp != NULL);
      while (fp && fgets(line, sizeof line, fp)) {
          char *sp; uint8_t fr[300]; size_t fn; int ok_unread;
          if (line[0] == '#' || line[0] == '\n') continue;
          sp = strchr(line, ' '); if (!sp) continue; *sp = 0;
          fn = unhex(line, fr); seen++;
          /* the two things a relay without the model cannot see: a model or destination code it lacks */
          ok_unread = strstr(sp + 1, "is not held") != NULL || strstr(sp + 1, "is not assigned") != NULL;
          r = (size_t)(hb3_decode_front(fr, fn, t, sizeof t, 0) > 0);
          if (!ok_unread && r) { printf("FAIL: edge 4: a full receiver drops this and the relay without the model keeps it: %s\n", sp + 1); fails++; }
          if (ok_unread && r) kept++;
      }
      if (fp) fclose(fp);
      CHECK("edge 4: the vectors for a missing model are still relayable", kept >= 4);
      CHECK("edge 4: enough vectors were checked", seen > 40); }

    if (!fails) printf("hb3 edge cases: all pass\n");
    return fails;
}
