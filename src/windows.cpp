#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <mmsystem.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <atomic>
#include <algorithm>
#include <thread>
#include "platform.h"

static HINSTANCE self() { HMODULE m = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&self, &m); return m; }
static std::wstring folder(bool make) {
    wchar_t t[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"D11_SOUNDS", t, MAX_PATH); if (n && n < MAX_PATH) return t;      // for the tests
    PWSTR d = nullptr; std::wstring p, old; if (SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &d) == S_OK) p = std::wstring(d) + L"\\D11", old = std::wstring(d) + L"\\DD11 Synth"; CoTaskMemFree(d);
    auto there = [](const std::wstring& f) { return GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES; };
    if (!p.empty() && !there(p) && there(old) && !MoveFileW(old.c_str(), p.c_str())) p = old;      // up to 1.1 it was called DD11 Synth
    if (make && !p.empty()) CreateDirectoryW(p.c_str(), nullptr); return p;
}
static std::wstring path(const char* name, bool make) { return folder(make) + L"\\" + std::wstring(name, name + strlen(name)); }
FILE* openFile(const char* name, bool write) { return write ? _wfopen((path(name, true) + L".new").c_str(), L"w") : _wfopen(path(name, false).c_str(), L"r"); }
void keepFile(const char* name) { MoveFileExW((path(name, true) + L".new").c_str(), path(name, true).c_str(), MOVEFILE_REPLACE_EXISTING); }
std::string keyName(int code) { UINT vk = MapVirtualKeyW(code & 0xFF, MAPVK_VSC_TO_VK), c = vk ? MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR) & 0xFFFF : 0; return c > 32 && c < 127 ? std::string(1, (char)c) : ""; }

struct WinWindow : Window {
    Canvas& C; HWND wnd = nullptr; int w, h; const uint32_t* pic;
    WinWindow(void* parent, int w_, int h_, Canvas& c) : C(c), w(w_), h(h_), pic(c.tick()) {
        WNDCLASSW k = {}; k.lpfnWndProc = proc; k.hInstance = self(); k.hCursor = LoadCursor(nullptr, IDC_ARROW); k.lpszClassName = L"D11Screen"; RegisterClassW(&k);
        wnd = CreateWindowExW(0, k.lpszClassName, L"", WS_CHILD | WS_VISIBLE, 0, 0, w, h, (HWND)parent, nullptr, self(), nullptr); if (!wnd) return;
        SetWindowLongPtrW(wnd, GWLP_USERDATA, (LONG_PTR)this); SetTimer(wnd, 1, 33, nullptr);
    }
    ~WinWindow() { if (wnd) { KillTimer(wnd, 1); SetWindowLongPtrW(wnd, GWLP_USERDATA, 0); DestroyWindow(wnd); } UnregisterClassW(L"D11Screen", self()); }      // stays when another window still uses it
    void* handle() override { return wnd; }
    void resize(int a, int b) override { w = std::max(1, a); h = std::max(1, b); if (wnd) { SetWindowPos(wnd, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE); InvalidateRect(wnd, nullptr, FALSE); } }
    void paint(HDC dc) { BITMAPINFO b = {}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), Canvas::W, -Canvas::H, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; SetStretchBltMode(dc, COLORONCOLOR); StretchDIBits(dc, 0, 0, w, h, 0, 0, Canvas::W, Canvas::H, pic, &b, DIB_RGB_COLORS, SRCCOPY); }
    static LRESULT CALLBACK proc(HWND q, UINT m, WPARAM a, LPARAM l) {
        auto* v = (WinWindow*)GetWindowLongPtrW(q, GWLP_USERDATA); if (!v) return DefWindowProcW(q, m, a, l);
        int x = GET_X_LPARAM(l) * Canvas::W / v->w, y = GET_Y_LPARAM(l) * Canvas::H / v->h;
        switch (m) {
            case WM_TIMER: v->pic = v->C.tick(); InvalidateRect(q, nullptr, FALSE); return 0;
            case WM_ERASEBKGND: return 1;
            case WM_PAINT: { PAINTSTRUCT s; HDC dc = BeginPaint(q, &s); v->paint(dc); EndPaint(q, &s); return 0; }
            case WM_PRINTCLIENT: v->paint((HDC)a); return 0;
            case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: SetFocus(q); SetCapture(q); v->C.mouse(1, x, y); return 0;
            case WM_RBUTTONDOWN: SetFocus(q); v->C.mouse(3, x, y); return 0;
            case WM_MOUSEMOVE: v->C.mouse(0, x, y); return 0;
            case WM_LBUTTONUP: v->C.mouse(2, x, y); if (GetCapture() == q) ReleaseCapture(); return 0;
            case WM_CAPTURECHANGED: v->C.mouse(2, 0, 0); return 0;
            case WM_MOUSEWHEEL: { POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)}; ScreenToClient(q, &p); v->C.wheel(p.x * Canvas::W / v->w, p.y * Canvas::H / v->h, GET_WHEEL_DELTA_WPARAM(a) > 0 ? 1 : -1); return 0; }
            case WM_GETDLGCODE: return DLGC_WANTALLKEYS | DLGC_WANTARROWS;
            case WM_KEYDOWN: if ((a == 'Z' || a == 'Y') && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) { if (v->C.undo(a == 'Y' || GetKeyState(VK_SHIFT) < 0)) return 0; break; }
                if (GetKeyState(VK_CONTROL) >= 0 && v->C.key(l >> 16 & 0x1FF, true)) return 0; break;
            case WM_KEYUP: if (v->C.key(l >> 16 & 0x1FF, false)) return 0; break;
            case WM_KILLFOCUS: v->C.blur(); return 0;
        }
        return DefWindowProcW(q, m, a, l);
    }
};
Window* openWindow(void* parent, int w, int h, Canvas& c, void*) { auto* v = new WinWindow(parent, w, h, c); if (v->wnd) return v; delete v; return nullptr; }

