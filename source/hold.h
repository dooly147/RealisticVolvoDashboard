// While the settings are open the game gets nothing of the mouse and the keyboard: it reads them through DirectInput, whatever window is in front, so that a click would turn the view and a key would work in the truck.
// The two functions with which every device is read (GetDeviceState, GetDeviceData) go through ours; wheels, pedals and pads pass untouched.
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
namespace hold {
typedef HRESULT(WINAPI *State)(void *, DWORD, void *); typedef HRESULT(WINAPI *Data)(void *, DWORD, DIDEVICEOBJECTDATA *, DWORD *, DWORD);
struct Table { void **at; State state; Data data; }; static Table table[2]; static volatile LONG shut, ready; static volatile ULONGLONG shutAt; static struct { void *dev; int type; } known[16];
static int typeOf(void *dev) {                                            // 1 a mouse, 2 a keyboard, 0 anything else
  for (auto &k : known) if (k.dev == dev) return k.type; DIDEVCAPS c = {}; c.dwSize = sizeof c; int t = 0; if (SUCCEEDED(((IDirectInputDevice8W *)dev)->GetCapabilities(&c))) t = (c.dwDevType & 0xff) == DI8DEVTYPE_MOUSE ? 1 : (c.dwDevType & 0xff) == DI8DEVTYPE_KEYBOARD ? 2 : 0; else return 0;
  static LONG n; auto &k = known[(InterlockedIncrement(&n) - 1) & 15]; k.type = t; k.dev = dev; return t;
}
// The keyboard as the game reads it, by the places of the keys: some program may keep a key from Windows' own answer (GetAsyncKeyState) while one drives, the game still gets it
static volatile unsigned char keys[256]; static volatile ULONGLONG keysAt; static volatile LONG reads;
static bool down(int vk) { if (GetTickCount64() - keysAt > 1000) return false; if (vk == 0x11) return keys[0x1d] || keys[0x9d]; if (vk == 0x12) return keys[0x38] || keys[0xb8]; if (vk == 0x10) return keys[0x2a] || keys[0x36]; const UINT c = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX); const int k = (c & 0x7f) | ((c >> 8) == 0xe0 || (vk >= 0x21 && vk <= 0x2e) ? 0x80 : 0); return (c & 0x7f) && keys[k]; }
static bool pressed(int type) { if (type == 1) { for (int k : {1, 2, 4, 5, 6}) if (GetAsyncKeyState(k) & 0x8000) return true; return false; } for (int k = 8; k < 255; k++) if (GetAsyncKeyState(k) & 0x8000) return true; return false; }
// 1 open: nothing gets through; 2 just closed: still nothing, until all is let go (the Esc that has closed the window must not open the game's menu); 0 free
static bool held(int type) {
  static volatile LONG after[3]; if (!type) return false; if (shut == 1) { after[type] = 1; return true; } if (!after[type]) return false; const ULONGLONG t = GetTickCount64() - shutAt; if ((t > 120 && !pressed(type)) || t > 5000) { after[type] = 0; return false; } return true;
}
static HRESULT state(int i, void *dev, DWORD n, void *to) { const HRESULT r = table[i].state(dev, n, to); if (SUCCEEDED(r) && to && ready && n == 256 && typeOf(dev) == 2) { for (int k = 0; k < 256; k++) keys[k] = ((unsigned char *)to)[k] & 0x80; keysAt = GetTickCount64(); reads |= 1; } if (SUCCEEDED(r) && to && ready && held(typeOf(dev))) memset(to, 0, n); return r; }
static HRESULT data(int i, void *dev, DWORD size, DIDEVICEOBJECTDATA *to, DWORD *n, DWORD flags) {          // what is let go gets through, so that nothing stays pressed for the game
  const HRESULT r = table[i].data(dev, size, to, n, flags); if (SUCCEEDED(r) && to && n && size >= 8 && ready && !(flags & DIGDD_PEEK) && typeOf(dev) == 2) { for (DWORD j = 0; j < *n; j++) { auto *a = (DIDEVICEOBJECTDATA *)((unsigned char *)to + j * size); if (a->dwOfs < 256) keys[a->dwOfs] = a->dwData & 0x80; } keysAt = GetTickCount64(); reads |= 2; } if (SUCCEEDED(r) && to && n && *n && size >= 8 && ready && held(typeOf(dev))) { DWORD k = 0; for (DWORD j = 0; j < *n; j++) { auto *a = (unsigned char *)to + j * size; if (((DIDEVICEOBJECTDATA *)a)->dwData == 0) { if (j != k) memmove((unsigned char *)to + k * size, a, size); k++; } } *n = k; } return r;
}
static HRESULT WINAPI state0(void *d, DWORD n, void *t) { return state(0, d, n, t); } static HRESULT WINAPI state1(void *d, DWORD n, void *t) { return state(1, d, n, t); }
static HRESULT WINAPI data0(void *d, DWORD s, DIDEVICEOBJECTDATA *t, DWORD *n, DWORD f) { return data(0, d, s, t, n, f); } static HRESULT WINAPI data1(void *d, DWORD s, DIDEVICEOBJECTDATA *t, DWORD *n, DWORD f) { return data(1, d, s, t, n, f); }
static const State STATES[2] = {state0, state1}; static const Data DATAS[2] = {data0, data1};
static void swapAt(void **p, void *v) { DWORD o; if (VirtualProtect(p, sizeof v, PAGE_READWRITE, &o)) { InterlockedExchangePointer(p, v); DWORD x; VirtualProtect(p, sizeof v, o, &x); } }
static bool install() {
  if (ready) return true; wchar_t p[MAX_PATH + 16]; const UINT l = GetSystemDirectoryW(p, MAX_PATH); if (!l || l > MAX_PATH) return false; wcscat(p, L"\\dinput8.dll"); const HMODULE m = LoadLibraryW(p); if (!m) return false;
  auto make = (HRESULT(WINAPI *)(HINSTANCE, DWORD, REFIID, void **, IUnknown *))(void *)GetProcAddress(m, "DirectInput8Create"); if (!make) return false;
  static const GUID IID[2] = {{0xBF798031, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}}, {0xBF798030, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}}}, MOUSE = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};          // the wide one, the narrow one
  int n = 0; for (int i = 0; i < 2; i++) { IDirectInput8W *di = nullptr; IDirectInputDevice8W *dev = nullptr; if (FAILED(make(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID[i], (void **)&di, nullptr)) || !di) continue;
    if (SUCCEEDED(di->CreateDevice(MOUSE, &dev, nullptr)) && dev) { void **vt = *(void ***)dev; if (!i || vt != table[0].at) { table[i].state = (State)vt[9]; table[i].data = (Data)vt[10]; table[i].at = vt; swapAt(vt + 9, (void *)STATES[i]); swapAt(vt + 10, (void *)DATAS[i]); n++; } dev->Release(); } di->Release(); }
  ready = n > 0; return n > 0;
}
static void close(bool on) { if (on) { if (install()) InterlockedExchange(&shut, 1); } else if (shut == 1) { shutAt = GetTickCount64(); InterlockedExchange(&shut, 0); } }
static void remove(HMODULE self) {                                         // at the end: put back what was there; if someone else has put his own over ours since, ours has to stay where it is
  shut = 0; if (!ready) return; ready = 0; bool stay = false; for (int i = 0; i < 2; i++) { auto &t = table[i]; if (!t.at) continue; if (t.at[9] == (void *)STATES[i]) swapAt(t.at + 9, (void *)t.state); else stay = true; if (t.at[10] == (void *)DATAS[i]) swapAt(t.at + 10, (void *)t.data); else stay = true; }
  if (stay) { HMODULE m; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&install, &m); } else { Sleep(30); memset(table, 0, sizeof table); } (void)self;
}
}
