#include <initializer_list>
// The damage (a workshop repairs it) and the wear that stays (only new parts help) of the truck, the trailer and the load, in per cent as the route advisor shows them: always the worst part, not the average.
// The game tells plugins only the sum of both, so they are read where the game keeps them. Where that is, is taken from the game's own function that lists them for its log: when a new version moves things, the places move along; when that function looks different, nothing is read and dashes are shown.
namespace wear {
static int truck[3] = {-1, -1, -1}, trailer[3] = {-1, -1, -1}, load = -1; static float advisor[2]; static bool lamp, bad, rotten;          // per cent: damage (of the wheels too), wear without the wheels, the wheels' wear; -1 not known. The three: over the limit of the engine lamp (the truck, a trailer, the load)
static unsigned char *root; static struct { int actor, vehicle, block, chassis[2], engine[2], gearbox[2], cabin[2], wheels[2], body[2], load, trailer, next; } at;          // [0] damage, [1] wear
static const float LAMP = .15f, SPOILT = .10f; enum { PART = 10, TYRE = 20, REPLACE = 30 };          // the game's engine lamp: chassis, cabin, engine or gearbox, damage and wear together over 15 per cent. The colours follow the game's own numbers (read in its code, 1.62): the workshop repairs any part from 1 per cent of damage (amber) and replaces any from 30 of wear (red). Wear is amber a little before: the tyres from 20, the others from 10, because their wear counts for the engine lamp
static void locate(unsigned char *lo, unsigned char *hi) {
  static const unsigned char HEAD[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x50, 0x48, 0x8b, 0x3d}, LOAD[] = {0x48, 0x8b}, LEA[] = {0x48, 0x8d, 0x8b}, WEAR[] = {0xf3, 0x0f, 0x10, 0x83}, DAMAGE[] = {0xf3, 0x0f, 0x10, 0x8b};
  static const struct { short at; const unsigned char *op; signed char n; unsigned char reg; int *to; } OF[] = {{0x0d, LOAD, 2, 0xbf, &at.actor}, {0x4b, LOAD, 2, 0x9b, &at.block}, {0x57, WEAR, 4, 0, &at.cabin[1]}, {0x66, DAMAGE, 4, 0, &at.cabin[0]}, {0x93, WEAR, 4, 0, &at.chassis[1]}, {0xa2, DAMAGE, 4, 0, &at.chassis[0]},
    {0xc7, WEAR, 4, 0, &at.engine[1]}, {0xd6, DAMAGE, 4, 0, &at.engine[0]}, {0xfb, WEAR, 4, 0, &at.gearbox[1]}, {0x10a, DAMAGE, 4, 0, &at.gearbox[0]}, {0x151, LEA, 3, 0, &at.wheels[1]}, {0x175, LEA, 3, 0, &at.wheels[0]}, {0x1c7, LOAD, 2, 0xbf, &at.trailer}, {0x1f5, WEAR, 4, 0, &at.body[1]}, {0x204, DAMAGE, 4, 0, &at.body[0]}, {0x25d, WEAR, 4, 0, &at.load}, {0x319, LOAD, 2, 0xbf, &at.next}};
  for (unsigned char *f = lo; f + 0x330 < hi; f += 16) {
    if (memcmp(f, HEAD, sizeof HEAD) || f[0x3d] != 0x48 || f[0x3e] != 0x8b || f[0x3f] != 0x5f) continue; bool all = true; int v[17], k = 0;
    for (auto &o : OF) { const unsigned char *q = f + o.at; if (memcmp(q, o.op, o.n) || (o.reg && q[2] != o.reg)) { all = false; break; } memcpy(&v[k], q + (o.reg ? 3 : o.n), 4); if (v[k] < 8 || v[k] > 0x20000) { all = false; break; } k++; }
    if (!all) continue; k = 0; for (auto &o : OF) *o.to = v[k++]; at.vehicle = f[0x40]; int d; memcpy(&d, f + 9, 4); root = f + 13 + d; return; }
}
static float one(unsigned char *b, int o) { float v; return rd(b + o, &v, 4) && v >= 0 && v < 1.01f ? v : -1; }          // -1 also for what is no number
static float wheels(unsigned char *b, int o) { unsigned char *p; unsigned long long n; float v[24], sum = 0; if (!rd(b + o + 8, &p, 8) || !rd(b + o + 16, &n, 8) || n > 24) return -1; if (!n) return 0; if (!p || !rd(p, v, n * 4)) return -1; for (unsigned i = 0; i < n; i++) { if (!(v[i] >= 0 && v[i] < 1.01f)) return -1; sum += v[i]; } return sum / n; }
static int cent(float v) { return v < 0 ? -1 : (int)(v * 100 + .0005f); }          // cut off, as the game does it
static void read() {
  for (int k = 0; k < 3; k++) truck[k] = trailer[k] = -1; load = -1; advisor[0] = advisor[1] = 0; lamp = bad = rotten = false; unsigned char *g, *a, *v, *b; if (!root || !rd(root, &g, 8) || !g || !rd(g + at.actor, &a, 8) || !a || !rd(a + at.vehicle, &v, 8) || !v || !rd(v + at.block, &b, 8) || !b) return;
  const auto parts = [&](std::initializer_list<const int *> of, float *o, float *both) {          // the worst part's damage and wear; the wheels' wear; the worst sum of both without the wheels: what the route advisor shows and the engine lamp goes by
    o[0] = o[1] = *both = 0; for (auto p : of) { const float d = one(b, p[0]), w = one(b, p[1]); if (d < 0 || w < 0) return false; o[0] = d > o[0] ? d : o[0]; o[1] = w > o[1] ? w : o[1]; *both = d + w > *both ? d + w : *both; }
    const float d = wheels(b, at.wheels[0]); o[2] = wheels(b, at.wheels[1]); if (d < 0 || o[2] < 0) return false; o[0] = d > o[0] ? d : o[0]; return true; };
  float o[3], both; if (!parts({at.chassis, at.cabin, at.engine, at.gearbox}, o, &both)) return; for (int k = 0; k < 3; k++) truck[k] = cent(o[k]); advisor[0] = both; lamp = both > LAMP;
  unsigned char *t; if (!rd(a + at.trailer, &t, 8) || !t) return; float sum[3] = {}, goods = 0, all = 0; int n = 0;
  for (; t && n < 6; n++) { if (!rd(t + at.block, &b, 8) || !b || !parts({at.chassis, at.body}, o, &both)) return; for (int k = 0; k < 3; k++) sum[k] += o[k]; all += both; if (both > LAMP) bad = true; const float c = one(b, at.load); if (c < 0) return; goods += c; if (!rd(t + at.next, &t, 8)) return; }          // several trailers: their average
  for (int k = 0; k < 3; k++) trailer[k] = cent(sum[k] / n); load = cent(goods / n); advisor[1] = all / n; rotten = goods / n > SPOILT;          // above it the game itself writes the result of the job in red
}
// two bits each, 0 as usual, 1 amber, 2 red: the truck's three numbers, the trailer's, the load; then the pictures of the truck and of the trailer, the worst of their numbers
static int levels() {
  const auto d = [](int v, bool over) { return v < 1 ? 0 : over ? 2 : 1; }; const auto w = [](int v, int from) { return v >= REPLACE ? 2 : v >= from ? 1 : 0; }; const auto worst = [](int a, int b, int c) { return a > b ? a > c ? a : c : b > c ? b : c; }; const int n[7] = {d(truck[0], lamp), w(truck[1], PART), w(truck[2], TYRE), d(trailer[0], bad), w(trailer[1], PART), w(trailer[2], TYRE), d(load, rotten)}; int all = 0; for (int k = 0; k < 7; k++) all |= n[k] << k * 2;
  return all | (lamp ? 2 : worst(n[0], n[1], n[2])) << 14 | (bad ? 2 : worst(n[3], n[4], n[5])) << 16;
}
}
