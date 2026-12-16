// winver.c : w5 "About Windows" (Win7-style), reads version info live from the registry
#include <windows.h>

static HFONT fBig, fNorm, fBold;
static HWND g_ok;
static wchar_t g_prod[96], g_ver[128], g_owner[96], g_org[96], g_mem[96], g_disk[96];

static void reg_str(HKEY k, const wchar_t *v, wchar_t *out, DWORD cch) {
    DWORD sz = cch * sizeof(wchar_t), t; out[0] = 0;
    if (RegQueryValueExW(k, v, NULL, &t, (BYTE*)out, &sz) != ERROR_SUCCESS || t != REG_SZ) out[0] = 0;
    out[cch - 1] = 0;
}
static DWORD reg_dw(HKEY k, const wchar_t *v) { DWORD d = 0, sz = sizeof d; RegQueryValueExW(k, v, NULL, NULL, (BYTE*)&d, &sz); return d; }

static void gather(void) {
    HKEY k; wchar_t build[16] = L"?", disp[32] = L"", edition[64] = L"";
    DWORD ubr = 0;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ | KEY_WOW64_64KEY, &k) == ERROR_SUCCESS) {
        reg_str(k, L"CurrentBuild", build, 16); reg_str(k, L"DisplayVersion", disp, 32); reg_str(k, L"EditionID", edition, 64);
        reg_str(k, L"RegisteredOwner", g_owner, 96); reg_str(k, L"RegisteredOrganization", g_org, 96);
        ubr = reg_dw(k, L"UBR"); RegCloseKey(k);
    }
    // ProductName still says "Windows 10" on 11, so derive it from the build number like the real winver does
    const wchar_t *ed = !lstrcmpiW(edition, L"Professional") ? L"Pro" : !lstrcmpiW(edition, L"Core") ? L"Home" : edition;
    wsprintfW(g_prod, L"Windows %s %s", _wtoi(build) >= 22000 ? L"11" : L"10", ed);
    if (disp[0]) wsprintfW(g_ver, L"Version %s (OS Build %s.%u)", disp, build, ubr);
    else wsprintfW(g_ver, L"Version %s.%u", build, ubr);
    if (!g_owner[0]) { DWORD n = 96; GetUserNameW(g_owner, &n); }
    MEMORYSTATUSEX ms = { sizeof ms }; GlobalMemoryStatusEx(&ms);
    ULONGLONG inst = 0; GetPhysicallyInstalledSystemMemory(&inst);
    wchar_t num[32], raw[32]; NUMBERFMTW nf = { 0, 0, 3, L".", L",", 1 };
    wsprintfW(raw, L"%u", (unsigned)(ms.ullTotalPhys >> 20)); GetNumberFormatW(LOCALE_USER_DEFAULT, 0, raw, &nf, num, 32);
    wsprintfW(g_mem, L"Physical memory available to Windows: %s MB", num);
    ULARGE_INTEGER fr, tot, tf; wchar_t sys[MAX_PATH]; GetWindowsDirectoryW(sys, MAX_PATH); sys[3] = 0;
    if (GetDiskFreeSpaceExW(sys, &fr, &tot, &tf)) {
        wsprintfW(raw, L"%u", (unsigned)((tot.QuadPart - tf.QuadPart) >> 20)); GetNumberFormatW(LOCALE_USER_DEFAULT, 0, raw, &nf, num, 32);
        wsprintfW(g_disk, L"Space used on %c: %s MB", sys[0], num);
    }
}

static void fill(HDC dc, int x, int y, int w, int h, COLORREF c) { RECT r = { x, y, x + w, y + h }; HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }
static void vgrad(HDC dc, RECT r, COLORREF a, COLORREF b) {
    TRIVERTEX v[2] = { { r.left, r.top, GetRValue(a) << 8, GetGValue(a) << 8, GetBValue(a) << 8, 0 },
                       { r.right, r.bottom, GetRValue(b) << 8, GetGValue(b) << 8, GetBValue(b) << 8, 0 } };
    GRADIENT_RECT g = { 0, 1 }; GradientFill(dc, v, 2, &g, 1, GRADIENT_FILL_RECT_H);
}
static void text(HDC dc, HFONT f, COLORREF c, int x, int y, int w, const wchar_t *s, UINT fl) {
    SelectObject(dc, f); SetTextColor(dc, c); RECT r = { x, y, x + w, y + 400 }; DrawTextW(dc, s, -1, &r, fl | DT_NOPREFIX);
}
static int text_h(HDC dc, HFONT f, int w, const wchar_t *s) {
    SelectObject(dc, f); RECT r = { 0, 0, w, 0 }; DrawTextW(dc, s, -1, &r, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX); return r.bottom;
}