#ifdef D11_PROGRAM
static const GUID ENUMERATOR = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}}, IENUMERATOR = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}},
    ICLIENT = {0x1CB9AD4C, 0xDBFA, 0x4c32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}}, IRENDER = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};
static std::atomic<bool> quit{false}; static std::atomic<long long> frames{0};
static void sound(Player* p) {      // plays on the usual device, and finds the new one when it changes
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); IMMDeviceEnumerator* e = nullptr; CoCreateInstance(ENUMERATOR, nullptr, CLSCTX_ALL, IENUMERATOR, (void**)&e);
    while (e && !quit) {
        IMMDevice* d = nullptr; IAudioClient* c = nullptr; IAudioRenderClient* r = nullptr; HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr); LPWSTR id = nullptr; UINT32 size = 0; WAVEFORMATEX* mix = nullptr;
        if (SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d)) && SUCCEEDED(d->GetId(&id)) && SUCCEEDED(d->Activate(ICLIENT, CLSCTX_ALL, nullptr, (void**)&c)) && SUCCEEDED(c->GetMixFormat(&mix))) {
            WAVEFORMATEX f = {WAVE_FORMAT_IEEE_FLOAT, 2, mix->nSamplesPerSec, mix->nSamplesPerSec * 8, 8, 32, 0};
            if (SUCCEEDED(c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | 0x80000000 | 0x08000000, 0, 0, &f, nullptr)) && SUCCEEDED(c->SetEventHandle(ev)) && SUCCEEDED(c->GetBufferSize(&size)) && SUCCEEDED(c->GetService(IRENDER, (void**)&r)) && SUCCEEDED(c->Start())) {
                SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); REFERENCE_TIME period = 100000; c->GetDevicePeriod(&period, nullptr); UINT32 want = std::min<UINT32>(size, (UINT32)(period * 2 * f.nSamplesPerSec / 10000000)); ULONGLONG look = GetTickCount64();
                while (!quit) {
                    WaitForSingleObject(ev, 100); UINT32 pad = 0; if (FAILED(c->GetCurrentPadding(&pad))) break;
                    if (pad < want) { BYTE* b; if (FAILED(r->GetBuffer(want - pad, &b))) break; p->render((float*)b, want - pad, f.nSamplesPerSec); r->ReleaseBuffer(want - pad, 0); frames += want - pad; }
                    if (GetTickCount64() - look > 1000) { look = GetTickCount64(); IMMDevice* n = nullptr; LPWSTR i2 = nullptr; bool same = true; if (SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &n)) && SUCCEEDED(n->GetId(&i2))) same = !wcscmp(id, i2); CoTaskMemFree(i2); if (n) n->Release(); if (!same) break; }
                }
                c->Stop();
            }
        }
        if (r) r->Release(); if (c) c->Release(); if (d) d->Release(); CoTaskMemFree(id); CoTaskMemFree(mix); CloseHandle(ev); if (!quit) Sleep(300);
    }
    if (e) e->Release(); CoUninitialize();
}
static void CALLBACK midiIn(HMIDIIN, UINT m, DWORD_PTR p, DWORD_PTR a, DWORD_PTR) { if (m == MIM_DATA) ((Player*)p)->midi(a & 0xFF, a >> 8 & 0x7F, a >> 16 & 0x7F); }
static HMIDIIN ports[32]; static UINT nports = 0, seen = 0;
static void closeMidi() { while (nports) { HMIDIIN q = ports[--nports]; midiInStop(q); midiInClose(q); } }
static void openMidi(Player* p) { if (midiInGetNumDevs() == seen) return; closeMidi(); seen = midiInGetNumDevs(); for (UINT i = 0; i < seen && nports < 32; i++) if (midiInOpen(&ports[nports], i, (DWORD_PTR)midiIn, (DWORD_PTR)p, CALLBACK_FUNCTION) == MMSYSERR_NOERROR) midiInStart(ports[nports++]); }

