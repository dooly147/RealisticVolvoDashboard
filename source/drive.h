// From which speed the game's own cruise control (30 km/h) and lane keeping (55 km/h) work while a Volvo is driven. Chosen in the settings; not chosen: as it is, nothing is touched.
// Our plugin for the Scania has the same two settings, for every truck. Both together: only one of them changes the game's code. Where the other one has been there first, its numbers are borrowed: in a Volvo ours stand there,
// in any other truck, and at the end, his again. What he writes there in the meantime is noted and comes back as well.
namespace drive {
struct Held { float *at; float his, put; int pick; }; static Held lane, cc; static int *stay, stayHis, stayPut, stayPick = -1; static bool known;
struct Spot { unsigned char *at; int n; unsigned char old[12], now[12]; }; static std::vector<Spot> spots;
static const int CC_ON[]   = {0xf3,0x0f,0x10,0x80,0xf0,0x02,0,0, 0xf3,0x0f,0x59,0x05,-1,-1,-1,-1, 0x0f,0x54,0x05,-1,-1,-1,-1, 0x0f,0x2f,0x05,-1,-1,-1,-1, 0xf3,0x0f,0x11,0x83,0x08,0x02,0,0};
static const int CC_LESS[] = {0xf3,0x0f,0x10,0x35,-1,-1,-1,-1, 0x45,0x33,0xff, 0x84,0xc9, 0x0f,0x84,-1,-1,-1,-1, 0x44,0x38,0xbf,0x04,0x02,0,0};
static const int CC_END[]  = {0x0f,0x2f,0xce, 0xf3,0x0f,0x11,0x8f,0x08,0x02,0,0, 0x73,0x0e, 0x44,0x88,0xbf,0x04,0x02,0,0, 0x44,0x89,0xbf,0x08,0x02,0,0};
static const int CC_BACK[] = {0xc6,0x87,0x04,0x02,0,0,0x01, 0x44,0x89,0xbf,0x10,0x02,0,0, 0x48,0x8b,0x8f,-1,-1,-1,-1, 0x48,0x85,0xc9,0x74};
static unsigned char *one(const int *p, int len) { const size_t n = codeHi - codeLo; const unsigned char *b = codeLo; unsigned char *r = nullptr; int c = 0; for (size_t i = 0; i + len < n; i++) { if (b[i] != p[0] || b[i + 1] != p[1]) continue; int k = 2; while (k < len && (p[k] < 0 || b[i + k] == p[k])) k++; if (k == len) r = (unsigned char *)b + i, c++; } return c == 1 ? r : nullptr; }
static unsigned char *aim(const unsigned char *c) { int d; memcpy(&d, c, 4); return (unsigned char *)c + 4 + d; }
static bool sane(const float *p) { float v = 0; return rd(p, &v, 4) && v >= 5 && v <= 60; }
static bool write_(unsigned char *c, const void *v, int n) {          // up to eight bytes in one stroke where they lie well
  DWORD o, x; if (!VirtualProtect(c, 16, PAGE_EXECUTE_READWRITE, &o)) return false; if (n <= 8 && ((size_t)c & 63) <= 56) { unsigned long long w; memcpy(&w, c, 8); memcpy(&w, v, n); *(volatile unsigned long long *)c = w; } else memcpy(c, v, n); VirtualProtect(c, 16, o, &x); FlushInstructionCache(GetCurrentProcess(), c, n); return true; }
static void swap(unsigned char *c, const void *v, int n) { Spot s = {c, n, {}, {}}; memcpy(s.old, c, n); memcpy(s.now, v, n); if (write_(c, v, n)) spots.push_back(s); }
static bool cruiseOurs(unsigned char *less) {          // as in the plugin for the Scania: three places look at the 30, all of them have to be there, otherwise nothing is changed
  unsigned char *on = one(CC_ON, sizeof CC_ON / 4), *back = one(CC_BACK, sizeof CC_BACK / 4), *end = one(CC_END, sizeof CC_END / 4); if (!on || !back || !end || end < less || back < end || back - less > 0x200 || !page) return false; float v = 0; if (!rd(aim(on + 26), &v, 4) || v != 30.f) return false;
  float *mine_ = (float *)(page + 512); unsigned char *e = (unsigned char *)(mine_ + 8), *q = (unsigned char *)(mine_ + 32); memset(mine_, 0, 256); mine_[0] = mine_[1] = 30; back += 14; const auto rel = [](unsigned char *next, void *to) { return (long long)((unsigned char *)to - next); };
  for (const long long f : {rel(on + 30, mine_), rel(less + 8, mine_), rel(back + 5, q), rel(end + 5, e)}) if (f > 0x7ff00000LL || f < -0x7ff00000LL) return false;
  unsigned char c[16] = {0xf3, 0x0f, 0x10, 0x35}; int d = (int)rel(q + 8, mine_ + 1); memcpy(c + 4, &d, 4); memcpy(c + 8, back, 7); c[15] = 0xc3; memcpy(q, c, 16);          // the steps of the distance after it get their 30 back
  unsigned char c2[25] = {0x83, 0x3d, 0, 0, 0, 0, 0, 0x74, 0x04, 0xf3, 0x0f, 0x5f, 0xce}; d = (int)rel(e + 7, mine_ + 2); memcpy(c2 + 2, &d, 4); memcpy(c2 + 13, end, 11); c2[24] = 0xc3; memcpy(e, c2, 25); FlushInstructionCache(GetCurrentProcess(), mine_, 256);          // stays? then not below the lowest
  unsigned char call[7] = {0xe8, 0, 0, 0, 0, 0x66, 0x90}; d = (int)rel(back + 5, q); memcpy(call + 1, &d, 4); swap(back, call, 7); unsigned char call2[11] = {0xe8, 0, 0, 0, 0, 0x66, 0x0f, 0x1f, 0x44, 0, 0}; d = (int)rel(end + 5, e); memcpy(call2 + 1, &d, 4); swap(end, call2, 11);
  d = (int)rel(less + 8, mine_); swap(less + 4, &d, 4); d = (int)rel(on + 30, mine_); swap(on + 26, &d, 4); cc.at = mine_; return true;
}
static void locate(bool both) {          // after the lane keeping's place has been taken; both: the other plugin has been there first
  known = true; lane.at = cc.at = nullptr; stay = nullptr; if (!site) { /* not found, nothing to choose */ } else if (!both) lane.at = &((Lane *)page)->limit;
  else if (const unsigned char *t = aim(was + 1) - was + site; true) { unsigned char b[48]; if (rd(t, b, 48)) for (int i = 0; i < 40; i++) if (b[i] == 0x0f && b[i + 1] == 0x2f && b[i + 2] == 0x05 && b[i + 7] == 0xc3) { int d; memcpy(&d, b + i + 3, 4); float *p = (float *)(t + i + 7 + d); if (sane(p)) lane.at = p; break; } }
  const char *how = "stays as it is, its place was not found in this game version"; if (unsigned char *less = one(CC_LESS, sizeof CC_LESS / 4)) { float *p = (float *)aim(less + 4); const bool game = (unsigned char *)p >= mod && (unsigned char *)p < modEnd; float v[3]; int s; if (game) { if (rd(p, v, 4) && v[0] == 30.f && cruiseOurs(less)) how = "ready"; }
    else if (rd(p, v, 12) && v[0] >= 5 && v[0] <= 60 && v[1] == 30.f && (memcpy(&s, v + 2, 4), s == 0 || s == 1)) cc.at = p, how = "together with the Scania plugin"; }
  if (cc.at) stay = (int *)(cc.at + 2), stayHis = stayPut = *stay; for (Held *h : {&lane, &cc}) if (h->at) h->his = h->put = *h->at;
  char b[200]; snprintf(b, sizeof b, "[Volvo dash] lowest speeds: cruise control %s; lane keeping %s", how, lane.at ? both ? "together with the Scania plugin" : "ready" : "stays as it is"); say(SCS_LOG_TYPE_message, b);
}
static void hold(Held &h, bool ours) { if (!h.at) return; const float v = *h.at; if (v != h.put) h.his = v; const float to = ours && h.pick ? nextafterf((float)h.pick, 100.f) : h.his; if (v != to) *h.at = to; h.put = to; }          // ours is a hair more, so that the other plugin's 30 can be told from ours
static void apply(bool ours) { if (!known) return; hold(lane, ours); hold(cc, ours); if (stay) { const int v = *stay; if (v != stayPut) stayHis = v; const int to = ours && stayPick >= 0 ? stayPick ? 3 : 0 : stayHis; if (v != to) *stay = to; stayPut = to; } }
static void off() { apply(false); while (!spots.empty()) { const Spot s = spots.back(); spots.pop_back(); if (!memcmp(s.at, s.now, s.n)) write_(s.at, s.old, s.n); } lane.at = cc.at = nullptr; stay = nullptr; known = false; }          // what someone else has changed since is left alone
static int laneNow() { return lane.pick ? lane.pick : lane.at ? (int)(lane.his + .5f) : 55; } static int cruiseNow() { return cc.pick ? cc.pick : cc.at ? (int)(cc.his + .5f) : 30; } static bool stays() { return stayPick >= 0 ? stayPick == 1 : stay && stayHis; }
}