static void paint(HWND hw, HDC dc) {
    RECT rc; GetClientRect(hw, &rc); int W = rc.right;
    fill(dc, 0, 0, W, rc.bottom, RGB(255, 255, 255)); SetBkMode(dc, TRANSPARENT);
    // banner: Win7-ish blue sweep with the four-pane logo
    RECT bn = { 0, 0, W, 96 }; vgrad(dc, bn, RGB(14, 46, 102), RGB(36, 128, 206));
    for (int i = 0; i < 6; i++) fill(dc, 0, 96 - 6 + i, W, 1, RGB(255 - i * 18, 255 - i * 12, 255));   // soft glow under the banner
    int lx = 28, ly = 22, s = 22, g = 3;
    for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++) fill(dc, lx + c * (s + g), ly + r * (s + g), s, s, RGB(255, 255, 255));
    text(dc, fBig, RGB(255, 255, 255), lx + 2 * s + g + 18, 18, W, L"Windows 11", DT_SINGLELINE);
    text(dc, fNorm, RGB(200, 226, 255), lx + 2 * s + g + 21, 62, W, L"500MB edition \x00b7 w5shell", DT_SINGLELINE);
    fill(dc, 14, 112, W - 28, 1, RGB(214, 214, 214));
    // body
    int x = 28, w = W - 56, y = 124;
    text(dc, fBold, RGB(0, 0, 0), x, y, w, L"Microsoft Windows", DT_SINGLELINE); y += 18;
    text(dc, fNorm, RGB(0, 0, 0), x, y, w, g_ver, DT_SINGLELINE); y += 18;
    text(dc, fNorm, RGB(0, 0, 0), x, y, w, L"\x00a9 Microsoft Corporation. All rights reserved.", DT_SINGLELINE); y += 30;
    wchar_t para[512];
    wsprintfW(para, L"The %s operating system and its user interface are protected by trademark and other pending or existing intellectual property rights in the United States and other countries/regions.", g_prod);
    text(dc, fNorm, RGB(0, 0, 0), x, y, w, para, DT_WORDBREAK); y += text_h(dc, fNorm, w, para) + 12;
    const wchar_t *diet = L"This copy has been put on a diet: it fits in 500 MB. The shell, Task Manager, Notepad, Control Panel and this dialog were rewritten from scratch to make room.";
    text(dc, fNorm, RGB(90, 90, 90), x, y, w, diet, DT_WORDBREAK); y += text_h(dc, fNorm, w, diet) + 12;
    text(dc, fNorm, RGB(0, 0, 0), x, y, w, g_mem, DT_SINGLELINE); y += 18;
    if (g_disk[0]) { text(dc, fNorm, RGB(0, 0, 0), x, y, w, g_disk, DT_SINGLELINE); y += 18; }
    y += 14;
    text(dc, fNorm, RGB(0, 0, 0), x, y, w, L"This product is licensed under the Microsoft Software License Terms to:", DT_WORDBREAK); y += 20;
    text(dc, fNorm, RGB(0, 0, 0), x + 18, y, w, g_owner, DT_SINGLELINE); y += 18;
    if (g_org[0] && lstrcmpiW(g_org, g_owner)) text(dc, fNorm, RGB(0, 0, 0), x + 18, y, w, g_org, DT_SINGLELINE);
}

static LRESULT CALLBACK wp(HWND hw, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        g_ok = CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 88, 26, hw, (HMENU)IDOK, NULL, NULL);
        SendMessageW(g_ok, WM_SETFONT, (WPARAM)fNorm, 0); SetFocus(g_ok); return 0;
    case WM_SIZE: { RECT r; GetClientRect(hw, &r); MoveWindow(g_ok, r.right - 88 - 16, r.bottom - 26 - 14, 88, 26, TRUE); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps); RECT r; GetClientRect(hw, &r);
        HDC mem = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, r.right, r.bottom); HGDIOBJ ob = SelectObject(mem, bm);
        paint(hw, mem); BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bm); DeleteDC(mem); EndPaint(hw, &ps); return 0;
    }
    case WM_CTLCOLORBTN: return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_COMMAND: if (LOWORD(w) == IDOK || LOWORD(w) == IDCANCEL) DestroyWindow(hw); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hw, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    gather();
    fBig = CreateFontW(-34, 0, 0, 0, FW_LIGHT, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Light");
    fNorm = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    fBold = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    WNDCLASSW wc = { 0 }; wc.lpfnWndProc = wp; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.lpszClassName = L"W5Winver"; RegisterClassW(&wc);
    RECT r = { 0, 0, 470, 470 }; DWORD st = WS_CAPTION | WS_SYSMENU | WS_POPUP;
    AdjustWindowRect(&r, st, FALSE);
    int w = r.right - r.left, h = r.bottom - r.top, sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
    HWND hw = CreateWindowExW(WS_EX_DLGMODALFRAME, L"W5Winver", L"About Windows", st, (sx - w) / 2, (sy - h) / 2 - 20, w, h, NULL, NULL, hi, NULL);
    ShowWindow(hw, SW_SHOW); SetForegroundWindow(hw);
    MSG msg; while (GetMessageW(&msg, NULL, 0, 0) > 0) { if (!IsDialogMessageW(hw, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); } }
    return 0;
}
