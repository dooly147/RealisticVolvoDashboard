// Is there a newer version on GitHub? Asked once when the game starts, only if the settings allow it. Only the number of the newest version is read: nothing about the player is sent, nothing is downloaded and no file is changed.
#include <objbase.h>
#include <winhttp.h>
#include <shellapi.h>
#define NEWS_HOME L"https://github.com/dooly147/RealisticVolvoDashboard"
namespace news {
static volatile LONG on = 1, found; static char latest[16]; static HANDLE thread; static HINTERNET volatile request;          // found: 1 a newer one, 2 none, 3 not reached
static bool number(const char *s, int *n) {                                  // "1.2" or "1.2.3", nothing else
  n[0] = n[1] = n[2] = 0; if (strlen(s) > 11) return false; int k = 0, d = 0; for (; *s; s++) { if (*s >= '0' && *s <= '9') { if (++d > 3) return false; n[k] = n[k] * 10 + *s - '0'; } else if (*s == '.' && d && k < 2) k++, d = 0; else return false; } return d > 0;
}
static bool newer(const char *a, const char *b) { int x[3], y[3]; if (!number(a, x) || !number(b, y)) return false; for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i]; return false; }
static bool tagOf(const wchar_t *where, char *o) {                            // GitHub answers with the address of the newest one: .../releases/tag/v1.2
  const wchar_t *t = wcsstr(where, L"/releases/tag/"); if (!t) return false; t += 14; if (*t == L'v' || *t == L'V') t++; int n = 0; for (; *t && *t != L'?' && *t != L'#'; t++) { if (n > 10 || *t > 126) return false; o[n++] = (char)*t; } o[n] = 0; int x[3]; return number(o, x);
}
// Which pointer the game shows now: 2 the usual one, as in its menus, 3 it is busy, -1 none, as while it loads and while one drives; -2 not known (another version of the game)
static unsigned char *volatile uiAt; static volatile LONG uiShift, looked;
static bool same(const unsigned char *a, const int *p, int n) { for (int i = 0; i < n; i++) if (p[i] >= 0 && a[i] != p[i]) return false; return true; }
static void seek() {
  static const int SET[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x1d, -1, -1, -1, -1, 0x48, 0x8d, 0x54, 0x24, 0x30, 0x48, 0x89, 0x4c, 0x24, 0x38, 0x48, 0x83, 0xf9, 0xff, 0xc7, 0x44, 0x24, 0x30, 0, 0, 0, 0, 0x4c, 0x8b, 0x8b}, NOW[] = {0x48, 0x8b, 0x97, -1, -1, 0, 0, 0x48, 0x3b, 0xea, 0x0f, 0x84, -1, -1, -1, -1, 0x48, 0x83, 0xfa, 0xff, 0x74};
  auto *m = (unsigned char *)GetModuleHandleW(nullptr); auto *nt = (IMAGE_NT_HEADERS64 *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew); auto *s = IMAGE_FIRST_SECTION(nt); unsigned char *t = m + s->VirtualAddress, *a = nullptr, *b = nullptr; const size_t n = s->Misc.VirtualSize; int na = 0, nb = 0; if (n < 100) return;
  for (size_t i = 0; i + 64 < n; i++) { if (t[i] == 0x40 && t[i + 1] == 0x53 && same(t + i, SET, sizeof SET / 4)) a = t + i, na++; else if (t[i] == 0x48 && t[i + 2] == 0x97 && same(t + i, NOW, sizeof NOW / 4)) b = t + i, nb++; }
  if (na == 1 && nb == 1) { int d; memcpy(&d, b + 3, 4); uiShift = d; memcpy(&d, a + 9, 4); unsigned char *g = a + 13 + d; if (g > m && g + 8 < m + nt->OptionalHeader.SizeOfImage) uiAt = g; }
}
static long long pointer() { unsigned char *u = nullptr; long long v = -1; SIZE_T k; if (!uiAt) return -2; const HANDLE me = GetCurrentProcess(); if (!ReadProcessMemory(me, uiAt, &u, 8, &k) || !u || !ReadProcessMemory(me, u + uiShift, &v, 8, &k)) return -1; return v < 0 || v > 15 ? -1 : v; }
static void drop() { if (HINTERNET r = InterlockedExchangePointer((void *volatile *)&request, nullptr)) WinHttpCloseHandle(r); }
static DWORD WINAPI look(void *) {
#ifdef NEWS_TEST
  const wchar_t *HOST = L"127.0.0.1"; const INTERNET_PORT PORT = 8099; const DWORD SAFE = 0;
#else
  const wchar_t *HOST = L"github.com"; const INTERNET_PORT PORT = INTERNET_DEFAULT_HTTPS_PORT; const DWORD SAFE = WINHTTP_FLAG_SECURE;
#endif
  if (!looked) seek(), InterlockedExchange(&looked, 1); LONG r = 3; const wchar_t *ME = L"RealisticVolvoDashboard"; HINTERNET s = WinHttpOpen(ME, 4 /* the proxy of Windows */, nullptr, nullptr, 0); if (!s) s = WinHttpOpen(ME, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
  if (s) { WinHttpSetTimeouts(s, 5000, 5000, 5000, 5000); if (HINTERNET c = WinHttpConnect(s, HOST, PORT, 0)) {
      if (HINTERNET q = WinHttpOpenRequest(c, L"HEAD", L"/dooly147/RealisticVolvoDashboard/releases/latest", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, SAFE)) { InterlockedExchangePointer((void *volatile *)&request, q); DWORD no = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION; WinHttpSetOption(q, WINHTTP_OPTION_DISABLE_FEATURE, &no, sizeof no);
        wchar_t to[300] = L""; DWORD n = sizeof to - 2; char t[16]; if (WinHttpSendRequest(q, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(q, nullptr) && WinHttpQueryHeaders(q, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, to, &n, WINHTTP_NO_HEADER_INDEX) && tagOf(to, t)) { strcpy(latest, t); r = newer(t, VERSION) ? 1 : 2; } drop(); }
      WinHttpCloseHandle(c); } WinHttpCloseHandle(s); }
  InterlockedExchange(&found, r); return 0;
}
static void start() { if (!on || thread || found == 1 || found == 2) return; found = 0; thread = CreateThread(nullptr, 0, look, nullptr, 0, nullptr); }
static void tidy() { if (thread && WaitForSingleObject(thread, 0) == WAIT_OBJECT_0) CloseHandle(thread), thread = nullptr; }
static bool stop() { if (!thread) return true; drop(); const bool gone = WaitForSingleObject(thread, 3000) == WAIT_OBJECT_0; if (gone) CloseHandle(thread), thread = nullptr; return gone; }          // false: it still waits for an answer, the plugin has to stay in memory
static DWORD WINAPI page(void *) { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); ShellExecuteW(nullptr, L"open", NEWS_HOME, nullptr, nullptr, SW_SHOWNORMAL); CoUninitialize(); return 0; }
static void open() { if (HANDLE h = CreateThread(nullptr, 0, page, nullptr, 0, nullptr)) CloseHandle(h); }          // always our own page, never an address that came over the net
}
