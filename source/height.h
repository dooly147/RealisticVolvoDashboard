// The height of the air suspension that the driver has chosen, for the axle page: how far the front, the rear and the trailer stand above (+) or below (-) their usual height, in millimetres.
// The game keeps a factor for each of them: 1 as usual, up to 2 raised, down to 0.5 lowered. It is read, never written. The millimetres are what the axles really moved, as the game tells it.
namespace height {
constexpr int TRUCK = 24, TRAILER = 200, FRONT = 0x4d0, REAR = 0x4d4;          // where the truck's object points to its body and to the trailer's; the factors in it
static int mm[3]; static unsigned char *steered; static float usual[weigh::V][weigh::N], now_[weigh::V][weigh::N]; static bool known[3]; static ULONGLONG last, off, turned; static float all[3], was_[3]; static int lines; static bool begun, moved;
static void reset(int g) { known[g] = false; mm[g] = 0; }
static void config(const char *id) { if (!strcmp(id, "truck")) reset(0), reset(1), off = GetTickCount64(); if (!strncmp(id, "trailer.", 8)) reset(2), off = GetTickCount64(); }
static bool factor(int g, float &f) {          // false: not to be read (another game version, no trailer)
  unsigned char *body, *vt; float v[2]; if (!steered || !rd(steered + (g == 2 ? TRAILER : TRUCK), &body, 8) || !body || ((size_t)body & 7) || !rd(body, &vt, 8) || vt < mod || vt >= modEnd || !rd(body + FRONT, v, 8)) return false;
  for (int k = g == 2; k < 2; k++) if (!(v[k] > .45f && v[k] < 2.05f)) return false; f = v[g != 0]; return true;
}
static bool mine(int g, int k, int i) { const weigh::Veh &h = weigh::veh[k]; if (i >= h.count || h.lift[i] > .5f) return false; return g == 2 ? k > 0 && weigh::pulled(k) : !k && (h.z[i] < weigh::behind) == !g; }
static bool frame(float kmh) {                 // true when a number has changed
  if (seen && seen != steered) reset(0), reset(1), reset(2), off = GetTickCount64(), steered = seen;
  const ULONGLONG t = GetTickCount64(); const float dt = last && t - last < 500 ? (t - last) * .001f : .02f; last = t; const auto over = [dt](float s) { return 1 - expf(-dt / s); }; const float calmly = !begun ? 1 : kmh <= 1 ? over(.25f) : t - turned < 3000 ? over(.4f) : over(2.5f), quickly = begun ? over(.03f) : 1; begun = true; bool other = false;
  for (int k = 0; k < weigh::V; k++) for (int i = 0; i < weigh::N; i++) { const float d = weigh::veh[k].sag[i] - now_[k][i]; now_[k][i] += d * (kmh <= 1 && fabsf(d) > 1.5f ? quickly : calmly); }          // standing, the number goes with the truck; on the road the bumps are smoothed
  bool ok[3], calm = true; for (int g = 0; g < 3; g++) { all[g] = 1; ok[g] = weigh::shown.ready && (g < 2 || weigh::pulled(1)) && factor(g, all[g]); if (ok[g] && fabsf(all[g] - 1) >= .004f) calm = false; if (fabsf(all[g] - was_[g]) > .001f) was_[g] = all[g], turned = t; } if (!calm) off = t; const bool settled = t - off > 4000;          // raising one end moves the other a little too: what is usual is seen only while all stand so
  for (int g = 0; g < 3; g++) {
    int to = 0; const float f = all[g]; if (ok[g]) {
      if (fabsf(f - 1) < .004f) { if (settled) { for (int k = 0; k < weigh::V; k++) for (int i = 0; i < weigh::N; i++) if (mine(g, k, i)) usual[k][i] = now_[k][i]; known[g] = true; } }          // at its usual height, and settled there: that is what counts from
      else { float d = 0; int n = 0; if (known[g]) { for (int k = 0; k < weigh::V; k++) { float e = 0; int m = 0; for (int i = 0; i < weigh::N; i++) if (mine(g, k, i)) e += usual[k][i] - now_[k][i], m++; if (m && (!n || fabsf(e / m) > fabsf(d))) d = e / m; n += m; } }          // of several trailers the one that has moved the most
        static const float UP[3] = {71, 45, 58}, DOWN[3] = {95, 64, 88}; const float l = log2f(f); if (!n) d = l * (l > 0 ? UP[g] : DOWN[g]);          // raised before it was ever seen at its usual height: by the factor
        if (d * l < 0) d = 0; to = fabsf(d - mm[g]) < (kmh > 1 ? 1.6f : .7f) ? mm[g] : (int)floorf(d + .5f); }
    }
    if (to != mm[g]) { mm[g] = to; other = true; } }
  static ULONGLONG since; static bool told; if (other) since = t, told = false; if (!told && since && t - since > 1500) { told = true; if (lines++ < 20) { char b[120]; snprintf(b, sizeof b, "[Volvo dash] suspension height front %+d, rear %+d, trailer %+d mm", mm[0], mm[1], mm[2]); say(SCS_LOG_TYPE_message, b); } }
  moved |= other; return other;
}
// the places on the page: front with a trailer, alone with one axle behind, with more; rear with a trailer and one axle, with more, alone with one, with more; the trailer with one axle, with more, two trailers
static int place(int g, int trailerAxles) { const weigh::Shown &s = weigh::shown; if (!s.ready || !mm[g] || (g == 2 && !s.linked)) return -1; const bool many = s.axles > 1; return !g ? s.linked ? 0 : many ? 2 : 1 : g == 1 ? (s.linked ? 3 : 5) + many : s.twice ? 9 : trailerAxles > 1 ? 8 : 7; }
static void start() { memset(usual, 0, sizeof usual); memset(now_, 0, sizeof now_); for (int g = 0; g < 3; g++) reset(g); off = GetTickCount64(); steered = nullptr; last = 0; lines = 0; begun = false; }
}
