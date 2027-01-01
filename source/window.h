// The settings of the Volvo, in a small window over the game: what stands on the left and on the right, the keys, and from which speed the cruise control and the lane keeping work. Shift+F11 opens it at first.
// Taken over from our plugin for the Scania (Shift+F10 there), with other names for the windows, so that both can be there at the same time
#include "hold.h"
#include "lang.h"
#include "news.h"
#include <cstdarg>
#include <objidl.h>
#include <gdiplus.h>
namespace words {          // what the Volvo needs besides
enum { X_ALL = 200, X_ONE, X_OIL, X_WATER, X_TURBO, X_JOB }; static const struct { const char *code; const wchar_t *s[6]; } MORE[] = {
  {"en", {L"Consumption and range", L"Average consumption only", L"Oil temperature", L"Coolant temperature", L"Turbo pressure", L"Delivery"}},
  {"ko", {L"연비와 주행 가능 거리", L"평균 연비만", L"엔진오일 온도", L"냉각수 온도", L"터보 압력", L"운송 정보"}},
  {"de", {L"Verbrauch und Reichweite", L"Nur Durchschnittsverbrauch", L"Öltemperatur", L"Kühlmitteltemperatur", L"Ladedruck", L"Auftrag"}},
  {"fr", {L"Consommation et autonomie", L"Consommation moyenne seule", L"Température d’huile", L"Température du liquide", L"Pression du turbo", L"Livraison"}},
  {"es", {L"Consumo y autonomía", L"Solo consumo medio", L"Temperatura del aceite", L"Temperatura del refrigerante", L"Presión del turbo", L"Entrega"}},
  {"it", {L"Consumo e autonomia", L"Solo consumo medio", L"Temperatura olio", L"Temperatura refrigerante", L"Pressione turbo", L"Consegna"}},
  {"pl", {L"Spalanie i zasięg", L"Tylko średnie spalanie", L"Temperatura oleju", L"Temperatura płynu", L"Ciśnienie doładowania", L"Zlecenie"}},
  {"pt", {L"Consumo e autonomia", L"Só consumo médio", L"Temperatura do óleo", L"Temperatura do líquido", L"Pressão do turbo", L"Entrega"}},
  {"ru", {L"Расход и запас хода", L"Только средний расход", L"Температура масла", L"Температура охлаждения", L"Давление турбины", L"Доставка"}},
  {"tr", {L"Tüketim ve menzil", L"Yalnızca ortalama tüketim", L"Yağ sıcaklığı", L"Soğutma suyu sıcaklığı", L"Turbo basıncı", L"Teslimat"}},
  {"cs", {L"Spotřeba a dojezd", L"Jen průměrná spotřeba", L"Teplota oleje", L"Teplota chladicí kapaliny", L"Tlak turba", L"Zakázka"}},
  {"nl", {L"Verbruik en bereik", L"Alleen gemiddeld verbruik", L"Olietemperatuur", L"Koelvloeistoftemperatuur", L"Turbodruk", L"Levering"}},
  {"uk", {L"Витрата і запас ходу", L"Лише середня витрата", L"Температура оливи", L"Температура охолодження", L"Тиск турбіни", L"Доставка"}},
  {"zh_tw", {L"油耗與續航", L"僅平均油耗", L"機油溫度", L"冷卻液溫度", L"渦輪壓力", L"運送資訊"}},
  {"zh", {L"油耗与续航", L"仅平均油耗", L"机油温度", L"冷却液温度", L"涡轮压力", L"运输信息"}},
  {"ja", {L"燃費と航続距離", L"平均燃費のみ", L"エンジンオイル温度", L"冷却水温度", L"ターボ圧", L"配送情報"}}};
static const wchar_t *any(int k) { if (k < X_ALL) return get(k); for (auto &m : MORE) if (!strcmp(m.code, ALL[now].code)) return m.s[k - X_ALL]; return MORE[0].s[k - X_ALL]; }
}
namespace panels {
enum { CTRL = 0x100, ALT = 0x200, SHIFT = 0x400 }; static const int USUAL[3] = {VK_OEM_4, VK_OEM_6, 0x47a}; static int keysWanted[3] = {VK_OEM_4, VK_OEM_6, 0x47a};          // [, ], Shift+F11
static bool isDown(int k) { return (GetAsyncKeyState(k) & 0x8000) || (k == 0x11 && (GetAsyncKeyState(0x19) & 0x8000)) || hold::down(k); }          // the right Ctrl of a Korean keyboard is a key of its own (Hanja)
static bool held(int k) { return k > 0 && isDown(k & 255) && ((k & CTRL) != 0) == isDown(0x11) && ((k & ALT) != 0) == isDown(0x12) && ((k & SHIFT) != 0) == isDown(0x10); }          // with just the keys that were asked for
static bool looked() { DWORD id = 0; const HWND w = GetForegroundWindow(); if (w) GetWindowThreadProcessId(w, &id); return id == GetCurrentProcessId(); }
static void remember() { keep("left_key", keysWanted[0]); keep("key", keysWanted[1]); keep("settings_key", keysWanted[2]); }
static bool &begun = inTruck;          // one has got into the truck
static void choose(int side, int way) { if (side) view = (view + way + 8) % 8, keep("window", view); else left = !left, keep("left", left); }
static void lowest(int row, int way) {          // the same steps as in the plugin for the Scania
  if (row == 2) { static const int S_[4] = {30, 40, 50, 55}; int k = 0; while (k < 3 && S_[k] < drive::laneNow()) k++; drive::lane.pick = S_[(k + way + 4) % 4]; keep("lane", drive::lane.pick); }
  else if (row) drive::stayPick = drive::stays() ? 0 : 1, keep("cruise_stays", drive::stayPick);
  else { int v = (drive::cruiseNow() + 2) / 5 * 5; v = v < 15 ? 15 : v > 30 ? 30 : v; drive::cc.pick = 15 + (v - 15 + (way > 0 ? 5 : 15)) % 20; keep("cruise", drive::cc.pick); } }
}
namespace ui {
using namespace Gdiplus;
static HANDLE thread; static HWND wnd, gameWnd, shade, toast; static bool parked, behind; static volatile ULONGLONG beat; static volatile LONG step, turn; static volatile LONG open_, quitting; static ULONGLONG closedAt, takenAt, openedAt; static float K = 1; static int hot = -1, picked = -1, wait_ = -1, pressed = -1; static HMODULE self_;
enum { W = 392, H = 628, ROWS = 9 }; enum { CLOSE = 0, PREV = 10, NEXT = 20, KEY = 30, OFF = 40, RESET = 50, NEWS = 60, HOME = 80, CC = 120 };          // what can be clicked: + 0, 1 the side, + 0, 1, 2 the key
struct Spot { int id; float x, y, w, h; };
static bool other() { const HWND w = FindWindowW(L"SmartDashDriveSettings", nullptr); DWORD id = 0; if (!w || !IsWindowVisible(w)) return false; GetWindowThreadProcessId(w, &id); return id == GetCurrentProcessId(); }          // the settings of the plugin for the Scania are open: never both
static void tell(const char *); static bool busy(); static void note(const char *, ...);
static float rowY(int r) { return r < 2 ? 86.f + r * 44 : r < 5 ? 220.f + (r - 2) * 43 : r < 8 ? 372.f + (r - 5) * 46 : 534.f; }          // two windows, three keys, three speeds, the note about new versions
static int spots(Spot *s) {
  int n = 0; s[n++] = {CLOSE, W - 44.f, 6, 34, 32}; for (int i = 0; i < 2; i++) { s[n++] = {PREV + i, 118, rowY(i), 36, 34}; s[n++] = {NEXT + i, W - 18 - 36.f, rowY(i), 36, 34}; }
  for (int i = 0; i < 3; i++) { s[n++] = {KEY + i, 208, rowY(2 + i), i < 2 ? 124.f : 166.f, 34}; if (i < 2) s[n++] = {OFF + i, W - 18 - 34.f, rowY(2 + i), 34, 34}; }
  for (int i = 0; i < 3; i++) { s[n++] = {CC + i * 2, 208, rowY(5 + i), 32, 34}; s[n++] = {CC + i * 2 + 1, W - 18 - 32.f, rowY(5 + i), 32, 34}; } s[n++] = {HOME, W - 18 - 64 - 76.f, rowY(8), 70, 34}; s[n++] = {NEWS, W - 18 - 64.f, rowY(8), 64, 34}; s[n++] = {RESET, 18, H - 38.f, 116, 26}; return n;
}
static const wchar_t *say_(int k) { return words::any(k); }
static const wchar_t *kindName(int side) { static const unsigned char OF[] = {words::T_AIR, words::X_OIL, words::X_WATER, words::X_TURBO, words::T_WAY, words::T_WEIGHTS, words::T_HARM, words::X_JOB}; return side ? say_(OF[view & 7]) : say_(left ? words::X_ONE : words::X_ALL); }
static void keyName(int k, wchar_t *o, size_t n) {
  if (!k) { wcsncpy(o, say_(11), n - 1); o[n - 1] = 0; return; } o[0] = 0; const int v = k & 255; wchar_t b[24] = L""; if (k & panels::CTRL) wcscat(o, L"Ctrl + "); if (k & panels::ALT) wcscat(o, L"Alt + "); if (k & panels::SHIFT) wcscat(o, L"Shift + ");
  static const struct { int k; const wchar_t *s; } N[] = {{0x20, L"Space"}, {9, L"Tab"}, {13, L"Enter"}, {8, L"Backspace"}, {0x2d, L"Insert"}, {0x2e, L"Delete"}, {0x24, L"Home"}, {0x23, L"End"}, {0x21, L"Page Up"}, {0x22, L"Page Down"}, {0x25, L"←"}, {0x26, L"↑"}, {0x27, L"→"}, {0x28, L"↓"}, {0x13, L"Pause"}, {0x91, L"Scroll Lock"}, {0x14, L"Caps Lock"}, {0x6a, L"Num *"}, {0x6b, L"Num +"}, {0x6d, L"Num −"}, {0x6e, L"Num ."}, {0x6f, L"Num /"}, {4, L"Mouse 3"}, {5, L"Mouse 4"}, {6, L"Mouse 5"}};
  for (auto &x : N) if (x.k == v) wcscpy(b, x.s);
  if (!b[0]) { if (v >= 0x70 && v < 0x88) swprintf(b, 24, L"F%d", v - 0x6f); else if (v >= 0x60 && v < 0x6a) swprintf(b, 24, L"Num %d", v - 0x60); else { const UINT c = MapVirtualKeyW(v, 2) & 0xffff; if (c > 32) b[0] = (wchar_t)c, b[1] = 0; else swprintf(b, 24, L"#%d", v); } }
  if (wcslen(o) + wcslen(b) < n) wcscat(o, b);
}
static void round_(GraphicsPath &p, float x, float y, float w, float h, float r) { p.AddArc(x, y, r * 2, r * 2, 180, 90); p.AddArc(x + w - r * 2, y, r * 2, r * 2, 270, 90); p.AddArc(x + w - r * 2, y + h - r * 2, r * 2, r * 2, 0, 90); p.AddArc(x, y + h - r * 2, r * 2, r * 2, 90, 90); p.CloseFigure(); }
static ULONGLONG swappedAt;
// The letters of Windows for the language: Segoe UI has no Korean, Japanese or Chinese ones, Windows would put in just any others. A font is only taken when it has every letter that is needed;
// where there is none on this computer the settings speak English, so that nobody sees empty boxes
static bool has(const wchar_t *font, int lang) {          // whether it is there is asked of GDI+: a Korean Windows calls Malgun Gothic by its Korean name, comparing names does not do
  { FontFamily a(font); if (!a.IsAvailable()) return false; }
  const HDC d = CreateCompatibleDC(nullptr); const HFONT f = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, font); if (!d || !f) { if (d) DeleteDC(d); if (f) DeleteObject(f); return false; } const HGDIOBJ old = SelectObject(d, f); bool all = true;
  for (int k = 0; all && k < words::COUNT; k++) { const wchar_t *t = words::ALL[lang].s[k]; const int n = (int)wcslen(t); WORD g[400]; if (n > 400 || GetGlyphIndicesW(d, t, n, g, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR) { all = false; break; } for (int i = 0; i < n; i++) if (g[i] == 0xffff) all = false; }
  SelectObject(d, old); DeleteObject(f); DeleteDC(d); return all;
}
static const wchar_t *fontOf(int lang) {          // nullptr: none that can write it
  const char *c = words::ALL[lang].code; const wchar_t *w[] = {!strcmp(c, "ko") ? L"Malgun Gothic" : !strcmp(c, "ja") ? L"Yu Gothic UI" : !strcmp(c, "zh") ? L"Microsoft YaHei UI" : !strcmp(c, "zh_tw") ? L"Microsoft JhengHei UI" : L"Segoe UI", !strcmp(c, "ja") ? L"Meiryo UI" : !strcmp(c, "zh") ? L"Microsoft YaHei" : !strcmp(c, "zh_tw") ? L"Microsoft JhengHei" : L"Tahoma", L"Arial"}; for (const wchar_t *n : w) if (has(n, lang)) return n; return nullptr;
}
static const wchar_t *face() { static int of = -1; static const wchar_t *f = L"Arial"; if (of == words::now) return f; const wchar_t *n = fontOf(words::now); if (!n && words::now) { words::now = 0; n = fontOf(0); } of = words::now; return f = n ? n : L"Arial"; }
static void draw(Graphics &g) {
  g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.ScaleTransform(K, K);
  const Color BACK(246, 12, 13, 14), LINE(255, 50, 52, 55), BOX(255, 30, 32, 34), HOT(255, 46, 49, 52), INK(255, 226, 228, 230), SOFT(255, 142, 146, 149), TEAL(255, 96, 206, 184), DARK(255, 8, 30, 26);
  const auto fill = [&](Color c, float x, float y, float w, float h, float r) { GraphicsPath p; round_(p, x, y, w, h, r); SolidBrush b(c); g.FillPath(&b, &p); }; const auto edge = [&](Color c, float x, float y, float w, float h, float r, float t) { GraphicsPath p; round_(p, x, y, w, h, r); Pen q(c, t); g.DrawPath(&q, &p); };
  const wchar_t *FACE = face();
  const auto put = [&](const wchar_t *s, float x, float y, float w, float h, float size, Color c, int al = 0, bool bold = false) {          // smaller until it fits: the languages differ in length
    FontFamily f(FACE); const FontFamily *u = f.IsAvailable() ? &f : FontFamily::GenericSansSerif(); StringFormat a(StringFormatFlagsNoWrap); a.SetAlignment(al == 1 ? StringAlignmentCenter : al == 2 ? StringAlignmentFar : StringAlignmentNear); a.SetLineAlignment(StringAlignmentCenter); a.SetTrimming(StringTrimmingEllipsisCharacter); SolidBrush b(c);
    for (;; size -= .5f) { Font n(u, size, bold ? FontStyleBold : FontStyleRegular, UnitPixel); RectF q; g.MeasureString(s, -1, &n, RectF(0, 0, 2000, 100), &a, &q); if (size > 8.5f && q.Width > w + 1) continue; g.DrawString(s, -1, &n, RectF(x, y, w, h), &a, &b); if (!bold) g.DrawString(s, -1, &n, RectF(x + .45f, y, w, h), &a, &b); break; } };
  fill(BACK, 1, 1, W - 2.f, H - 2.f, 10); edge(LINE, 1, 1, W - 2.f, H - 2.f, 10, 1.2f); fill(TEAL, 18, 15, 4, 16, 2); put(TITLE, 28, 6, 300, 34, 16, INK, 0, true);
  { const float x = W - 27.f, y = 22; Pen p(hot == CLOSE ? INK : SOFT, 1.8f); g.DrawLine(&p, x - 5, y - 5, x + 5, y + 5); g.DrawLine(&p, x - 5, y + 5, x + 5, y - 5); }
  { Pen p(LINE, 1); g.DrawLine(&p, 1.f, 44.f, W - 1.f, 44.f); g.DrawLine(&p, 1.f, H - 48.f, W - 1.f, H - 48.f); for (float y : {182.f, 358.f, 520.f}) g.DrawLine(&p, 18.f, y, W - 18.f, y); } put(say_(words::T_SIDE), 18, 52, 300, 26, 12.5f, TEAL, 0, true); put(say_(words::T_KEYS), 18, 188, 200, 26, 12.5f, TEAL, 0, true); { wchar_t v[24]; swprintf(v, 24, L"%hs", VERSION); put(v, 238, 6, 100, 34, 12, SOFT, 2); }
  const auto arrow = [&](float x, float y, int d, Color c) { Pen p(c, 2); p.SetLineCap(LineCapRound, LineCapRound, DashCapFlat); g.DrawLine(&p, x - 2.5f * d, y - 5, x + 2.5f * d, y); g.DrawLine(&p, x + 2.5f * d, y, x - 2.5f * d, y + 5); }; const auto mark = [&](int row) { if (picked == row) edge(TEAL, 10, rowY(row) - 4, W - 20.f, 42, 8, 1.2f); };          // chosen with the arrow keys
  for (int i = 0; i < 2; i++) { const float y = rowY(i); mark(i); put(say_(words::T_LEFT + i), 18, y, 98, 34, 14, INK); fill(BOX, 118, y, W - 18 - 118.f, 34, 6); if (hot == PREV + i) fill(HOT, 118, y, 36, 34, 6); if (hot == NEXT + i) fill(HOT, W - 18 - 36.f, y, 36, 34, 6); arrow(136, y + 17, -1, hot == PREV + i ? INK : SOFT); arrow(W - 36.f, y + 17, 1, hot == NEXT + i ? INK : SOFT); put(kindName(i), 154, y, W - 18 - 36 - 154.f, 34, 14, INK, 1); }
  for (int i = 0; i < 3; i++) { const float y = rowY(2 + i), w = i < 2 ? 124.f : 166.f; mark(2 + i); put(say_(words::T_NEXTL + i), 18, y, 186, 34, 14, INK); const bool on = wait_ == i; fill(on ? TEAL : hot == KEY + i ? HOT : BOX, 208, y, w, 34, 6); wchar_t s[64]; keyName(panels::keysWanted[i], s, 64); put(on ? say_(words::T_PRESS) : s, 210, y, w - 4, 34, on ? 12.5f : 14, on ? DARK : panels::keysWanted[i] ? INK : SOFT, 1, !on);
    if (i < 2) { fill(hot == OFF + i ? HOT : BOX, W - 18 - 34.f, y, 34, 34, 6); const float x = W - 18 - 17.f, m = y + 17; Pen p(hot == OFF + i ? INK : SOFT, 1.7f); g.DrawEllipse(&p, x - 6, m - 6, 12.f, 12.f); g.DrawLine(&p, x - 4.2f, m - 4.2f, x + 4.2f, m + 4.2f); } }
  for (int i = 0; i < 3; i++) { const float y = rowY(5 + i), r = W - 18 - 32.f; const int a = CC + i * 2; mark(5 + i); put(say_(i == 2 ? (int)words::T_LANEFROM : words::T_CCFROM + i), 18, y, 186, 34, 14, INK); fill(BOX, 208, y, W - 18 - 208.f, 34, 6); if (hot == a) fill(HOT, 208, y, 32, 34, 6); if (hot == a + 1) fill(HOT, r, y, 32, 34, 6); arrow(224, y + 17, -1, hot == a ? INK : SOFT); arrow(r + 16, y + 17, 1, hot == a + 1 ? INK : SOFT); wchar_t v[16]; swprintf(v, 16, L"%d km/h", i == 2 ? drive::laneNow() : drive::cruiseNow()); const bool can = !drive::known || (i == 2 ? drive::lane.at : drive::cc.at); put(!can ? L"-" : i == 1 ? say_(drive::stays() ? words::T_CCSTAYS : words::T_CCENDS) : v, 242, y, r - 244, 34, 14, can ? INK : SOFT, 1); }          // before the first ride in a Volvo they can be chosen as well
  { const float y = rowY(8); mark(8); put(say_(words::T_TELL), 18, y, W - 18 - 64 - 76 - 24.f, 34, 14, INK); fill(hot == HOME ? HOT : BOX, W - 18 - 64 - 76.f, y, 70, 34, 6); put(L"GitHub", W - 18 - 64 - 76.f, y, 70, 34, 12.5f, hot == HOME ? INK : SOFT, 1); fill(hot == NEWS ? HOT : BOX, W - 18 - 64.f, y, 64, 34, 6); put(say_(news::on ? words::T_ON : words::T_OFF), W - 18 - 64.f, y, 64, 34, 14, news::on ? INK : SOFT, 1, news::on != 0); }
  fill(hot == RESET ? HOT : BOX, 18, H - 38.f, 116, 26, 6); put(say_(words::T_DEFAULT), 18, H - 38.f, 116, 26, 12, hot == RESET ? INK : SOFT, 1); const bool swapped = GetTickCount64() - swappedAt < 3500 && swappedAt; put(say_(wait_ >= 0 ? words::T_ESC : swapped ? words::T_SWAPPED : words::T_CHANGE), 138, H - 38.f, W - 138 - 14.f, 26, 11.f, swapped ? TEAL : SOFT, 2);
}
enum { TW = 236, TH = 58 };
static void drawNews(Graphics &g) {                                          // the note about a newer version
  g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.ScaleTransform(K, K); GraphicsPath p; round_(p, 1, 1, TW - 2.f, TH - 2.f, 12); SolidBrush back(Color(240, 12, 13, 14)), teal(Color(255, 96, 206, 184)), ink(Color(255, 226, 228, 230)); Pen line(Color(255, 50, 52, 55), 1.2f); g.FillPath(&back, &p); g.DrawPath(&line, &p); GraphicsPath q; round_(q, 16, 14, 4, 30, 2); g.FillPath(&teal, &q);
  FontFamily s(L"Segoe UI"), a(L"Arial"); const FontFamily *f = s.IsAvailable() ? &s : &a; Font big(f, 13.5f, FontStyleBold, UnitPixel), low(f, 12, FontStyleRegular, UnitPixel); g.DrawString(TITLE, -1, &big, PointF(28, 9), &ink); g.DrawString(L"A new update is available", -1, &low, PointF(28, 30), &teal);
}
// The pointer in our window is drawn by us: in some games the one of Windows is not to be seen there, only the game's own, that lies under this window
static POINT mouse_; static bool over; static std::vector<unsigned char> base; static int baseW, baseH;
static void show(bool again = false, bool note_ = false) {          // the picture to the screen; again: only the pointer has moved
  const HWND wnd = note_ ? toast : ui::wnd; if (!wnd) return; const int w = (int)((note_ ? TW : W) * K + .5f), h = (int)((note_ ? TH : H) * K + .5f); HDC sc = GetDC(nullptr), dc = CreateCompatibleDC(sc); BITMAPINFO bi = {}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB}; void *px = nullptr; HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &px, nullptr, 0); const size_t size = (size_t)w * h * 4;
  if (bm && px) { if (again && !note_ && baseW == w && baseH == h && base.size() == size) memcpy(px, base.data(), size); else { memset(px, 0, size); { Bitmap b(w, h, w * 4, PixelFormat32bppPARGB, (BYTE *)px); Graphics g(&b); if (note_) drawNews(g); else draw(g); g.Flush(FlushIntentionSync); } if (!note_) base.assign((unsigned char *)px, (unsigned char *)px + size), baseW = w, baseH = h; }
    if (!note_ && over) { Bitmap b(w, h, w * 4, PixelFormat32bppPARGB, (BYTE *)px); Graphics g(&b); g.SetSmoothingMode(SmoothingModeAntiAlias); g.TranslateTransform((float)mouse_.x, (float)mouse_.y); const float z = K < 1 ? 1 : K; g.ScaleTransform(z, z); PointF a[] = {{.5f, .5f}, {.5f, 16.9f}, {4.2f, 13.3f}, {6.7f, 19.1f}, {9.3f, 18}, {6.8f, 12.3f}, {12, 12}}; SolidBrush in(Color(255, 255, 255, 255)); Pen out(Color(255, 0, 0, 0), 1.1f); g.FillPolygon(&in, a, 7); g.DrawPolygon(&out, a, 7); g.Flush(FlushIntentionSync); }
    HGDIOBJ old = SelectObject(dc, bm); SIZE s = {w, h}; POINT z = {}; BLENDFUNCTION f = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; UpdateLayeredWindow(wnd, sc, nullptr, &s, dc, &z, 0, &f, ULW_ALPHA); SelectObject(dc, old); }
  if (bm) DeleteObject(bm); DeleteDC(dc); ReleaseDC(nullptr, sc);
}
static void moved(LPARAM l, bool screen) { POINT p = {(short)LOWORD(l), (short)HIWORD(l)}; if (screen) ScreenToClient(wnd, &p); const bool same = over && p.x == mouse_.x && p.y == mouse_.y; mouse_ = p; over = true; if (!same) show(true); }
static int at(LPARAM l) { const float x = (short)LOWORD(l) / K, y = (short)HIWORD(l) / K; Spot s[28]; const int n = spots(s); for (int i = 0; i < n; i++) if (x >= s[i].x && x < s[i].x + s[i].w && y >= s[i].y && y < s[i].y + s[i].h) return s[i].id; return -1; }
static const char *language() {          // the one in which Windows shows itself (not that of its dates and numbers), "ko-KR", written as the game does: "ko_kr"
  static char o[24]; wchar_t n[400] = L""; ULONG c = 0, z = 400; if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &c, n, &z) || !c || !*n) if (!GetUserDefaultLocaleName(n, 400)) return "en"; int k = 0; for (; k < 23 && n[k]; k++) o[k] = n[k] == L'-' ? '_' : n[k] >= L'A' && n[k] <= L'Z' ? (char)(n[k] + 32) : (char)n[k]; o[k] = 0;
  if (!strncmp(o, "zh_hk", 5) || !strncmp(o, "zh_mo", 5) || !strncmp(o, "zh_hant", 7)) return "zh_tw"; return o;
}
static void close_() { if (!open_) return; step = 4; hold::close(false); open_ = 0; wait_ = -1; closedAt = GetTickCount64(); if (gameWnd && IsWindow(gameWnd)) SetForegroundWindow(gameWnd); ShowWindow(shade, SW_HIDE); ShowWindow(wnd, SW_HIDE); }          // the game first, then away: otherwise Windows may bring another program to the front
static void setKey(int i, int k) { int *w = panels::keysWanted; if (k) for (int j = 0; j < 3; j++) if (j != i && w[j] == k) { if (j == 2 && !w[i]) { wait_ = -1; return; } w[j] = w[i]; swappedAt = GetTickCount64(); } w[i] = k; wait_ = -1; takenAt = GetTickCount64(); panels::remember(); }          // a key that is in use changes places; the one for this window can not be lost
static void click(int id) {
  if (id == CLOSE) { close_(); return; } if (id >= PREV && id < PREV + 2) panels::choose(id - PREV, -1); if (id >= NEXT && id < NEXT + 2) panels::choose(id - NEXT, 1); if (id >= KEY && id < KEY + 3) { wait_ = wait_ == id - KEY ? -1 : id - KEY; swappedAt = 0; } if (id >= OFF && id < OFF + 2) setKey(id - OFF, 0);
  if (id >= CC && id < CC + 6) panels::lowest((id - CC) / 2, (id - CC) % 2 ? 1 : -1); if (id == NEWS) { news::on = !news::on; keep("news", (int)news::on); if (news::on) news::tidy(), news::start(); } if (id == HOME) news::open(); if (id == RESET) { wait_ = -1; swappedAt = 0; memcpy(panels::keysWanted, panels::USUAL, sizeof panels::USUAL); panels::remember(); }
}
// The key of the settings is also caught where Windows hands out the keys, before any other program gets them: some plugin kept it to itself while one drives. Only this one key is looked at and only while the game is in front;
// it goes no further, so that the game does not do something of its own with it
static HHOOK tap; static bool eaten; static ULONGLONG tapAt, modAt[3]; static bool modDown[3];
static LRESULT CALLBACK tapped(int code, WPARAM w, LPARAM l) {
  if (code != HC_ACTION) return CallNextHookEx(nullptr, code, w, l); const auto *e = (const KBDLLHOOKSTRUCT *)l; const int v = (int)e->vkCode; const bool up = (e->flags & LLKHF_UP) != 0; const ULONGLONG t = GetTickCount64();
  const int m = v == 0x10 || v == 0xa0 || v == 0xa1 ? 2 : v == 0x11 || v == 0xa2 || v == 0xa3 || v == 0x19 ? 0 : v == 0x12 || v == 0xa4 || v == 0xa5 ? 1 : -1; if (m >= 0) { modDown[m] = !up; modAt[m] = t; return CallNextHookEx(nullptr, code, w, l); }
  const int own = panels::keysWanted[2], usual = panels::USUAL[2]; if (v != (own & 255) && v != (usual & 255)) return CallNextHookEx(nullptr, code, w, l);
  if (up) { if (eaten) { eaten = false; return 1; } return CallNextHookEx(nullptr, code, w, l); } if (eaten) return 1;          // held down: it repeats
  static const int VK[3] = {0x11, 0x12, 0x10}, BIT[3] = {panels::CTRL, panels::ALT, panels::SHIFT}; int k = v; for (int i = 0; i < 3; i++) if (panels::isDown(VK[i]) || (modDown[i] && t - modAt[i] < 3000)) k |= BIT[i];
  const bool here = panels::looked(), mine = k == own || (k == usual && panels::keysWanted[0] != usual && panels::keysWanted[1] != usual); static int left = 30; if (here && left > 0) { left--; note("[Volvo dash] settings: key %x pressed%s", k, mine ? ", ours" : ""); }
  if (!here || !mine || busy()) return CallNextHookEx(nullptr, code, w, l); eaten = true; PostMessageW(wnd, WM_APP + 3, 0, 0); return 1;
}
static void listen(bool here) {                                            // with the timer. Whoever came last is asked first: so it is put in anew every two seconds, and taken out while another program is in front
  const ULONGLONG t = GetTickCount64(); if (!here) { if (tap) UnhookWindowsHookEx(tap), tap = nullptr; eaten = false; return; } if (tap && (t - tapAt < 2000 || eaten)) return; tapAt = t;
  const HHOOK n = SetWindowsHookExW(WH_KEYBOARD_LL, tapped, self_, 0); static bool said; if (!said) { said = true; note(n ? "[Volvo dash] settings: listening for the key" : "[Volvo dash] settings: no listening for the key (%lu)", GetLastError()); } if (n) { if (tap) UnhookWindowsHookEx(tap); tap = n; }
}
// (Under the place where the plugin for the Scania has its own.) In the middle at the top of the game's first screen as long as one is there, gone while something loads and never after one has got into the truck. It takes no click and no key
static void tellNews(bool here, HWND f) {
  static ULONGLONG since, last, seen, gone; static bool done, said, on; static long long was = -9; static int left = 14; const ULONGLONG t = GetTickCount64(); const LONG r = news::found; const ULONGLONG gap = last ? t - last : 0; last = t; if (done) return;
  if (!said && r) { said = true; note(r == 3 ? "[Volvo dash] news: GitHub was not reached" : "[Volvo dash] news: this is version %s, the newest is %s", VERSION, news::latest); }
  const long long p = news::looked ? news::pointer() : -1; if (news::looked && p != was && left > 0) { was = p; left--; note("[Volvo dash] news: pointer %d after %llu s", (int)p, GetTickCount64() / 1000 % 100000); }
  if (panels::begun) { done = true; if (toast) ShowWindow(toast, SW_HIDE); if (seen) note("[Volvo dash] news: shown for %llu ms", seen); return; }
  const bool menu = r == 1 && news::on && !open_ && here && (p == 2 || p == -2); if (!menu) { since = 0; if (!gone) gone = t; if (on && (open_ || t - gone > 300)) on = false, ShowWindow(toast, SW_HIDE); return; } gone = 0; if (!since) since = t; if (on) seen += gap; if (t - since < (p == -2 ? 6000 : 1200) || !toast || on) return;
  RECT q; if (!GetWindowRect(f, &q) || q.bottom - q.top < 480) return; K = (q.bottom - q.top) / 1080.f; K = K < .85f ? .85f : K > 3 ? 3 : K; const int w = (int)(TW * K + .5f), h = (int)(TH * K + .5f); on = true; SetWindowPos(toast, HWND_TOPMOST, (q.left + q.right - w) / 2, q.top + (int)(142 * (q.bottom - q.top) / 1080.f) + h + (int)(8 * K), w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW); show(false, true);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (wnd && h != wnd) return DefWindowProcW(h, m, w, l);          // a window of a thread that has been given up
  switch (m) {
  case WM_NCHITTEST: { POINT p = {(short)LOWORD(l), (short)HIWORD(l)}; ScreenToClient(h, &p); return p.y < 44 * K && p.x < (W - 50) * K ? HTCAPTION : HTCLIENT; }
  case WM_SETCURSOR: SetCursor(nullptr); return TRUE;          // ours is drawn
  case WM_MOUSEMOVE: { const int was = hot; hot = at(l); const bool full = hot != was || picked >= 0; picked = -1; mouse_ = {(short)LOWORD(l), (short)HIWORD(l)}; const bool in = over; over = true; if (full) show(); else show(true); if (!in || full) { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); } return 0; }
  case WM_NCMOUSEMOVE: { const bool full = hot >= 0; hot = -1; if (full) show(); moved(l, true); TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE | TME_NONCLIENT, h, 0}; TrackMouseEvent(&t); return 0; }
  case WM_MOUSELEAVE: case WM_NCMOUSELEAVE: { POINT p; GetCursorPos(&p); RECT q; GetWindowRect(h, &q); if (PtInRect(&q, p)) return 0; hot = -1; over = false; show(); return 0; }          // from the title into the page it has not left
  case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: pressed = at(l); if (wait_ >= 0 && pressed != KEY + wait_) wait_ = -1, show(); return 0;
  case WM_LBUTTONUP: if (const int id = at(l); id >= 0 && id == pressed) click(id); pressed = -1; if (open_) show(); return 0;
  case WM_XBUTTONUP: case WM_MBUTTONUP: if (wait_ >= 0) { setKey(wait_, (m == WM_MBUTTONUP ? 4 : HIWORD(w) == 1 ? 5 : 6) | (panels::isDown(0x11) ? panels::CTRL : 0) | (panels::isDown(0x12) ? panels::ALT : 0) | (panels::isDown(0x10) ? panels::SHIFT : 0)); show(); } return TRUE;
  case WM_KEYDOWN: case WM_SYSKEYDOWN: { const int v = (int)w; if (v == 0x10 || v == 0x11 || v == 0x12 || v == 0x5b || v == 0x5c || (l & 0x40000000)) return 0; const int k = v | (GetKeyState(0x11) < 0 ? panels::CTRL : 0) | (GetKeyState(0x12) < 0 ? panels::ALT : 0) | (GetKeyState(0x10) < 0 ? panels::SHIFT : 0);
    if (wait_ >= 0) { if (v == VK_ESCAPE) wait_ = -1; else if (v != 0xe5 && v != 0x15 && v != 0x19) setKey(wait_, k); show(); return 0; }          // not the keys that switch the writing (Korean, Chinese)
    const bool own = k == panels::keysWanted[2] || k == panels::USUAL[2]; if (own && GetTickCount64() - openedAt < 400) return 0;          // the press that has opened it
    if (own) { close_(); return 0; } if (v == VK_ESCAPE) return 0;          // like the windows of other plugins: only its key and the cross close it
    if (v == VK_DOWN) picked = (picked + 1) % ROWS; else if (v == VK_UP) picked = picked < 1 ? ROWS - 1 : picked - 1; else if (picked >= 0 && (v == VK_LEFT || v == VK_RIGHT || v == VK_RETURN || v == VK_SPACE)) { const int way = v == VK_LEFT ? -1 : 1; if (picked < 2) panels::choose(picked, way); else if (picked == 8) click(NEWS); else if (picked > 4) panels::lowest(picked - 5, way); else if (v == VK_RETURN || v == VK_SPACE) click(KEY + picked - 2); } else if (v == VK_DELETE && picked > 1 && picked < 4) setKey(picked - 2, 0); show(); return 0; }
  case WM_SYSCHAR: case WM_SYSCOMMAND: if (m == WM_SYSCHAR || (w & 0xfff0) == SC_KEYMENU) return 0; break;
  case WM_TIMER: { beat = GetTickCount64(); step = 1; { static bool was; const int *k = panels::keysWanted, u = panels::USUAL[2]; const bool d = panels::held(k[2]) || (k[0] != u && k[1] != u && panels::held(u));
      if (d && !was && !open_ && !busy() && GetTickCount64() - closedAt > 400 && panels::looked()) SendMessageW(h, WM_APP, 0, 0); else if (d && !was && open_ && !behind && wait_ < 0 && !busy() && GetTickCount64() - openedAt > 400) close_(); was = d; }          // the key is looked at here and not with the frames of the game: they stand still in its menu. The usual key opens it as well, whatever has been chosen: nobody is to be locked out
    static int was_[13]; int now[13] = {(int)news::on, drive::laneNow(), drive::cruiseNow(), drive::stays(), view, left, words::now, panels::keysWanted[0], panels::keysWanted[1], panels::keysWanted[2], swappedAt && GetTickCount64() - swappedAt < 3500, drive::lane.at != nullptr, drive::cc.at != nullptr}; if (open_ && memcmp(now, was_, sizeof now)) { memcpy(was_, now, sizeof now); show(); }
    if (open_ && other()) { close_(); return 0; }
    const UINT z = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
    DWORD id = 0; const HWND f = GetForegroundWindow(); if (f) GetWindowThreadProcessId(f, &id); const bool here = f && id == GetCurrentProcessId(); listen(here); tellNews(here, f);
    if (open_ && here && behind) behind = false, SetWindowPos(shade, HWND_TOPMOST, 0, 0, 0, 0, z | SWP_SHOWWINDOW), SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, z);                     // back at the game
    if (open_ && here && f == gameWnd && GetTickCount64() - openedAt > 250) step = 2, SetForegroundWindow(h), step = 1;          // it stays in front of the game until it is closed
    if (parked && !open_ && here) { SendMessageW(h, WM_APP, 1, 0); return 0; }
    if (open_ && f && !here) {                                                          // another program is in front: the settings stay on the game, but under that program. Only when the game itself has gone (full screen, minimized) do they go too
      if (!gameWnd || IsIconic(gameWnd)) { hold::close(false); open_ = 0; wait_ = -1; behind = false; parked = true; tell("the game is minimized, hidden so long"); ShowWindow(shade, SW_HIDE); ShowWindow(h, SW_HIDE); }
      else if (!behind) { behind = true; if (wait_ >= 0) wait_ = -1, show(); if (!(GetWindowLongW(gameWnd, GWL_EXSTYLE) & WS_EX_TOPMOST)) { ShowWindow(shade, SW_HIDE); SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0, z); SetWindowPos(h, GetAncestor(f, GA_ROOT), 0, 0, 0, 0, z); } } } return 0; }
  case WM_APP: {                                                               // open
    if (other()) return 0;
    note("[Volvo dash] settings: opening"); step = 3; parked = behind = false; { const HWND f = GetForegroundWindow(); if (f != h && f != shade) gameWnd = f; } RECT r = {0, 0, 1920, 1080}; if (gameWnd) GetWindowRect(gameWnd, &r); if (r.bottom - r.top < 480 || r.right - r.left < 640 || r.left < -20000) { MONITORINFO mi = {}; mi.cbSize = sizeof mi; if (GetMonitorInfoW(MonitorFromWindow(gameWnd, MONITOR_DEFAULTTOPRIMARY), &mi)) r = mi.rcMonitor; }          // some small window of another program is in front: the whole screen
    K = (r.bottom - r.top) / 1080.f; K = K < .85f ? .85f : K > 3 ? 3 : K; hot = picked = wait_ = pressed = -1; swappedAt = 0; over = false; words::choose(language()); face(); { static bool said; if (!said) { said = true; char l[200] = ""; for (int i = 0; i < (int)(sizeof words::ALL / sizeof *words::ALL); i++) if (fontOf(i)) strcat(l, " "), strcat(l, words::ALL[i].code); note("[Volvo dash] settings: Windows speaks %s, shown %s in %ls; this computer can write%s", language(), words::ALL[words::now].code, face(), l); } } open_ = 1; openedAt = GetTickCount64();
SetWindowPos(shade, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW); SetWindowPos(h, HWND_TOPMOST, r.left + (r.right - r.left) / 22, std::max((int)r.top, std::min((int)(r.top + (r.bottom - r.top) / 9), (int)(r.bottom - H * K))), (int)(W * K + .5f), (int)(H * K + .5f), SWP_SHOWWINDOW | (w ? SWP_NOMOVE : 0)); show(); ClipCursor(nullptr); for (int i = 0; i < 20 && ShowCursor(TRUE) < 0; i++); SetForegroundWindow(h); SetFocus(h); hold::close(true); tell(hold::ready ? "opened" : "opened, but the game's mouse and keys could not be held"); return 0; }
  case WM_APP + 1: close_(); return 0;
  case WM_APP + 2: if (!open_ && GetTickCount64() - closedAt > 400) SendMessageW(h, WM_APP, 0, 0); return 0;
  case WM_APP + 3: if (open_) { if (!behind && wait_ < 0 && GetTickCount64() - openedAt > 400) close_(); } else if (GetTickCount64() - closedAt > 400) SendMessageW(h, WM_APP, 0, 0); return 0;          // the key
  case WM_CLOSE: close_(); return 0;
  case WM_DESTROY: if (!quitting) note("[Volvo dash] settings: the window was destroyed by somebody"); return 0; }
  return DefWindowProcW(h, m, w, l);
}
// Behind the settings the whole game lies under a sheet that is as good as clear and takes every click: a click beside them does nothing
static LRESULT CALLBACK sheet(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) { case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_SETCURSOR: SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW)); return TRUE; case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: if (wait_ >= 0) wait_ = -1, show(); if (GetForegroundWindow() != wnd) SetForegroundWindow(wnd); return 0; case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, (HBRUSH)GetStockObject(BLACK_BRUSH)); return 1; } case WM_CLOSE: return 0; }
  return DefWindowProcW(h, m, w, l);
}
static DWORD WINAPI run(void *ready) {
  const LONG mine = turn; ULONG_PTR tok = 0; GdiplusStartupInput in; if (GdiplusStartup(&tok, &in, nullptr) != Ok) { SetEvent((HANDLE)ready); return 0; }
  WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = self_; c.lpszClassName = L"VolvoDashSettings"; c.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); c.style = CS_DBLCLKS; RegisterClassW(&c); WNDCLASSW b = {}; b.lpfnWndProc = sheet; b.hInstance = self_; b.lpszClassName = L"VolvoDashSheet"; RegisterClassW(&b);
  const HWND a = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, c.lpszClassName, TITLE, WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, self_, nullptr), d = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, b.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, self_, nullptr);
  const HWND e = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"Static", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, self_, nullptr); toast = e;
  if (d) SetLayeredWindowAttributes(d, 0, 1, LWA_ALPHA); wnd = a; shade = d; beat = GetTickCount64(); SetEvent((HANDLE)ready); int quits = 0;
  if (a) { SetTimer(a, 1, 40, nullptr); MSG m; for (;;) { step = 0; const BOOL g = GetMessageW(&m, nullptr, 0, 0); if (quitting || turn != mine || !IsWindow(a)) break; if (g <= 0) { if (++quits > 50) break; if (quits == 1) note("[Volvo dash] settings: somebody told the thread to end (%d), it goes on", (int)g); continue; } TranslateMessage(&m); DispatchMessageW(&m); } }
  if (turn == mine && tap) UnhookWindowsHookEx(tap), tap = nullptr;
  if (turn == mine) toast = nullptr; if (e) DestroyWindow(e); if (d) DestroyWindow(d); if (a && IsWindow(a)) DestroyWindow(a); if (turn == mine) shade = wnd = nullptr, open_ = 0; GdiplusShutdown(tok); return 0;
}
// What is to stand in the game's log: noted here, written with the next frame, as only the game's own thread may write there
static char notes[16][240]; static volatile LONG noted; static LONG written;
static void note(const char *f, ...) { va_list a; va_start(a, f); const LONG n = noted; if (n - written < 16) { vsnprintf(notes[n & 15], sizeof notes[0], f, a); InterlockedExchange(&noted, n + 1); } va_end(a); }
static bool told(char *o, size_t n) { if (written == noted) return false; strncpy(o, notes[written & 15], n - 1); o[n - 1] = 0; written++; return true; }
static void tell(const char *what) { RECT r = {}, g = {}; if (wnd) GetWindowRect(wnd, &r); if (gameWnd) GetWindowRect(gameWnd, &g); const HWND f = GetForegroundWindow(); note("[Volvo dash] settings: %s; at %ld %ld, %ld x %ld, seen %d, in front: %s; the game %ld %ld, %ld x %ld", what, r.left, r.top, r.right - r.left, r.bottom - r.top, wnd ? (int)IsWindowVisible(wnd) : 0, f == wnd ? "ours" : f == gameWnd ? "the game" : "another", g.left, g.top, g.right - g.left, g.bottom - g.top); }
static bool busy() { const ULONGLONG t = GetTickCount64(); return wait_ >= 0 || t - takenAt < 500; }          // a new key is being taken: it does nothing yet
static void ask() { if (wnd && !open_ && !busy() && GetTickCount64() - closedAt > 400) PostMessageW(wnd, WM_APP + 2, 0, 0); }
static void start() {
  if (thread) return; quitting = 0; HANDLE e = CreateEventW(nullptr, TRUE, FALSE, nullptr); thread = CreateThread(nullptr, 0, run, e, 0, nullptr); if (thread) WaitForSingleObject(e, 1500); CloseHandle(e); if (!wnd) tell("the window could not be made"); else note("[Volvo dash] settings: the keys are %x, %x, %x", panels::keysWanted[0], panels::keysWanted[1], panels::keysWanted[2]); }
