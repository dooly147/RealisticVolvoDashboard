// Realistic Volvo Dashboard: writes into our own dashboard for the Volvo FH Series 6 what the game does not show by itself. It changes the texts of elements with our own numbers and, if chosen in the settings,
// the lowest speeds of the cruise control and the lane keeping while a Volvo is driven (drive.h). Nothing on disk but its own .ini is changed, and everything is put back at the end.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>
#include "scssdk_telemetry.h"
#include "eurotrucks2/scssdk_eut2.h"
#include "eurotrucks2/scssdk_telemetry_eut2.h"
#define VERSION "1.1.0"
#define TITLE L"Realistic Volvo Dashboard"
static scs_log_t gLog; static void say(scs_log_type_t t, const char *f, double a = 0) { char b[256]; snprintf(b, sizeof b, f, a); for (char *q; (q = strstr(b, "[LaneAssist]"));) memcpy(q, "[Volvo dash]", 12); if (gLog) gLog(t, b); }
#include "weigh.h"
static const unsigned BASE = 198710000, COUNT = 225, BIG = COUNT + 4, ALL = BIG + 1, FEED[4] = {1120, 1600, 1150, 1130}; static unsigned char *mod, *modEnd, *codeLo, *codeHi; static bool volvo; static volatile LONG quit, tries; static HANDLE wake, worker; static CRITICAL_SECTION lock;
struct One { unsigned char *o; unsigned k; }; static std::vector<One> found, live; static ULONGLONG checkedAt; static size_t looking;
static bool rd(const void *p, void *to, size_t n) { SIZE_T g = 0; return ReadProcessMemory(GetCurrentProcess(), p, to, n, &g) && g == n; }
static float speed, cruise;          // km/h
#include "miles.h"
#include "wear.h"
struct Line { char text[120], wide[4]; }; static Line lines[2]; static const unsigned LINE = 177;          // the names of the job: the city, the cargo
// ---- the elements: number at +0x14, text at +0xd0; the 32nd entry of the table is "something has changed" (4: the text)
static char *textOf(unsigned char *o, unsigned k, char *s, size_t &n) {
  unsigned char b[0x100], *vt, *fn; unsigned id; char *t; if (!rd(o, b, k == BIG ? sizeof b : 0xd8)) return nullptr; memcpy(&id, b + 0x14, 4); memcpy(&vt, b, 8); memcpy(&t, b + 0xd0, 8);
  if (k == BIG) { unsigned char *p; memcpy(&p, b + 0xf8, 8); if (!p || ((size_t)p & 7) || !rd(p + 0x40, &t, 8)) return nullptr; }
  if (id != (k < COUNT ? BASE + k : k == BIG ? 1020 : FEED[k - COUNT]) || vt < mod || vt + 0x100 > modEnd || ((size_t)vt & 7) || !t || !rd(vt + 0xf8, &fn, 8) || fn < codeLo || fn >= codeHi) return nullptr;
  for (n = 0; n + 32 <= 480; n += 32) { if (!rd(t + n, s + n, 32)) return nullptr; if (const void *e = memchr(s + n, 0, 32)) { n = (const char *)e - s; return n > 30 && strstr(s, "color value=") && (k < COUNT || (k == BIG ? (strstr(s, "<color value=FFEFEEEC>") || strstr(s, "<color value=FF3C46FF>")) && (strstr(s, "%0") || mi::roomy(s)) : strstr(s, "/dooly_volvo/ptr.mat") != nullptr)) && (strstr(s, "/dashboard/") || strstr(s, "</font>")) ? t : nullptr; } } return nullptr;
}
struct Want { char col[9], num[7], pic; }; static Want want[ALL], done[ALL];          // colour (alpha, blue, green, red); number; digit of the picture
static bool put(const One &x) {
  char s[512]; size_t n; char *t = textOf(x.o, x.k, s, n); if (!t) return false; const Want &w = want[x.k]; bool any = false; char *c = strstr(s, "color value=") + 12;
  if (w.col[0] && memcmp(c, w.col, 8)) memcpy(c, w.col, 8), any = true;
  if (x.k - LINE < 2) { const Line &l = lines[x.k - LINE]; char *f = strstr(s, " xscale="), *a = f ? strchr(f, '>') : nullptr, *e = a ? strstr(a, "</font>") : nullptr; if (!l.text[0]) memcpy(c, "00", 2); else if (!e || e - a - 1 != 120) return true; else if (memcmp(a + 1, l.text, 120) || memcmp(f + 8, l.wide, 4)) memcpy(a + 1, l.text, 120), memcpy(f + 8, l.wide, 4), any = true; }
  if (w.num[0]) { char *e = nullptr; for (char *q = s; (q = strstr(q, "</font>")); q++) e = q; if (e && e - s > 40 && strspn(e - 6, " >0123456789.:-+AESPkmphi/barstlonCF\xC2\xB0") >= 6 && memchr(e - 6, '>', 6) && memcmp(e - 6, w.num, 6)) memcpy(e - 6, w.num, 6), any = true; }
  if (w.pic) { char *d = strstr(s, ".mat"); if (d && d[-1] >= '0' && d[-1] <= '9' && d[-1] != w.pic) d[-1] = w.pic, any = true; }
  if (any) { memcpy(t, s, n); void **vt; memcpy(&vt, x.o, 8); ((unsigned long long (*)(void *, int))vt[31])(x.o, 4); } return true;
}
static void search() {
  static unsigned long long buf[1 << 17]; std::vector<One> hit; MEMORY_BASIC_INFORMATION m; const auto ours = [](unsigned long long q) { const unsigned i = (unsigned)(q >> 32); if (i - BASE < COUNT) return (int)(i - BASE); for (int k = 0; k < 4; k++) if (i == FEED[k]) return (int)COUNT + k; return i == 1020 ? (int)BIG : mi::ours(i) ? -2 : -1; }; std::vector<unsigned char *> room;
  for (unsigned char *p = nullptr; !quit && VirtualQuery(p, &m, sizeof m); p = (unsigned char *)m.BaseAddress + m.RegionSize) {
    if (m.State != MEM_COMMIT || m.Type != MEM_PRIVATE || m.Protect != PAGE_READWRITE) continue;
    for (size_t o = 0; o < m.RegionSize && !quit; o += sizeof buf) {
      const size_t n = m.RegionSize - o < sizeof buf ? m.RegionSize - o : sizeof buf; unsigned char *at = (unsigned char *)m.BaseAddress + o; if (!rd(at, buf, n)) continue;
      for (size_t i = 0; i < n / 8; i++) if (const int w = ours(buf[i]); w == -2 || w == (int)BIG) { char s[512]; size_t l; unsigned id; if (mi::text(at + i * 8 - 0x10, s, l, id)) room.push_back(at + i * 8 - 0x10); if (w == (int)BIG && textOf(at + i * 8 - 0x10, BIG, s, l)) hit.push_back({at + i * 8 - 0x10, BIG}); } else if (w >= 0) { char s[512]; size_t l; const unsigned k = (unsigned)w; if (textOf(at + i * 8 - 0x10, k, s, l)) hit.push_back({at + i * 8 - 0x10, k}); }
    }
  }
  EnterCriticalSection(&lock); found = hit; mi::found_ = room; LeaveCriticalSection(&lock);
}
static DWORD WINAPI work(void *) { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); while (!quit) { WaitForSingleObject(wake, INFINITE); if (!quit) search(); } return 0; }
// ---- which truck is being steered, for its lane keeping: the game's check of the 55 km/h goes through a few bytes of ours. Nothing is changed by it. When our plugin for the Scania has been there first, its own bytes come after ours
struct Lane { unsigned char *truck; float limit; }; static bool tried; static unsigned char *page, *site, was[7], mine[7];
static bool swap7(const unsigned char *v) {          // all seven bytes in one stroke, so that the game never meets half of them
  if (((size_t)site & 63) > 56) return false; DWORD o, x; if (!VirtualProtect(site, 8, PAGE_EXECUTE_READWRITE, &o)) return false; unsigned long long w; memcpy(&w, site, 8); memcpy(&w, v, 7); *(volatile unsigned long long *)site = w; VirtualProtect(site, 8, o, &x); FlushInstructionCache(GetCurrentProcess(), site, 8); return true;
}
static void laneHook() {
  site = nullptr; auto nt = (IMAGE_NT_HEADERS64 *)(mod + ((IMAGE_DOS_HEADER *)mod)->e_lfanew); const auto sec = IMAGE_FIRST_SECTION(nt); const unsigned char *b = codeLo; const size_t n = sec->Misc.VirtualSize; int count = 0; bool ours_ = false;
  static const int HEAD[] = {0xf3,0x0f,0x10,0x80,-1,-1,0,0, 0xf3,0x0f,0x59,0xc7, 0x0f,0x54,0xc6};
  for (size_t i = 0; i + 32 < n; i++) { if (b[i] != 0xf3 || b[i + 1] != 0x0f || b[i + 2] != 0x10 || b[i + 3] != 0x80) continue; int k = 4; while (k < 15 && (HEAD[k] < 0 || b[i + k] == HEAD[k])) k++; if (k < 15 || b[i + 22] != 0x73) continue; const unsigned char *c = b + i + 15; int d;
    if (c[0] == 0x0f && c[1] == 0x2f && c[2] == 0x05) { memcpy(&d, c + 3, 4); float v = 0; if (!rd(c + 7 + d, &v, 4) || v != 55.f) continue; } else if (c[0] == 0xe8 && c[5] == 0x66 && c[6] == 0x90) ours_ = true; else continue; count++; site = (unsigned char *)c; }
  if (count != 1) { site = nullptr; say(SCS_LOG_TYPE_warning, "[Volvo dash] the lane keeping was not found in this game version, its lines stay white"); return; }
  if (!page) for (unsigned long long k = 0; k < 0x60000000ull && !page; k += 0x10000) page = (unsigned char *)VirtualAlloc((void *)((((unsigned long long)modEnd + 0xffff + k) & ~0xffffull)), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
  if (!page) { site = nullptr; return; } memset(page, 0, 64); auto l = (Lane *)page; l->limit = 55; unsigned char *q = page + 32; const auto rel = [](unsigned char *next, unsigned char *to) { return (long long)(to - next); }; int d; q[0] = 0x48; q[1] = 0x89; q[2] = 0x0d; d = (int)rel(q + 7, page); memcpy(q + 3, &d, 4);          // mov [truck], rcx
  unsigned char *e = q + 7; if (ours_) { memcpy(&d, site + 1, 4); const long long to = rel(e + 5, site + 5 + d); if (to > 0x7ff00000LL || to < -0x7ff00000LL) { site = nullptr; return; } d = (int)to; e[0] = 0xe8; memcpy(e + 1, &d, 4); e += 5; } else { e[0] = 0x0f; e[1] = 0x2f; e[2] = 0x05; d = (int)rel(e + 7, page + 8); memcpy(e + 3, &d, 4); e += 7; }          // the other plugin's bytes, or the game's own comparison
  { const long long back = rel(e + 5, site + 7); if (back > 0x7ff00000LL || back < -0x7ff00000LL) { site = nullptr; return; } d = (int)back; e[0] = 0xe9; memcpy(e + 1, &d, 4); }          // and back behind it: a jump, no return address, so that it does not matter when we go
  FlushInstructionCache(GetCurrentProcess(), page, 64); const long long far_ = rel(site + 5, q); if (far_ > 0x7ff00000LL || far_ < -0x7ff00000LL) { site = nullptr; return; } d = (int)far_; mine[0] = 0xe9; memcpy(mine + 1, &d, 4); mine[5] = 0x66; mine[6] = 0x90; memcpy(was, site, 7);
  if (!swap7(mine)) { site = nullptr; return; } say(SCS_LOG_TYPE_message, ours_ ? "[Volvo dash] lane keeping: read, together with the Scania plugin" : "[Volvo dash] lane keeping: read");
}
static void laneOff() { if (site && !memcmp(site, mine, 7)) swap7(was); site = nullptr; }          // someone else has put his own there since: left alone; our page stays
static unsigned char *seen; static ULONGLONG seenAt; static bool sure;          // the truck that is being steered, as noted there
static bool keeping(ULONGLONG t) { static bool on; static ULONGLONG at; if (!site) return false; auto l = (Lane *)page; unsigned char *truck; memcpy(&truck, l, 8); if (truck) { seen = truck; seenAt = t; unsigned char f = 0; on = rd(truck + 0x24d, &f, 1) && (f & 0x20); at = t; memset(l, 0, 8); } else if (t - at > 1000) on = false; return on; }
#include "drive.h"
#include "way.h"
#include "height.h"
// ---- settings of the game
static unsigned char *findVar(const char *name) {
  const size_t n = strlen(name) + 1; auto nt = (IMAGE_NT_HEADERS64 *)(mod + ((IMAGE_DOS_HEADER *)mod)->e_lfanew); auto s = IMAGE_FIRST_SECTION(nt);
  for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) if (!memcmp(s->Name, ".data\0", 6)) for (unsigned char *p = mod + s->VirtualAddress + 8, *e = p + s->Misc.VirtualSize - 0x140; p < e; p += 8) if (!memcmp(p, name, n)) { unsigned char *vt; memcpy(&vt, p - 8, 8); if (vt >= mod && vt < modEnd) return p - 8; }
  return nullptr;
}
static double varOf(unsigned char *c, double none = 0) { if (!c) return none; unsigned char *n; for (int i = 0; i < 8 && (memcpy(&n, c + 0x120, 8), n); i++) c = n; return atof((const char *)c + (c[0xa1] ? 0x28 : 0xb1)); }
static bool miles, mph; static const float MI = .621371f;          // km/h or mph, kilometres or miles: as in the settings of the game (g_mph)
static unsigned char *mphVar, *hotVar, *psiVar, *poundVar, *laneMode, *acc, *shift, *autoRet, *autoMotor, *fatigue, *mandatory;
// ---- what the game tells
static float metres, seconds, oil, water; static int minutes_; static int view, left; static char file[MAX_PATH]; static int rest, stop, step; static int gear, steps; static float kept, limit; static bool tell[7]; static float rpm; static unsigned alarm; static ULONGLONG startedAt; static int due; static char city[120], goods[120]; static bool power, tooFast; static bool inTruck, beacon, motor, up[2], restKnown, stopKnown, paused = true;
static SCSAPI_VOID onF(const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t c) { *(float *)c = v ? v->value_float.value : 0; }
static SCSAPI_VOID onB(const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t c) { *(bool *)c = v && v->value_bool.value; }
static SCSAPI_VOID onU(const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t c) { *(int *)c = v ? (int)v->value_u32.value : 0; }
static SCSAPI_VOID onS(const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t c) { *(int *)c = v ? v->value_s32.value : 0; (c == &rest ? restKnown : stopKnown) = v != nullptr; }
static SCSAPI_VOID onPause(const scs_event_t e, const void *const, const scs_context_t) { paused = e == SCS_TELEMETRY_EVENT_paused; if (!paused) inTruck = true; }
static SCSAPI_VOID onConfig(const scs_event_t, const void *const info, const scs_context_t) {
  auto c = (const scs_telemetry_configuration_t *)info; weigh::config(c); height::config(c->id);
  if (!strcmp(c->id, SCS_TELEMETRY_CONFIG_job)) { due = 0; city[0] = goods[0] = 0; for (auto a = c->attributes; a->name; a++) if (!strcmp(a->name, SCS_TELEMETRY_CONFIG_ATTRIBUTE_delivery_time) && a->value.type == SCS_VALUE_TYPE_u32) due = (int)a->value.value_u32.value; else if (a->value.type == SCS_VALUE_TYPE_string && a->value.value_string.value) { if (!strcmp(a->name, SCS_TELEMETRY_CONFIG_ATTRIBUTE_destination_city)) snprintf(city, sizeof city, "%s", a->value.value_string.value); if (!strcmp(a->name, SCS_TELEMETRY_CONFIG_ATTRIBUTE_cargo)) snprintf(goods, sizeof goods, "%s", a->value.value_string.value); } return; } if (strcmp(c->id, SCS_TELEMETRY_CONFIG_truck)) return; bool is = false;
  for (auto a = c->attributes; a->name; a++) if (!strcmp(a->name, SCS_TELEMETRY_CONFIG_ATTRIBUTE_brand_id) && a->value.type == SCS_VALUE_TYPE_string) is = !strcmp(a->value.value_string.value, "volvo");
  steps = 0; for (auto a = c->attributes; a->name; a++) if (!strcmp(a->name, SCS_TELEMETRY_CONFIG_ATTRIBUTE_retarder_step_count) && a->value.type == SCS_VALUE_TYPE_u32) steps = (int)a->value.value_u32.value; volvo = is; kept = 0; seen = nullptr; tries = is ? 8 : 0; checkedAt = GetTickCount64() - 7000;
}
// ---- what is shown
static const char WHITE[] = "FFDDDDDB", GREY[] = "FF979795", READY[] = "A0DDDDDB", TEAL[] = "FFB8CE60", ORANGE[] = "FF28A4FF", GREEN[] = "FF8CE296", RED[] = "FF343CFF", FULL[] = "FFFFFFFF", NONE[] = "00FFFFFF";
static void col(int k, const char *c) { memcpy(want[k].col, c, 8); }
static void num(int k, const char *t, const char *c = WHITE) { char b[16]; int n = snprintf(b, sizeof b, ">%s", t); if (n > 6) n = 6; memset(want[k].num, ' ', 6); memcpy(want[k].num + 6 - n, b, n); col(k, *t ? c : NONE); }
static void hours(int k, int minutes, const char *c) { char b[16]; if (minutes < 0) minutes = 0; snprintf(b, sizeof b, "%d:%02d", minutes / 60 > 99 ? 99 : minutes / 60, minutes % 60); num(k, b, c); }
static void tonnes(int k, float t) { char b[16] = ""; if (t >= 0) snprintf(b, sizeof b, "%.1f", t * weigh::per); num(k, b); }
static void word(int k, const char *t) { char b[16]; snprintf(b, sizeof b, ">%s", t); const int n = (int)strlen(b); if (n > 6) return; memset(want[k].num, ' ', 6); memcpy(want[k].num + 6 - n, b, n); }          // a unit; whether it is to be seen is decided elsewhere
// the units as chosen in the game: degrees, pressure, weight (long or short tons, or thousands of pounds)
static bool warmF;
static const char *varText(unsigned char *c) { if (!c) return ""; unsigned char *n; for (int i = 0; i < 8 && (memcpy(&n, c + 0x120, 8), n); i++) c = n; return (const char *)c + (c[0xa1] ? 0x28 : 0xb1); }          // g_pounds has a word: kg, lb (with long tons), lb_short, lb_only
static void units() {
  const bool psi = varOf(psiVar) > .5; warmF = varOf(hotVar) > .5; const char *lb = varText(poundVar); weigh::thousands = !strcmp(lb, "lb_only"); weigh::per = weigh::thousands ? 2.204623f : !strcmp(lb, "lb") ? .984207f : !strcmp(lb, "lb_short") ? 1.102311f : 1;
  word(105, psi ? "102" : "7"); word(106, psi ? "189" : "13"); word(107, psi ? "psi" : "bar"); for (int k : {111, 115}) word(k, warmF ? "\xC2\xB0" "F" : "\xC2\xB0" "C"); for (int k : {47, 50, 68, 94, 97, 141, 144}) word(k, weigh::thousands ? "klb" : weigh::per != 1 ? "ton" : "t");
}
static void line(int i, const char *t, float scale, float room, const char *c) {          // a name in the game's own font: cut between two letters, drawn narrower when it is long
  Line n; memset(n.text, ' ', sizeof n.text); float w = 0; int k = 0; while (t[k]) { const unsigned char a = t[k]; const int b = a < 0x80 ? 1 : a < 0xe0 ? 2 : a < 0xf0 ? 3 : 4; if (k + b > 118) break; bool whole = true; for (int j = 0; j < b; j++) whole = whole && t[k + j]; if (!whole) break; const float u = b > 2 ? 1.f : a == ' ' || a == 'i' || a == 'l' || a == '.' ? .3f : .58f; if ((w + u) * scale * .55f * 13.5f > room) break; w += u; memcpy(n.text + k, t + k, b); for (int j = 0; j < b; j++) if (strchr("<>\"%", n.text[k + j])) n.text[k + j] = ' '; k += b; }
  float s = w * scale * 13.5f > room ? room / (w * 13.5f) : scale; char b[16]; snprintf(b, sizeof b, "%.2f", s); memcpy(n.wide, b, 4); if (memcmp(&n, &lines[i], sizeof n)) lines[i] = n, want[LINE + i].pic = want[LINE + i].pic == '1' ? '2' : '1'; col(LINE + i, k ? c : NONE);
}
static int axles(int v, float *z, float *f, bool *up) {          // the axles of one vehicle from the front to the back: where, newtons, drawn up
  const weigh::Veh &h = weigh::veh[v]; int m = 0; for (int i = 0; i < h.count; i++) { int k = 0; while (k < m && fabsf(z[k] - h.z[i]) > .3f) k++; if (k == m) { z[m] = h.z[i]; f[m] = 0; up[m++] = true; } if (h.lift[i] <= .5f) up[k] = false, f[k] += h.force[i]; }
  for (int i = 0; i < m; i++) for (int k = i + 1; k < m; k++) if (z[k] < z[i]) std::swap(z[i], z[k]), std::swap(f[i], f[k]), std::swap(up[i], up[k]); return m;
}
static void axle(int wheel, int number, float t, bool up) { want[wheel].pic = up ? '2' : '1'; col(wheel, FULL); if (up) num(number, ""); else tonnes(number, t); }          // one that is drawn up carries nothing and has no number
static void tall() {          // how far the suspension stands above or below its usual height
  for (int k = 205; k < 215; k++) num(k, ""), col(k + 10, NONE); float z[weigh::N], f[weigh::N]; bool up[weigh::N]; const int m = axles(1, z, f, up);
  for (int g = 0; g < 3; g++) { const int at = height::place(g, m); if (at < 0) continue; char b[16]; snprintf(b, sizeof b, "%+d", height::mm[g]); num(205 + at, b, TEAL); col(215 + at, TEAL); }
}
static void load() {          // the page with the axles: the truck with 1 to 3 axles behind, the first trailer with 1 to 3
  const weigh::Shown &s = weigh::shown; for (int k = 30; k < 103; k++) if (k < 32 || k == 45 || k == 47 || k == 48 || (k >= 50 && k <= 52) || k == 54 || k == 55 || k == 57 || k == 66 || k == 68 || (k >= 70 && k <= 84) || (k >= 88 && k <= 92) || k == 94 || k == 95 || (k >= 97 && k <= 99)) col(k, NONE); else num(k, "");
  if (!s.ready) return; const int n = s.axles < 1 ? 1 : s.axles > 3 ? 3 : s.axles; const bool alone = !s.linked; want[31].pic = char('0' + n + (alone ? 3 : 0)); col(31, FULL);          // alone it stands in the middle
  float z[weigh::N], f[weigh::N]; bool up[weigh::N]; int m = axles(0, z, f, up); const int at = m - s.axles; const float w[3] = {s.a / 10.f, s.b / 10.f, s.c / 10.f};
  static const int WH[2][4][3] = {{{}, {70}, {72, 73}, {71, 72, 73}}, {{}, {79}, {83, 84}, {82, 83, 84}}}, NO[2][4][3] = {{{}, {36}, {34, 35}, {33, 34, 35}}, {{}, {60}, {62, 63}, {61, 62, 63}}};
  for (int i = 0; i < n; i++) axle(WH[alone][n][i], NO[alone][n][i], w[i], at >= 0 && at + i < m && up[at + i]); axle(!alone ? 88 : n == 1 ? 89 : 90, !alone ? 32 : n == 1 ? 58 : 59, s.front / 10.f, false); if (n > 1) tonnes(alone ? 62 + n : n == 2 ? 43 : 42, s.rear / 10.f);
  col(alone ? 66 : 45, GREY); col(alone ? 68 : 47, GREY); tonnes(alone ? 67 : 46, (s.front + s.rear) / 10.f); col(51, FULL); for (int k : {52, 54, 55, 57}) col(k, GREY); tonnes(53, s.total / 10.f); const float cargo = s.linked ? s.load / 10.f : 0; if (cargo > 0) tonnes(56, cargo); else num(56, "--.-"); if (!alone && !s.twice) { if (cargo > 0) tonnes(102, cargo); else num(102, "--.-"); }
  if (alone) return;
  if (s.twice) { want[30].pic = '4'; col(30, FULL); for (int k : {92, 94, 95, 97}) col(k, WHITE); tonnes(93, s.first / 10.f); tonnes(96, s.rest / 10.f); axle(98, 100, s.first / 10.f, false); axle(99, 101, s.rest / 10.f, false); return; }          // two trailers: what each of them carries
  m = axles(1, z, f, up); if (m > 3) { float w_ = 0; bool u = true; for (int k = 1; k < m - 1; k++) w_ += f[k], u = u && up[k]; f[1] = w_; up[1] = u; f[2] = f[m - 1]; up[2] = up[m - 1]; m = 3; }          // four and more (low loaders): the first, those between together, the last; it is the first and the last that are drawn up
  static float slow[3]; static int had; const int show = m < 1 ? 1 : m > 3 ? 3 : m; if (had != show) had = show, slow[0] = slow[1] = slow[2] = -1; for (int i = 0; i < show; i++) { float v = i < m ? f[i] / 9810.f : 0; if (slow[i] < 0 || fabsf(v - slow[i]) > .08f) slow[i] = slow[i] < 0 ? v : slow[i] + (v - slow[i]) * .4f; }
  want[30].pic = char('0' + show); col(30, FULL); static const int AT[4][3] = {{}, {38}, {40, 41}, {37, 38, 39}}, TW[4][3] = {{}, {74}, {77, 78}, {75, 74, 76}}; for (int i = 0; i < show; i++) axle(TW[show][i], AT[show][i], slow[i], i < m && up[i]); if (show > 1) tonnes(44, s.first / 10.f); col(48, WHITE); col(50, WHITE); tonnes(49, s.trailer / 10.f);
}
// ---- the large window on the right: air, oil, water, turbo, the way with the rest, the weights, damage and wear, the job; the key brings the next one, the last one is kept
static void keep(const char *name, int v) { char b[8]; snprintf(b, sizeof b, "%d", v); WritePrivateProfileStringA("VolvoDash", name, b, file); }
#include "window.h"
static void press() {
  static bool was, wasL; const bool d = panels::held(panels::keysWanted[1]), l = panels::held(panels::keysWanted[0]), now = d && !was, nowL = l && !wasL; was = d; wasL = l; if ((!now && !nowL) || paused || ui::open_ || ui::busy() || !panels::looked()) return; static int told; if (now) { view = (view + 1) % 8; keep("window", view); if (told++ < 30) say(SCS_LOG_TYPE_message, "[Volvo dash] key: window %.0f", view + 1); }
  if (nowL) { left = !left; keep("left", left); if (told++ < 30) say(SCS_LOG_TYPE_message, left ? "[Volvo dash] key: on the left the average alone" : "[Volvo dash] key: on the left all three"); } static ULONGLONG again; const ULONGLONG t = GetTickCount64(); if (t - again > 20000) again = t, SetEvent(wake);          // and look for the dashboard anew: the game may have built it a second time
}
static void window(bool f, bool p, const char *c, const char *d) {
  static const char SIGN[] = "FFDAD8D6"; for (int k = 103; k < ALL; k++) if ((k >= 151 && k < COUNT) || k == BIG) continue; else if (k == 110 || k == 114 || k == 140 || k == 143 || (k >= 118 && k < 139 && (k - 118) % 3 == 1)) num(k, ""); else col(k, NONE);
  for (int k = 0; k < 8; k++) col(k < 6 ? 145 + k : 175 + k, k == view ? TEAL : "46DDDDDB");
  for (int k = 162; k < 181; k++) if ((k >= 166 && k < 173) || k == 179) num(k, ""); else if (k - LINE > 1u) col(k, NONE); if (view != 7) col(177, NONE), col(178, NONE); col(183, NONE);
  if (view < 4) { const int i = view ? 104 + 4 * view : 103; col(i, SIGN); col(i + 1, FULL); col(COUNT + view, FULL); if (!view) for (int k : {105, 106, 107}) col(k, GREY); }
  if (view == 1 || view == 2) { char b[16]; const float v = view == 1 ? oil : water; snprintf(b, sizeof b, "%.0f", warmF ? v * 1.8f + 32 : v); num(106 + 4 * view, b, view == 2 && v > 105 ? RED : WHITE); col(107 + 4 * view, GREY); }
  if (view == 4) { const int n = 1 + f + p; char b[16]; const int at = 118 + 3 * (3 - n == 0 ? 0 : n == 1 ? 1 : 2); if (route::m_ > 1) { const int m = (minutes_ + (int)(route::s_ / 60 + .5f)) % 1440; snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60); } else strcpy(b, "-:--"); want[at].pic = route::pin ? '1' : '0'; col(at, TEAL); num(at + 1, b); col(at + 2, GREY);          // the clock when he arrives
    if (f) { const int k = n == 3 ? 127 : 130; col(k, c); hours(k + 1, rest, c); col(k + 2, GREY); } if (p) { const int k = n == 3 ? 133 : 136; col(k, d); hours(k + 1, stop, d); col(k + 2, GREY); } }
  if (view == 6) { wear::read(); const int v[7] = {wear::truck[0], wear::truck[1], wear::truck[2], wear::trailer[0], wear::trailer[1], wear::trailer[2], wear::load}, l = wear::levels(); const bool tr = wear::trailer[0] >= 0; static const char *const C[] = {WHITE, ORANGE, RED, RED}; col(162, GREY); col(173, GREY); if (tr) col(183, GREY);
    for (int k = 0; k < (tr ? 3 : 1); k++) col(163 + k, SIGN); for (int k = 0; k < (tr ? 7 : 3); k++) { char b[16]; snprintf(b, sizeof b, v[k] < 0 ? "-" : "%d", v[k]); num(166 + k, b, C[l >> k * 2 & 3]); } }
  if (view == 7) { for (int k : {174, 175, 176}) col(k, SIGN); const bool job = city[0] || goods[0]; line(0, job ? city : "-", 2.35f, 205, WHITE); line(1, job ? goods : "-", 2.10f, 205, WHITE); if (due > 0) { const int left_ = due - minutes_, late = metres > 1 ? left_ - (int)(seconds / 60 + .5f) : left_; hours(179, left_, late < 0 ? RED : late < 60 ? ORANGE : WHITE); col(180, GREY); } else num(179, "-"); }          // red: he would come too late; amber: less than an hour to spare
  if (view == 5) { const weigh::Shown &s = weigh::shown; for (int k : {139, 141, 142, 144}) col(k, GREY); if (s.ready) tonnes(140, s.total / 10.f); else num(140, "--.-"); if (s.ready && s.linked && s.load > 0) tonnes(143, s.load / 10.f); else num(143, "--.-"); }
}
// ---- the notifications, as on our Scania and by the same rules. The numbers are those of the pictures (vbuild.py: NOTE)
enum { A_BRAKE, A_HOT, A_OIL, A_ENGINE, A_BREAK, A_REST, A_FUEL, A_BLUE, A_BATTERY, A_AIR, ALARMS }; static const signed char URGENT[ALARMS] = {A_BRAKE, A_AIR, A_HOT, A_OIL, A_ENGINE, A_BREAK, A_REST, A_FUEL, A_BLUE, A_BATTERY}; static const unsigned REDS = 1 << A_BRAKE | 1 << A_AIR | 1 << A_HOT | 1 << A_OIL;
static void alarms(ULONGLONG t) {
  if (!(rpm > 300)) startedAt = t; const bool warm = t - startedAt > 4000;          // an engine that stands has no oil pressure
  static ULONGLONG readAt; if (t - readAt > 1000) readAt = t, wear::read();
  const bool on[ALARMS] = {tell[0], tell[2], tell[3] && warm, wear::lamp, varOf(mandatory, 1) > .5 && stopKnown && stop <= 120, varOf(fatigue, 1) > .5 && restKnown && rest < 100, tell[4], tell[5], tell[6] && warm, tell[1] && !tell[0]}; alarm = 0; if (power) for (int k = 0; k < ALARMS; k++) if (on[k]) alarm |= 1u << k;
  for (int k = 184; k < 187; k++) col(k, NONE); int n = 0; for (int k : URGENT) if ((alarm >> k & 1) && n < 6) want[188 + n].pic = char('0' + k), col(188 + n++, REDS >> k & 1 ? RED : ORANGE); for (; n < 6; n++) col(188 + n, NONE);
}
static float note(ULONGLONG t, bool busy) {          // the one in the middle: the most urgent first, one after the other, six seconds each; how far it is to be seen. One that comes again within a minute is only in the row
  static unsigned had, waiting; static ULONGLONG gone[ALARMS], from, until; static int now = -1; if (paused) return 0;
  for (int k = 0; k < ALARMS; k++) { const unsigned b = 1u << k; if ((alarm & b) && !(had & b) && (!gone[k] || t - gone[k] > 60000)) waiting |= b; if (!(alarm & b) && (had & b)) gone[k] = t; } had = alarm; waiting &= alarm;
  if (now >= 0) { if (!(alarm >> now & 1) && until > t) until = t; if (busy && until > t) until = t; if (t > until + 260) now = -1; }
  if (now < 0 && waiting && !busy) for (int k : URGENT) if (waiting >> k & 1) { now = k; waiting &= ~(1u << k); from = t; until = t + 6000; want[187].pic = char('0' + k); static int told; if (told++ < 40) say(SCS_LOG_TYPE_message, "[Volvo dash] notification %.0f", k); break; }
  if (now < 0) return 0; const float a = t < until ? (t - from) / 180.f : 1 - (t - until) / 260.f; return a < 0 ? 0 : a > 1 ? 1 : a;
}
// The game's emergency brake, when it is switched on in its settings: 1 at +0x1e4 of the truck while it brakes by itself (set anew by the game in every step, right before the place we come by). Nothing is changed by us.
// Shown over every page: the red notice (195) and the red light along the upper edge (196); how far they are to be seen. It stays for two seconds after the last braking, so that it can be read
static float braking(ULONGLONG t) {
  static ULONGLONG from, until; static bool was; if (paused) return was ? 1.f : 0.f; float b = 0; const bool on = seen && t - seenAt < 500 && rd(seen + 0x1e4, &b, 4) && b > .5f && b < 1.5f; static int told;
  if (on) { if (!from || t > until + 260) { from = t; if (told++ < 20) say(SCS_LOG_TYPE_message, "[Volvo dash] the game's emergency brake: shown at %.0f km/h", speed); } until = t + 2000; } if (!from) return 0;
  float a = t < until ? (t - from) / 90.f : 1 - (t - until) / 260.f; a = a < 0 ? 0 : a > 1 ? 1 : a; was = a > 0; return a;
}
static void popup(ULONGLONG t) {          // the following distance: 1, 3 or 5 bars, counted from the vehicle ahead, one after the other, for a moment
  static int was = -1, bars; static ULONGLONG from, until; const double v = varOf(acc); const int lv = v > 30.5 ? 3 : v > 20.5 ? 2 : v > .5 ? 1 : 0; if (was < 0 || paused) was = was < 0 ? lv : was;
  want[26].pic = want[158].pic = char('0' + lv); col(158, FULL);          // the small sign: as many steps as chosen
  if (lv != was) { was = lv; bars = lv ? lv * 2 - 1 : 0; if (t > until) from = t; until = t + 3000; }          // switched off: the vehicle without bars, just as long
  float a = 0; if (t < until) a = (t - from) / 180.f; else a = 1 - (t - until) / 260.f; if (!until) a = 0; a = a < 0 ? 0 : a > 1 ? 1 : a; static const int K[] = {20, 21, 22, 23, 24, 25, 26}; const char *C[] = {FULL, FULL, tooFast ? "FF3C46FF" : WHITE, GREY, TEAL, TEAL, FULL};
  const float e = braking(t); { char h[3]; snprintf(h, sizeof h, "%02X", (int)(e * 15 + .5f) * 17); for (int k : {195, 196}) col(k, FULL), memcpy(want[k].col, h, 2); } if (e > 0) a = 0;          // before everything else
  const float w = e > 0 ? (note(t, true), 0.f) : note(t, a > 0); const int wa = (int)(w * 15 + .5f) * 17, car = (int)(a * 15 + .5f) * 17, ea = (int)(e * 15 + .5f) * 17, al = ea > wa ? ea : car > wa ? car : wa; char b[16]; { char h[3]; snprintf(h, sizeof h, "%02X", wa); col(187, FULL); memcpy(want[187].col, h, 2); } snprintf(b, sizeof b, "%.0f", speed * (mph ? MI : 1)); num(22, b, tooFast ? "FF3C46FF" : WHITE); snprintf(b, sizeof b, "%.0f", cruise * (miles ? MI : 1)); num(23, mph ? "mph" : "km/h", "FFC9C6C4"); num(25, cruise > .5f ? b : "", TEAL);
  for (int i = 0; i < 7; i++) { col(K[i], C[i]); int x = K[i] == 21 || K[i] > 23 ? car : al;          // under a notification no cruise control: its words stand there
    if ((K[i] == 24 || K[i] == 25) && cruise <= .5f) x = 0; char h[3]; snprintf(h, sizeof h, "%02X", x); memcpy(want[K[i]].col, h, 2); }
  int n = (int)((t - from) / 110) + 1; if (n > bars) n = bars; if (n < 0) n = 0; if (n > 5) n = 5; want[21].pic = char('0' + n);
}
// The speed that the "resume" key of the game brings back: read from the truck itself (+0x204 is 1 while the cruise control is on, +0x208 its set speed in km/h, 0 when forgotten), so that what stands there in white is what the key does.
// Believed only after both were right once while the cruise control was on; until then, or in another version of the game, the last speed is kept here and forgotten with the ignition
static void remembered() {
  unsigned char b[8]; float v = -1; const bool got = seen && rd(seen + 0x204, b, 8); if (got) memcpy(&v, b + 4, 4); const bool sane = got && b[0] <= 1 && v >= 0 && v < 250;
  if (!sure && sane && b[0] && cruise > .5f && fabsf(v - cruise) < 1) sure = true, say(SCS_LOG_TYPE_message, "[Volvo dash] the stored speed of the cruise control: read from the game");
  if (sure && seen) kept = sane ? v : 0; else if (cruise > .5f) kept = cruise; else if (!power) kept = 0;
}
static SCSAPI_VOID onFrame(const scs_event_t, const void *const, const scs_context_t) {
  static bool looked_, twice; if (!looked_) { looked_ = true; const HMODULE old = GetModuleHandleA("VolvoDash.dll"); if (old && old != ui::self_) twice = true, ui::stop(), say(SCS_LOG_TYPE_warning, "[Volvo dash] VolvoDash.dll, the former test version, is in the plugins folder too: please delete it. Until then this one does nothing"); } if (twice) return;
  const float kmh = fabsf(speed); weigh::frame(kmh); ui::watch(); { char m[240]; while (ui::told(m, sizeof m)) if (gLog) gLog(SCS_LOG_TYPE_message, m); } if (!volvo) { drive::apply(false); return; } if (!tried) tried = true, laneHook(), drive::locate(site && was[0] == 0xe8), route::locate(), wear::locate(codeLo, codeHi); drive::apply(true);          // only now, when a Volvo is driven: every other plugin has done its own by then, whatever the order
  const ULONGLONG t = GetTickCount64(); bool fresh = false;
  if (TryEnterCriticalSection(&lock)) { if (!found.empty()) { live.swap(found); found.clear(); mi::live_.swap(mi::found_); mi::found_.clear(); looking = 0; fresh = true; tries = 0; say(SCS_LOG_TYPE_message, "[Volvo dash] %.0f elements found", (double)live.size()); } LeaveCriticalSection(&lock); }
  if (t - checkedAt > (live.empty() ? 10000u : 100u)) { checkedAt = t; bool ok = !live.empty(); char s[512]; size_t l; for (size_t n = live.size() / 8 + 1; ok && n--; looking = (looking + 1) % live.size()) ok = textOf(live[looking].o, live[looking].k, s, l) != nullptr;
    if (!ok) { if (!live.empty()) live.clear(), mi::live_.clear(), tries = 8; if (tries > 0) { tries--; SetEvent(wake); if (!tries) say(SCS_LOG_TYPE_message, "[Volvo dash] our dashboard was not found (another one, or its mod is off)"); } } }
  if (live.empty()) return; static ULONGLONG slow; char b[16];
  { const bool on = keeping(t) || (varOf(laneMode) > 1.5 && kmh >= drive::laneNow()); for (int k : {155, 156, 157}) col(k, on ? FULL : NONE); }          // the game steers: green
  height::frame(kmh); { static ULONGLONG at; if (fresh || t - at > 45) at = t, tall(); }
  tooFast = limit > 1 && kmh > limit + (tooFast ? .8f : 1.f); col(BIG, tooFast ? "FF3C46FF" : "FFEFEEEC");
  remembered(); const bool set_ = varOf(mphVar) > .5; miles = set_; mph = set_ || !mi::live_.empty(); { static ULONGLONG at; static bool told; if (t - at > 45) at = t, mi::frame(set_); if (!told && !mi::live_.empty()) told = true, say(SCS_LOG_TYPE_message, "[Volvo dash] right-hand dashboard: the speed in mph, %.0f texts of the game", (double)mi::live_.size()); } want[201].pic = want[202].pic = mph ? '1' : '0'; col(201, FULL); col(202, FULL); for (int k : {203, 204}) num(k, mph ? "mph" : "km/h", "FFC9C6C4");          // the ring in km/h or mph (in a right-hand cab always mph: its pictures have no digit), the unit of the speed
  { const bool on = cruise <= .5f && kept > .5f; char m[16]; snprintf(m, sizeof m, "%.0f", kept * (miles ? MI : 1)); for (int k : {151, 153}) col(k, on ? WHITE : NONE), num(k + 1, on ? m : ""); }
  popup(t); { const int was = view; press(); if (was != view) slow = 0; } col(161, left ? FULL : NONE);
  if (fresh || t - slow > 150) { slow = t; alarms(t);
    const double m = varOf(shift); col(0, m <= 0 ? "FF918E8A" : m < 2.3 ? ORANGE : m < 6 ? WHITE : GREEN); num(17, m <= 0 ? "" : m < 2.3 ? "P" : m < 6 ? "S" : "E", m < 2.3 ? ORANGE : m < 6 ? WHITE : GREEN);          // power, normal, eco: the colour of the truck
    const char *grey = "FF918E8A", *eng = gear > 0 ? WHITE : grey, *ret = gear > 0 && steps > 0 ? WHITE : grey; col(159, eng); col(160, ret);          // white: it can be used, a gear for the way ahead is in; grey: no such gear, or no retarder on this truck
    num(1, varOf(autoMotor) > .5 ? "A" : "", motor ? TEAL : eng); if (step > 0) { snprintf(b, sizeof b, "%d", step); num(2, b, TEAL); } else num(2, varOf(autoRet) > .5 && steps > 0 ? "A" : "", ret);
    col(194, beacon ? ORANGE : NONE);          // the beacons are on
    for (int k = 0; k < 2; k++) { const int l = weigh::lifted(k); col(3 + k, l == 1 || (l == 3 && t / 400 % 2) ? WHITE : NONE); }          // up; on its way it blinks
    route::look(metres, seconds); const float far_ = route::m_ * (miles ? MI : 1); const bool way = route::m_ > 1; snprintf(b, sizeof b, far_ < 9950 ? "%.1f" : "%.0f", far_ / 1000); num(5, way ? b : "", WHITE); col(197, FULL); want[200].pic = route::pin ? '1' : '0'; col(200, TEAL); if (way) hours(198, (int)(route::s_ / 60 + .5f), WHITE); else num(198, ""); col(199, way ? GREY : NONE);          // flag: the destination, pin: the next waypoint, as the game's own widget has it; our figures lie over those of the game, which only knows the destination here
    if (way) { const int m = (minutes_ + (int)(route::s_ / 60 + .5f)) % 1440; snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60); } else strcpy(b, "-:--"); num(7, b, WHITE); num(6, miles ? "mi" : "km", way ? GREY : NONE); col(8, GREY);          // the clock when he arrives; what is left stands below
    const bool f = varOf(fatigue, 1) > .5 && restKnown, p = varOf(mandatory, 1) > .5 && stopKnown; col(9, FULL);          // the rest and the mandatory break, each as it is switched on in the game
    const char *c = rest <= 15 ? RED : rest <= 60 ? ORANGE : WHITE, *d = stop <= 15 ? RED : stop <= 60 ? ORANGE : WHITE;
    const bool both = f && p;           // in the bottom line: both, one, or nothing
    if (f) hours(11, rest, c); else if (p) hours(11, stop, d); else num(11, ""); col(10, f ? c : NONE); col(16, !f && p ? d : NONE); col(12, f || p ? GREY : NONE); if (both) hours(14, stop, d); else num(14, ""); col(13, both ? d : NONE); col(15, both ? GREY : NONE);
    units(); load(); window(f, p, c, d); }
  for (const One &x : live) if (fresh || memcmp(&want[x.k], &done[x.k], sizeof(Want))) if (!put(x)) { checkedAt = 0; }
  memcpy(done, want, sizeof done);
}
extern "C" __declspec(dllexport) SCSAPI_RESULT scs_telemetry_init(const scs_u32_t version, const scs_telemetry_init_params_t *const params) {
  if (version != SCS_TELEMETRY_VERSION_1_00 && version != SCS_TELEMETRY_VERSION_1_01) return SCS_RESULT_unsupported; auto p = (const scs_telemetry_init_params_v100_t *)params; gLog = p->common.log;
  mod = (unsigned char *)GetModuleHandleW(nullptr); auto nt = (IMAGE_NT_HEADERS64 *)(mod + ((IMAGE_DOS_HEADER *)mod)->e_lfanew); auto s = IMAGE_FIRST_SECTION(nt); modEnd = mod + nt->OptionalHeader.SizeOfImage; codeLo = mod + s->VirtualAddress; codeHi = codeLo + s->Misc.VirtualSize;
  site = nullptr; tried = false; laneMode = findVar("g_lane_assistant"); mphVar = findVar("g_mph"); hotVar = findVar("g_fahrenheit"); psiVar = findVar("g_psi"); poundVar = findVar("g_pounds"); acc = findVar("g_acc"); shift = findVar("g_adaptive_shift"); autoRet = findVar("g_retarder_auto"); autoMotor = findVar("g_motor_brake_auto"); fatigue = findVar("g_fatigue"); mandatory = findVar("g_mandatory_break");
  { HMODULE me = nullptr; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&scs_telemetry_init, &me); GetModuleFileNameA(me, file, sizeof file - 4); if (char *e = strrchr(file, '.')) strcpy(e, ".ini"); view = GetPrivateProfileIntA("VolvoDash", "window", 0, file); if (view < 0 || view > 7) view = 0; left = GetPrivateProfileIntA("VolvoDash", "left", 0, file) == 1; static const char *const K_[3] = {"left_key", "key", "settings_key"}; for (int k = 0; k < 3; k++) { int &w = panels::keysWanted[k]; w = GetPrivateProfileIntA("VolvoDash", K_[k], panels::USUAL[k], file); if (w < 0 || w > 0x7ff || (w && (w & 255) < 4) || (!w && k == 2)) w = panels::USUAL[k]; }
    const auto pick = [&](const char *n, int lo, int hi, int none) { const int v = GetPrivateProfileIntA("VolvoDash", n, none, file); return v >= lo && v <= hi ? v : none; }; drive::lane.pick = pick("lane", 30, 55, 0); drive::cc.pick = pick("cruise", 15, 30, 0); drive::stayPick = pick("cruise_stays", 0, 1, -1); ui::self_ = me; news::on = GetPrivateProfileIntA("VolvoDash", "news", 1, file) != 0; }
  memset(want, 0, sizeof want); memset(done, 0, sizeof done); live.clear(); found.clear(); mi::live_.clear(); mi::found_.clear(); volvo = false; quit = 0; gear = steps = 0; limit = kept = speed = cruise = metres = seconds = 0; rest = stop = step = 0; motor = restKnown = stopKnown = false; paused = true;
  InitializeCriticalSection(&lock); 
  wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); worker = CreateThread(nullptr, 0, work, nullptr, 0, nullptr);
  p->register_for_event(SCS_TELEMETRY_EVENT_configuration, onConfig, nullptr); p->register_for_event(SCS_TELEMETRY_EVENT_frame_end, onFrame, nullptr); p->register_for_event(SCS_TELEMETRY_EVENT_paused, onPause, nullptr); p->register_for_event(SCS_TELEMETRY_EVENT_started, onPause, nullptr);
  const auto on = [p](const char *n, scs_value_type_t t, scs_telemetry_channel_callback_t f, void *c) { if (p->register_for_channel(n, SCS_U32_NIL, t, SCS_TELEMETRY_CHANNEL_FLAG_no_value, f, c) != SCS_RESULT_ok) { char b[128]; snprintf(b, sizeof b, "[Volvo dash] not told by this game version: %s", n); say(SCS_LOG_TYPE_warning, b); } };
  static float raw[2]; (void)raw; on(SCS_TELEMETRY_TRUCK_CHANNEL_speed, SCS_VALUE_TYPE_float, [](const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t) { speed = v ? fabsf(v->value_float.value) * 3.6f : 0; }, nullptr); on(SCS_TELEMETRY_TRUCK_CHANNEL_cruise_control, SCS_VALUE_TYPE_float, [](const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t) { cruise = v ? v->value_float.value * 3.6f : 0; }, nullptr);
  on(SCS_TELEMETRY_TRUCK_CHANNEL_navigation_distance, SCS_VALUE_TYPE_float, onF, &metres); on(SCS_TELEMETRY_TRUCK_CHANNEL_navigation_time, SCS_VALUE_TYPE_float, onF, &seconds); on(SCS_TELEMETRY_TRUCK_CHANNEL_retarder_level, SCS_VALUE_TYPE_u32, onU, &step); on(SCS_TELEMETRY_TRUCK_CHANNEL_motor_brake, SCS_VALUE_TYPE_bool, onB, &motor);
  on(SCS_TELEMETRY_TRUCK_CHANNEL_oil_temperature, SCS_VALUE_TYPE_float, onF, &oil); on(SCS_TELEMETRY_TRUCK_CHANNEL_water_temperature, SCS_VALUE_TYPE_float, onF, &water); on(SCS_TELEMETRY_CHANNEL_game_time, SCS_VALUE_TYPE_u32, onU, &minutes_);
  on(SCS_TELEMETRY_TRUCK_CHANNEL_navigation_speed_limit, SCS_VALUE_TYPE_float, [](const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t) { limit = v ? v->value_float.value * 3.6f : 0; }, nullptr);
  { const char *const N[7] = {SCS_TELEMETRY_TRUCK_CHANNEL_brake_air_pressure_emergency, SCS_TELEMETRY_TRUCK_CHANNEL_brake_air_pressure_warning, SCS_TELEMETRY_TRUCK_CHANNEL_water_temperature_warning, SCS_TELEMETRY_TRUCK_CHANNEL_oil_pressure_warning, SCS_TELEMETRY_TRUCK_CHANNEL_fuel_warning, SCS_TELEMETRY_TRUCK_CHANNEL_adblue_warning, SCS_TELEMETRY_TRUCK_CHANNEL_battery_voltage_warning}; for (int k = 0; k < 7; k++) tell[k] = false, on(N[k], SCS_VALUE_TYPE_bool, onB, &tell[k]); } on(SCS_TELEMETRY_TRUCK_CHANNEL_engine_rpm, SCS_VALUE_TYPE_float, onF, &rpm); startedAt = GetTickCount64();
  beacon = false; on(SCS_TELEMETRY_TRUCK_CHANNEL_light_beacon, SCS_VALUE_TYPE_bool, onB, &beacon); power = true; on(SCS_TELEMETRY_TRUCK_CHANNEL_electric_enabled, SCS_VALUE_TYPE_bool, onB, &power);
  on(SCS_TELEMETRY_TRUCK_CHANNEL_displayed_gear, SCS_VALUE_TYPE_s32, [](const scs_string_t, const scs_u32_t, const scs_value_t *const v, const scs_context_t) { gear = v ? v->value_s32.value : 0; }, nullptr);
  on("rest.stop", SCS_VALUE_TYPE_s32, onS, &rest); on("mandatory.break", SCS_VALUE_TYPE_s32, onS, &stop); weigh::start(p); height::start(); ui::start(); news::start(); say(SCS_LOG_TYPE_message, "[Volvo dash] " VERSION " ready"); return SCS_RESULT_ok;
}
extern "C" __declspec(dllexport) SCSAPI_VOID scs_telemetry_shutdown(void) { ui::stop(); drive::off(); laneOff(); if (worker) { quit = 1; SetEvent(wake); WaitForSingleObject(worker, 4000); CloseHandle(worker); CloseHandle(wake); worker = wake = nullptr; DeleteCriticalSection(&lock); } mi::frame(true, true); mi::live_.clear(); live.clear(); gLog = nullptr; }
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