struct Top { WinWindow* in; Player* p; };
static LRESULT CALLBACK topProc(HWND q, UINT m, WPARAM a, LPARAM l) {
    auto* t = (Top*)GetWindowLongPtrW(q, GWLP_USERDATA);
    switch (m) {
        case WM_SIZE: if (t && t->in && a != SIZE_MINIMIZED) { int w = LOWORD(l), h = HIWORD(l), k = std::max(1, std::min(w / Canvas::W, h / Canvas::H)); t->in->resize(k * Canvas::W, k * Canvas::H); SetWindowPos(t->in->wnd, nullptr, (w - k * Canvas::W) / 2, (h - k * Canvas::H) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); InvalidateRect(q, nullptr, TRUE); } return 0;      // whole pixels, in the middle
        case WM_GETMINMAXINFO: { RECT r = {0, 0, Canvas::W, Canvas::H}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); ((MINMAXINFO*)l)->ptMinTrackSize = {r.right - r.left, r.bottom - r.top}; return 0; }
        case WM_SETFOCUS: if (t && t->in) SetFocus(t->in->wnd); return 0;
        case WM_TIMER: if (t) openMidi(t->p); return 0;
        case WM_CLOSE: DestroyWindow(q); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(q, m, a, l);
}
int runProgram(const char* title, Canvas& c, Player& p, bool test) {
    if (auto f = (BOOL(WINAPI*)(HANDLE))GetProcAddress(GetModuleHandleW(L"user32"), "SetProcessDpiAwarenessContext")) f((HANDLE)-4);
    HDC s = GetDC(nullptr); int k = std::max(1, (int)(2 * GetDeviceCaps(s, LOGPIXELSX) / 96. + .5)); ReleaseDC(nullptr, s); RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); while (k > 1 && (k * Canvas::W > wa.right - wa.left || k * Canvas::H + 60 > wa.bottom - wa.top)) k--;
    WNDCLASSW w = {}; w.lpfnWndProc = topProc; w.hInstance = self(); w.hCursor = LoadCursor(nullptr, IDC_ARROW); w.hIcon = LoadIconW(self(), MAKEINTRESOURCEW(1)); w.hbrBackground = CreateSolidBrush(RGB(0x18, 0x1a, 0x1e)); w.lpszClassName = L"D11Program"; RegisterClassW(&w);
    RECT r = {0, 0, k * Canvas::W, k * Canvas::H}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); Top t = {nullptr, &p};
    HWND q = CreateWindowExW(test ? WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE : 0, w.lpszClassName, std::wstring(title, title + strlen(title)).c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, self(), nullptr); if (!q) return 1;
    SetWindowLongPtrW(q, GWLP_USERDATA, (LONG_PTR)&t); t.in = new WinWindow(q, k * Canvas::W, k * Canvas::H, c); std::thread th;
    if (test) {      // a phrase on the computer keyboard, played into memory; then the real sound output for a moment, silent
        auto send = [&](UINT m, int code) { SendMessageW(t.in->wnd, m, 0, (LPARAM)code << 16); }; float b[960]; auto peak = [&](int n) { float x = 0; while (n--) { p.render(b, 480, 48000); for (float y : b) x = std::max(x, std::fabs(y)); } return x; };
        float before = peak(20); send(WM_KEYDOWN, 0x2C); send(WM_KEYDOWN, 0x2C); send(WM_KEYDOWN, 0x10); float played = peak(20); send(WM_KEYUP, 0x2C); send(WM_KEYUP, 0x10); for (int i = 0; i < 9; i++) peak(100); float after = peak(10);
        p.midi(0x90, 60, 100); float midi = peak(20); p.midi(0x80, 60, 0); for (int i = 0; i < 9; i++) peak(100); th = std::thread(sound, &p); Sleep(700); openMidi(&p); quit = true; th.join(); closeMidi();
        printf("before %.4f, typed %.4f, let go %.4f, MIDI %.4f, sound device took %lld samples, %u MIDI devices\n", before, played, after, midi, (long long)frames, seen); delete t.in; DestroyWindow(q); return before < 1e-4 && played > .01 && after < 1e-3 && midi > .01 && frames > 0 ? 0 : 1;
    }
    th = std::thread(sound, &p); openMidi(&p); SetTimer(q, 2, 2000, nullptr); ShowWindow(q, SW_SHOW); SetFocus(t.in->wnd);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    quit = true; th.join(); closeMidi(); return 0;
}
int main(int, char**); int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return main(__argc, __argv); }
#endif
