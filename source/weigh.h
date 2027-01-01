// What each axle carries, for the axle page of the dashboard. The game tells the force in the suspension of every wheel, in newtons.
namespace weigh {
constexpr int V = 4, N = 14;                                     // the truck and up to 3 trailers, 14 wheels each
struct Veh { float force[N], lift[N], z[N]; bool can[N]; int count; bool linked;  float sag[N]; }; static Veh veh[V];
static float loadKg; static bool loaded;
struct Shown { bool ready, linked, twice; int front, a, b, c, rear, axles, trailer, load, total, first, rest; };                    // in tenths of a tonne; axles = how many behind
static bool first_; static Shown shown; static float soft[N + 2]; static bool begun; static ULONGLONG last, told;
static SCSAPI_VOID onForce(const scs_string_t, const scs_u32_t i, const scs_value_t *const v, const scs_context_t c) { if (i < N) ((Veh *)c)->force[i] = v ? v->value_float.value : 0; }
static SCSAPI_VOID onSag(const scs_string_t, const scs_u32_t i, const scs_value_t *const v, const scs_context_t c) { if (i < N) ((Veh *)c)->sag[i] = v ? v->value_float.value * 1000 : 0; }          // millimetres
static SCSAPI_VOID onLift(const scs_string_t, const scs_u32_t i, const scs_value_t *const v, const scs_context_t c) { if (i < N) ((Veh *)c)->lift[i] = v ? v->value_float.value : 0; }
static SCSAPI_VOID onLinked(const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t c) { ((Veh *)c)->linked = v && v->value_bool.value; }
static int which(const char *id) { if (!strcmp(id, "truck")) return 0; if (!strncmp(id, "trailer.", 8) && id[8] >= '0' && id[8] < '0' + V - 1 && !id[9]) return id[8] - '0' + 1; return -1; }
static void config(const scs_telemetry_configuration_t *c) {
  if (!strcmp(c->id, "job")) { loadKg = 0; loaded = false; for (auto a = c->attributes; a->name; a++) { if (!strcmp(a->name, "cargo.mass") && a->value.type == SCS_VALUE_TYPE_float) loadKg = a->value.value_float.value; if (!strcmp(a->name, "cargo.loaded") && a->value.type == SCS_VALUE_TYPE_bool) loaded = a->value.value_bool.value; } return; }
  const int k = which(c->id); if (k < 0) return; Veh &h = veh[k]; h.count = 0; memset(h.z, 0, sizeof h.z); memset(h.can, 0, sizeof h.can); if (!k) { begun = false; first_ = true; }
  for (auto a = c->attributes; a->name; a++) {
    if (!strcmp(a->name, "wheels.count") && a->value.type == SCS_VALUE_TYPE_u32) h.count = a->value.value_u32.value > N ? N : (int)a->value.value_u32.value;
    if (a->index < N && !strcmp(a->name, "wheel.position") && a->value.type == SCS_VALUE_TYPE_fvector) h.z[a->index] = a->value.value_fvector.z;
    if (a->index < N && !strcmp(a->name, "wheel.liftable") && a->value.type == SCS_VALUE_TYPE_bool) h.can[a->index] = a->value.value_bool.value; }
}
// What is pulled: the first trailer hangs on the truck, the others on the one before. Without the first one nothing is pulled, though the others may still hang together; one that is gone has no wheels any more.
// Three in a row are a trailer, a dolly and a trailer: the dolly carries the front of the last one and counts to it.
static bool pulled(int k) { for (int i = 1; i <= k; i++) if (!veh[i].linked || !veh[i].count) return false; return true; }
// the lift axles of the truck (0) or of what it pulls (1): 0 none, 1 up, 2 down, 3 on the way
static int lifted(int side) {
  bool any = false; float most = 0; for (int k = side ? 1 : 0; k < (side ? V : 1); k++) { if (side && !pulled(k)) continue; const Veh &h = veh[k]; for (int i = 0; i < h.count; i++) if (h.can[i] || h.lift[i] > .02f) { any = true; if (h.lift[i] > most) most = h.lift[i]; } }
  return !any ? 0 : most > .97f ? 1 : most < .03f ? 2 : 3;
}
static float slack = .52f, behind;          // where the axles behind begin
static int tenth(float newton, int was) { const float t = newton / 981.f; const int r = (int)floorf(t + .5f); return r != was && fabsf(t - was) < slack ? was : r < 0 ? 0 : r; }      // a little slack (more on the road), so that the last digit does not flicker
static bool frame(float kmh) {                                    // true when the numbers have changed
  const ULONGLONG t = GetTickCount64(); const float dt = last && t - last < 500 ? (t - last) * .001f : .02f; last = t;
  const Veh &h = veh[0]; float axle[N] = {}, z[N] = {}, back = 0; bool can[N] = {}; int n = 0;
  for (int i = 0; i < h.count; i++) { int k = 0; while (k < n && fabsf(z[k] - h.z[i]) > .3f) k++; if (k == n) z[n++] = h.z[i]; axle[k] += h.lift[i] > .5f ? 0 : h.force[i]; can[k] |= h.can[i]; }
  for (int i = 0; i < n; i++) for (int k = i + 1; k < n; k++) if (z[k] < z[i]) { std::swap(z[i], z[k]); std::swap(axle[i], axle[k]); std::swap(can[i], can[k]); }          // from the front to the back
  const bool linked = pulled(1), twice = pulled(2); float more = 0; for (int k = 1; k < V; k++) if (pulled(k)) for (int i = 0; i < veh[k].count; i++) (k > 1 ? more : back) += veh[k].lift[i] > .5f ? 0 : veh[k].force[i];
  float all = 0; for (int i = 0; i < n; i++) all += axle[i]; if (n < 2 || all < 10000) return false;                  // nothing to be weighed yet (the game is loading)
  const float slow = kmh > 1 ? 3.f : 1.f, part = begun ? 1 - expf(-dt / slow) : 1; for (int i = 0; i < n; i++) soft[i] += (axle[i] - soft[i]) * part; soft[N] = linked ? soft[N] + (back - soft[N]) * (shown.linked ? part : 1) : 0; soft[N + 1] = twice ? soft[N + 1] + (more - soft[N + 1]) * (shown.twice ? part : 1) : 0;
  const bool first = !begun; begun = true; if (!first && linked == shown.linked && twice == shown.twice && t - told < 700) return false; told = t;
  slack = kmh > 1 ? .7f : .52f; int f = 1; while (f < n - 2 && z[f] - z[0] < 2.1f && !can[f]) f++;         // two steered axles close together count as the front; an axle that can be lifted never does (the 8x4's stands close behind the front wheels)
  behind = (z[f - 1] + z[f]) / 2;
  if (first_) { first_ = false; char b[160] = "[LaneAssist] dashboard: axles of the truck at"; for (int i = 0; i < n; i++) { char q[24]; snprintf(q, sizeof q, " %.2f%s", z[i] - z[0], can[i] ? "L" : ""); strcat(b, q); } char q[40]; snprintf(q, sizeof q, " m; %d in front", f); strcat(b, q); say(SCS_LOG_TYPE_message, b); }
  Shown s = {true, linked, twice}; float a = 0; for (int i = 0; i < f; i++) a += soft[i]; const Shown &o = shown; s.front = tenth(a, o.front); s.axles = n - f; s.a = tenth(soft[f], o.a);
  if (s.axles > 1) { s.b = tenth(soft[f + 1], o.b); a = 0; for (int i = f + 2; i < n; i++) a += soft[i]; if (s.axles > 2) s.c = tenth(a, o.c); } s.rear = s.a + s.b + s.c; if (linked) { s.first = tenth(soft[N], o.first); s.rest = twice ? tenth(soft[N + 1], o.rest) : 0; s.trailer = s.first + s.rest; s.load = loaded ? (int)(loadKg / 100 + .5f) : 0; } s.total = s.front + s.rear + s.trailer;
  if (!memcmp(&s, &shown, sizeof s)) return false; shown = s; return true;
}
static int third(int k) { const Shown &s = shown; return !s.ready || s.axles < 3 || (k & 1) != (int)s.linked ? -1 : k < 2 ? s.c : s.rear; }          // three axles behind (8x4): the last one, the sum under the middle one; alone, with a trailer
static int slot(int k) { const Shown &s = shown; const bool l = s.linked; if (s.axles > 2 && (k == 3 || k == 7)) return -1;          // -1: nothing there; -2: a dash
  if (!s.ready) return -1; switch (k) { case 0: return l ? -1 : s.front; case 1: return l ? -1 : s.a; case 2: return l || s.axles < 2 ? -1 : s.b; case 3: return l ? -1 : s.rear; case 4: return l ? s.front : -1; case 5: return l ? s.a : -1; case 6: return l && s.axles > 1 ? s.b : -1; case 7: return l ? s.rear : -1; case 8: return l && !s.twice ? s.trailer : -1; case 9: return l && !s.twice ? s.load : -1; case 10: case 14: return s.total; case 12: return s.front + s.rear; case 13: return l ? s.trailer : -2; case 15: return l ? s.load : -2; } return -1; }
static int two(int k) { const Shown &s = shown; return !s.ready || !s.twice ? -1 : !k ? s.first : k == 1 ? s.rest : s.load; }          // two trailers: what each of them carries, the load of both
static int pictures() { const Shown &s = shown; return !s.ready || !s.linked ? 0 : 1 << (s.axles > 2 ? 2 : s.axles > 1 ? 1 : 0) | (s.twice ? 16 : 8); }          // with a trailer: the tractor with one, two or three axles behind; one trailer, two
static float per = 1; static bool thousands;          // what is shown for a tonne, in the unit that the player has chosen: long or short tons, or thousands of pounds
static void field(int v, char *o) { char d[12] = ""; if (v > 0 && per != 1) v = (int)(v * per + .5f); if (v == -2) d[0] = '-'; if (v >= 0) snprintf(d, sizeof d, "%d.%d", v > 9999 ? 999 : v / 10, v % 10); char b[24]; snprintf(b, sizeof b, ">%s", d); const int n = (int)strlen(b); memset(o, ' ', 6); if (n <= 6) memcpy(o + 6 - n, b, n); else o[5] = '>'; }      // six characters: the end of the tag before the number, moved so that the rest is the number
static void start(const scs_telemetry_init_params_v100_t *p) {
  memset(veh, 0, sizeof veh); memset(soft, 0, sizeof soft); shown = {}; begun = false; loadKg = 0; loaded = false; last = told = 0; const char *id[V] = {"truck", "trailer.0", "trailer.1", "trailer.2"}; char b[96]; int no = 0;
  for (int k = 0; k < V; k++) { for (scs_u32_t i = 0; i < N; i++) {
      snprintf(b, sizeof b, "dev.%s.wheel.suspension.force", id[k]); no += p->register_for_channel(b, i, SCS_VALUE_TYPE_float, SCS_TELEMETRY_CHANNEL_FLAG_no_value, onForce, &veh[k]) != SCS_RESULT_ok;
      snprintf(b, sizeof b, "%s.wheel.suspension.deflection", id[k]); p->register_for_channel(b, i, SCS_VALUE_TYPE_float, SCS_TELEMETRY_CHANNEL_FLAG_no_value, onSag, &veh[k]);
      snprintf(b, sizeof b, "%s.wheel.lift", id[k]); p->register_for_channel(b, i, SCS_VALUE_TYPE_float, SCS_TELEMETRY_CHANNEL_FLAG_no_value, onLift, &veh[k]); }
    if (k) { snprintf(b, sizeof b, "%s.connected", id[k]); p->register_for_channel(b, SCS_U32_NIL, SCS_VALUE_TYPE_bool, SCS_TELEMETRY_CHANNEL_FLAG_no_value, onLinked, &veh[k]); } }
  if (no) say(SCS_LOG_TYPE_warning, "[LaneAssist] dashboard: %.0f wheel weights are not told by this game version", no);
}
}
