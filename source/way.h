// The game's navigation widget shows the way to the destination (flag) or to the next waypoint (pin), as the player has switched it (key C); the telemetry only has the first one.
// Read here as the widget does it, as in our plugin for the Scania (trip.h). Nothing is changed.
namespace route {
static const int WIDGET[] = {0x48,0x8b,0x0d,-1,-1,-1,-1, 0xe8,-1,-1,-1,-1, 0x48,0x8d,0x0d,-1,-1,-1,-1, 0x44,0x0f,0xb6,0xf0, 0xe8,-1,-1,-1,-1, 0x83,0xf8,0x01, 0x74,0x1a, 0x45,0x84,0xf6, 0x75,0x15, 0xf2,0x0f,0x10,0x83,-1,-1,0,0, 0x48,0x8d,0x44,0x24};
static unsigned char *nav_, *who_, *sets_; static int next_; typedef bool (*Always)(void *); static Always always_; static bool pin; static float m_, s_;          // the object, the one that decides "always the destination", the setting of the key
static void locate() {
  nav_ = nullptr; unsigned char *w = drive::one(WIDGET, sizeof WIDGET / 4), *head = nullptr;
  if (w) for (int k = 8; k < 0x140 && w - k > codeLo && !head; k++) if (w[-k] == 0x48 && w[-k + 1] == 0x8b && w[-k + 2] == 0x1d) head = w - k;
  if (head) { unsigned char *a = drive::aim(head + 3), *b = drive::aim(w + 3), *c = drive::aim(w + 15), *f = drive::aim(w + 8); int d; memcpy(&d, w + 42, 4); if (a > mod && a + 8 < modEnd && b > mod && b + 8 < modEnd && c > mod && c + 0x128 < modEnd && f > codeLo && f < codeHi && d > 0x100 && d < 0x20000) { nav_ = a; who_ = b; sets_ = c; always_ = (Always)f; next_ = d; } }
  say(nav_ ? SCS_LOG_TYPE_message : SCS_LOG_TYPE_warning, nav_ ? "[Volvo dash] the way to the next waypoint is known (+%.0f)" : "[Volvo dash] the next waypoint was not found in this game version: only the destination", next_);
}
static int setting() { unsigned char *o = sets_, *up = nullptr; for (int k = 0; k < 8 && rd(o + 0x120, &up, 8) && up; k++) o = up; unsigned char b[0x128]; if (!rd(o, b, sizeof b)) return 1; if (b[0x116]) { int v; memcpy(&v, b + 0x118, 4); return v; } char *c = (char *)b + (b[0xa1] ? 0x28 : 0xb1); return *c >= '0' && *c <= '9' ? *c - '0' : 1; }
static void look(float metres, float seconds) {          // m_, s_: in place of the destination, when the widget has the pin
  static int told = -1; m_ = metres; s_ = seconds; pin = false; if (!nav_ || metres <= 50) return; unsigned char *o = nullptr, *w = nullptr, *x = nullptr, *y = nullptr; float f[4]; if (!rd(nav_, &o, 8) || !o || !rd(o + next_ - 8, f, 16)) return;
  if (fabsf(f[0] - metres) > 500 || !(f[2] > 0) || !(f[3] >= 0) || f[2] > f[0] - 20 || setting() == 1) { if (told == 1) told = 0, say(SCS_LOG_TYPE_message, "[Volvo dash] the way: the destination (flag)"); return; }          // not the same object as the telemetry's, or no waypoint before the destination
  if (!rd(who_, &w, 8) || !w || !rd(w + 0x1d0, &x, 8) || !x || !rd(x + 0x48, &y, 8) || always_(w)) return; m_ = f[2]; s_ = f[3]; pin = true; static int lines; if (told != 1 && lines++ < 20) say(SCS_LOG_TYPE_message, "[Volvo dash] the way: the next waypoint (pin), %.0f m", m_); told = 1;
}
}
