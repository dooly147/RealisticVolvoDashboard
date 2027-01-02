// The right-hand cabs have a ring in mph and the speed in mph, whatever the game is set to. Their dashboard (dooly_volvo_fh_2024_uk.sii) has room in the texts that the game fills: "      >%0</font>", "    >%1</font>". While the game writes
// kilometres, the miles are put there in place of %0 and %1; when it writes miles itself, or at the end, the signs of the game stand there again. In the left-hand dashboard no text has such room: nothing is done there
namespace mi {
static const unsigned IDS[] = {1020};          // the speed (1100 cruise, 1610 limit, 1170/1160 consumption, 1080 range, 1210/1030 distance could be done too, but follow the game, as in its own right-hand dashboard)
static std::vector<unsigned char *> found_, live_;
static bool ours(unsigned id) { for (unsigned k : IDS) if (k == id) return true; return false; }
// one place: s ... e ("</font>"); where it begins, and whether it is for the unit
static char *place(char *s, char *e, bool &unit) { char *q = e; while (q > s && *q != '>' && e - q < 9) q--; if (*q != '>') return nullptr; char *b = q; while (b > s && b[-1] == ' ') b--; if (b == q) return nullptr; unit = q[1] == '%' ? q[2] == '1' : (q[1] >= 'a' && q[1] <= 'z'); return e - b == (unit ? 7 : 9) ? b : nullptr; }
static bool roomy(const char *s) { for (char *p = (char *)s, *e; (e = strstr(p, "</font>")); p = e + 7) { bool u; if (place((char *)s, e, u)) return true; } return false; }
static char *text(unsigned char *o, char *s, size_t &n, unsigned &id) {          // the text with %0, as the game has taken it from the template
  unsigned char b[0x110], *vt, *fn, *p; char *t; if (!rd(o, b, sizeof b)) return nullptr; memcpy(&id, b + 0x14, 4); memcpy(&vt, b, 8); memcpy(&p, b + 0xf8, 8);
  if (!ours(id) || vt < mod || vt + 0x100 > modEnd || ((size_t)vt & 7) || !p || ((size_t)p & 7) || !rd(vt + 0xf8, &fn, 8) || fn < codeLo || fn >= codeHi || !rd(p + 0x40, &t, 8) || !t) return nullptr;
  for (n = 0; n + 32 <= 480; n += 32) { if (!rd(t + n, s + n, 32)) return nullptr; if (const void *e = memchr(s + n, 0, 32)) { n = (const char *)e - s; return n > 30 && strstr(s, "color value=") && roomy(s) ? t : nullptr; } } return nullptr;
}
static bool told(unsigned char *o, char *to, size_t most) { char *t; if (!rd(o + 0x108, &t, 8) || !t) return false; for (size_t n = 0; n + 8 < most && rd(t + n, to + n, 8); n += 8) if (memchr(to + n, 0, 8)) return *to != 0; return false; }          // what the game has put there last: "439|km"
static void convert(unsigned id, const char *v, char *num_, char *unit) {          // both empty: as the game writes it
  *num_ = *unit = 0; const char *bar = strchr(v, '|'); const double x = atof(v), M = .621371; if (!(*v >= '0' && *v <= '9')) return; const char *u = bar ? bar + 1 : "";
  if (id == 1020) snprintf(num_, 9, "%.0f", speed * M), strcpy(unit, "mph"); else if (id == 1100) snprintf(num_, 9, "%.0f", cruise > .5f ? cruise * M : x * M); else if (id == 1610) snprintf(num_, 9, "%.0f", x * M);
  else if (id == 1170 || id == 1160) { if (!strncmp(u, "l/h", 3)) snprintf(num_, 9, "%.1f", x / 4.54609), strcpy(unit, "gph"); else if (!strncmp(u, "l/100", 5)) { const double g = x > 2.83 ? 282.481 / x : 99.9; snprintf(num_, 9, "%.1f", g > 99.9 ? 99.9 : g), strcpy(unit, "mpg"); } }          // imperial gallons, as the game itself does it here
  else if (!strncmp(u, "km", 2)) { const char *d = strchr(v, '.'); snprintf(num_, 9, d && d < bar ? "%.1f" : "%.0f", fmod(x * M, 1e7)), strcpy(unit, "mi"); }
}
static void frame(bool gameInMiles, bool back = false) {
  for (unsigned char *o : live_) { char s[512], v[48] = "", nu[16] = "", un[8] = ""; size_t n; unsigned id; char *t = text(o, s, n, id); if (!t) continue; if (!gameInMiles && !back && told(o, v, sizeof v)) convert(id, v, nu, un);
    bool any = false; for (char *p = s, *e; (e = strstr(p, "</font>")); p = e + 7) { bool u; char *b = place(s, e, u); if (!b) continue; const int w = u ? 7 : 9; char c[24], f[24]; snprintf(c, sizeof c, ">%s", u ? *un ? un : "%1" : *nu ? nu : "%0"); snprintf(f, sizeof f, "%*s", w, c); if ((int)strlen(f) == w && f[0] == ' ' && memcmp(b, f, w)) memcpy(b, f, w), any = true; }
    if (any) { memcpy(t, s, n); void **vt; memcpy(&vt, o, 8); ((unsigned long long (*)(void *, int))vt[31])(o, 4); } }
}
}