// With the frames of the game: does the thread still live? One that has ended or stands still (seen for three seconds) is left alone and a new one takes its place
static void watch() {
  static ULONGLONG since, last; static int again; const ULONGLONG t = GetTickCount64(); if (!thread || t - last < 250) return; const bool gap = t - last > 1500; last = t; const bool ended = WaitForSingleObject(thread, 0) == WAIT_OBJECT_0, lost = ended || !wnd || !IsWindow(wnd); if (!lost && (t - beat < 1500 || gap)) { since = 0; return; }
  if (!lost) { if (!since) since = t; if (t - since < 3000) return; } since = 0; if (again >= 6) return; again++;
  note("[Volvo dash] settings: the thread %s (step %d, last seen %llu ms ago, open %d), a new one starts", ended ? "has ended" : lost ? "has lost its window" : "stands still", (int)step, t - beat, (int)open_);
  hold::close(false); turn++; const HWND a = wnd, d = shade; if (toast) ShowWindowAsync(toast, SW_HIDE); toast = nullptr; wnd = shade = nullptr; open_ = 0; parked = behind = false; wait_ = -1; if (a) PostMessageW(a, WM_NULL, 0, 0); if (d) ShowWindowAsync(d, SW_HIDE); if (a) ShowWindowAsync(a, SW_HIDE); CloseHandle(thread); thread = nullptr; start();
}
static void stop() { if (!news::stop()) { HMODULE m; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&show, &m); } quitting = 1; hold::close(false); if (thread) { if (wnd) PostMessageW(wnd, WM_NULL, 0, 0); WaitForSingleObject(thread, 3000); CloseHandle(thread); thread = nullptr; } hold::remove(self_); }
}
