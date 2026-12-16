// explorer.c : w5 Explorer. A Win7-style frame around the shell's own ExplorerBrowser (ExplorerFrame.dll + DefView),
// so views, context menus, drag & drop, copy dialogs and the nav pane are the real thing; no XAML, no AppX.
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <shlwapi.h>
#include <commctrl.h>

#define TOP_H 40
enum { BTN_BACK = 1, BTN_FWD, BTN_UP, BTN_REFRESH };

static HWND g_wnd, g_addr;
static IExplorerBrowser *g_peb;
static DWORD g_cookie;
static HFONT g_font;
static HICON g_icoSmall, g_icoBig;
static PIDLIST_ABSOLUTE g_cur, g_select;      // current folder, item to select after navigation (/select)
static PIDLIST_ABSOLUTE g_hist[64]; static int g_nhist, g_hpos = -1, g_histMove;
static int g_hot, g_down;
static wchar_t g_addrText[1024];

/* ---------- COM sinks (static objects, refcount is meaningless) ---------- */
static HRESULT STDMETHODCALLTYPE ev_qi(IExplorerBrowserEvents *t, REFIID r, void **pp) {
    if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IExplorerBrowserEvents)) { *pp = t; return S_OK; }
    *pp = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE one_ref(void *t) { (void)t; return 1; }
static void on_nav_complete(PCIDLIST_ABSOLUTE pidl);
static HRESULT STDMETHODCALLTYPE ev_pending(IExplorerBrowserEvents *t, PCIDLIST_ABSOLUTE p) { (void)t; (void)p; return S_OK; }
static HRESULT STDMETHODCALLTYPE ev_view(IExplorerBrowserEvents *t, IShellView *v) { (void)t; (void)v; return S_OK; }
static HRESULT STDMETHODCALLTYPE ev_complete(IExplorerBrowserEvents *t, PCIDLIST_ABSOLUTE p) { (void)t; on_nav_complete(p); return S_OK; }
static HRESULT STDMETHODCALLTYPE ev_failed(IExplorerBrowserEvents *t, PCIDLIST_ABSOLUTE p) { (void)t; (void)p; g_histMove = 0; return S_OK; }
static IExplorerBrowserEventsVtbl ev_vt = { ev_qi, (void*)one_ref, (void*)one_ref, ev_pending, ev_view, ev_complete, ev_failed };
static IExplorerBrowserEvents g_events = { &ev_vt };

static HRESULT STDMETHODCALLTYPE pv_qi(IExplorerPaneVisibility *t, REFIID r, void **pp) {
    if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IExplorerPaneVisibility)) { *pp = t; return S_OK; }
    *pp = NULL; return E_NOINTERFACE;
}
static HRESULT STDMETHODCALLTYPE pv_state(IExplorerPaneVisibility *t, REFEXPLORERPANE ep, EXPLORERPANESTATE *s) {
    (void)t;
    if (IsEqualGUID(ep, &EP_NavPane) || IsEqualGUID(ep, &EP_Commands) || IsEqualGUID(ep, &EP_Commands_Organize) ||
        IsEqualGUID(ep, &EP_Commands_View) || IsEqualGUID(ep, &EP_StatusBar)) *s = EPS_DEFAULT_ON;
    else *s = EPS_DEFAULT_OFF | EPS_FORCE;
    return S_OK;
}
static IExplorerPaneVisibilityVtbl pv_vt = { pv_qi, (void*)one_ref, (void*)one_ref, pv_state };
static IExplorerPaneVisibility g_panes = { &pv_vt };

static HRESULT STDMETHODCALLTYPE sp_qi(IServiceProvider *t, REFIID r, void **pp) {
    if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IServiceProvider)) { *pp = t; return S_OK; }
    *pp = NULL; return E_NOINTERFACE;
}
static HRESULT STDMETHODCALLTYPE sp_qs(IServiceProvider *t, REFGUID svc, REFIID r, void **pp) {
    (void)t; (void)svc;
    if (IsEqualIID(r, &IID_IExplorerPaneVisibility)) { *pp = &g_panes; return S_OK; }
    *pp = NULL; return E_NOINTERFACE;
}
static IServiceProviderVtbl sp_vt = { sp_qi, (void*)one_ref, (void*)one_ref, sp_qs };
static IServiceProvider g_site = { &sp_vt };

/* ---------- navigation ---------- */
static HRESULT g_navhr; static PIDLIST_ABSOLUTE g_startpidl; static int g_retried;
static void hrbox(const wchar_t *what, HRESULT hr) {
    wchar_t m[1024], *sys = NULL;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, (DWORD)hr, 0, (LPWSTR)&sys, 0, NULL);
    wsprintfW(m, L"%s\n\nError 0x%08X%s%s", what, (unsigned)hr, sys ? L": " : L"", sys ? sys : L"");
    if (sys) LocalFree(sys);
    MessageBoxW(g_wnd, m, L"Windows Explorer", MB_ICONERROR);
}
static void browse(PCIDLIST_ABSOLUTE pidl, UINT flags) {
    if (!g_peb || !pidl) return;
    HRESULT hr = IExplorerBrowser_BrowseToIDList(g_peb, pidl, flags);
    /* E_FAIL here is sometimes benign (navigation still completes asynchronously):
       only complain if no navigation completes within 3 s */
    if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_CANCELLED)) { g_navhr = hr; SetTimer(g_wnd, 7, g_retried ? 3000 : 1000, NULL); }
}
static void go_hist(int d) {
    int n = g_hpos + d; if (n < 0 || n >= g_nhist) return;
    g_histMove = d; browse(g_hist[n], SBSP_ABSOLUTE);
}
static void go_up(void) {
    if (!g_cur || ILIsEmpty(g_cur)) return;
    PIDLIST_ABSOLUTE p = ILClone(g_cur); if (ILRemoveLastID(p)) browse(p, SBSP_ABSOLUTE); ILFree(p);
}
static IShellView *cur_view(void) { IShellView *v = NULL; if (g_peb) IExplorerBrowser_GetCurrentView(g_peb, &IID_IShellView, (void**)&v); return v; }
static void refresh(void) { IShellView *v = cur_view(); if (v) { IShellView_Refresh(v); IShellView_Release(v); } }
static void focus_view(void) { IShellView *v = cur_view(); if (v) { IShellView_UIActivate(v, SVUIA_ACTIVATE_FOCUS); IShellView_Release(v); } }

static void set_addr_from(PCIDLIST_ABSOLUTE pidl) {
    PWSTR s = NULL;
    if (SUCCEEDED(SHGetNameFromIDList(pidl, SIGDN_DESKTOPABSOLUTEEDITING, &s))) { lstrcpynW(g_addrText, s, 1024); CoTaskMemFree(s); }
    SetWindowTextW(g_addr, g_addrText);
}
static void on_nav_complete(PCIDLIST_ABSOLUTE pidl) {
    KillTimer(g_wnd, 7); g_navhr = S_OK;
    if (g_cur) ILFree(g_cur);
    g_cur = ILCloneFull(pidl);
    if (g_histMove) g_hpos += g_histMove;
    else {                                          // new navigation: drop the forward stack, push
        for (int i = g_hpos + 1; i < g_nhist; i++) ILFree(g_hist[i]);
        g_nhist = g_hpos + 1;
        if (g_nhist == 64) { ILFree(g_hist[0]); memmove(g_hist, g_hist + 1, sizeof(g_hist[0]) * 63); g_nhist--; }
        g_hist[g_nhist++] = ILCloneFull(pidl); g_hpos = g_nhist - 1;
    }
    g_histMove = 0;
    set_addr_from(pidl);
    PWSTR t = NULL;
    if (SUCCEEDED(SHGetNameFromIDList(pidl, SIGDN_NORMALDISPLAY, &t))) { SetWindowTextW(g_wnd, t); CoTaskMemFree(t); }
    SHFILEINFOW fi;
    HICON os = g_icoSmall, ob = g_icoBig; g_icoSmall = g_icoBig = NULL;
    if (SHGetFileInfoW((LPCWSTR)pidl, 0, &fi, sizeof fi, SHGFI_PIDL | SHGFI_ICON | SHGFI_SMALLICON)) g_icoSmall = fi.hIcon;
    if (SHGetFileInfoW((LPCWSTR)pidl, 0, &fi, sizeof fi, SHGFI_PIDL | SHGFI_ICON | SHGFI_LARGEICON)) g_icoBig = fi.hIcon;
    SendMessageW(g_wnd, WM_SETICON, ICON_SMALL, (LPARAM)g_icoSmall); SendMessageW(g_wnd, WM_SETICON, ICON_BIG, (LPARAM)g_icoBig);
    if (os) DestroyIcon(os);
    if (ob) DestroyIcon(ob);
    InvalidateRect(g_wnd, NULL, FALSE);
    if (g_select) SetTimer(g_wnd, 2, 250, NULL);
}
static void do_select(void) {
    KillTimer(g_wnd, 2); if (!g_select) return;
    IShellView *v = cur_view();
    if (v) { IShellView_SelectItem(v, ILFindLastID(g_select), SVSI_SELECT | SVSI_DESELECTOTHERS | SVSI_ENSUREVISIBLE | SVSI_FOCUSED); IShellView_Release(v); }
    ILFree(g_select); g_select = NULL;
}

static PIDLIST_ABSOLUTE parse(const wchar_t *s) {
    PIDLIST_ABSOLUTE p = NULL; wchar_t x[1024];
    if (!s || !*s) return NULL;
    ExpandEnvironmentStringsW(s, x, 1024);
    if (SUCCEEDED(SHParseDisplayName(x, NULL, &p, 0, NULL))) return p;
    return NULL;
}
static int is_folder(PCIDLIST_ABSOLUTE p) {
    SFGAOF a = SFGAO_FOLDER | SFGAO_STREAM; IShellFolder *sf; PCUITEMID_CHILD c;
    if (SUCCEEDED(SHBindToParent(p, &IID_IShellFolder, (void**)&sf, &c))) { IShellFolder_GetAttributesOf(sf, 1, &c, &a); IShellFolder_Release(sf); }
    else return 1;
    return (a & SFGAO_FOLDER) && !(a & SFGAO_STREAM);   // zip files are folders+streams: open them, don't browse into them
}
static void addr_go(void) {
    wchar_t t[1024]; GetWindowTextW(g_addr, t, 1024);
    PIDLIST_ABSOLUTE p = parse(t);
    if (p && is_folder(p)) { browse(p, SBSP_ABSOLUTE); ILFree(p); focus_view(); return; }
    if (p) { SHELLEXECUTEINFOW se = { sizeof se, SEE_MASK_IDLIST, g_wnd }; se.lpIDList = p; se.nShow = SW_SHOWNORMAL; ShellExecuteExW(&se); ILFree(p); }
    else if ((INT_PTR)ShellExecuteW(g_wnd, NULL, t, NULL, NULL, SW_SHOWNORMAL) <= 32) {   // like the real one: "cmd" in the address bar runs cmd
        wchar_t m[1200]; wsprintfW(m, L"Windows can't find '%s'. Check the spelling and try again.", t);
        MessageBoxW(g_wnd, m, L"Windows Explorer", MB_OK | MB_ICONERROR);
    }
    SetWindowTextW(g_addr, g_addrText);
}

/* ---------- painting ---------- */
static void fill(HDC dc, int x, int y, int w, int h, COLORREF c) { RECT r = { x, y, x + w, y + h }; HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }
static void vgrad(HDC dc, int x, int y, int w, int h, COLORREF a, COLORREF b) {
    TRIVERTEX v[2] = { { x, y, GetRValue(a) << 8, GetGValue(a) << 8, GetBValue(a) << 8, 0 }, { x + w, y + h, GetRValue(b) << 8, GetGValue(b) << 8, GetBValue(b) << 8, 0 } };
    GRADIENT_RECT g = { 0, 1 }; GradientFill(dc, v, 2, &g, 1, GRADIENT_FILL_RECT_V);
}
// point-in-arrow test in unit coords (circle radius 1), arrow pointing left
static int in_arrow(float x, float y) {
    if (x >= -0.52f && x <= 0.46f && y >= -0.13f && y <= 0.13f && x >= -0.12f) return 1;          // shaft
    if (x >= -0.52f && x <= -0.02f) { float hw = 0.42f * (x + 0.52f) / 0.5f; if (y >= -hw && y <= hw) return 1; }   // head
    return 0;
}
// Win7 round back/forward button, anti-aliased by 4x4 supersampling into a premultiplied 32bpp DIB
static void nav_button(HDC dc, int x0, int y0, int d, int dir, int state) {
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), d, -d, 1, 32, BI_RGB } }; DWORD *px;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0); if (!bm) return;
    float R = d / 2.0f;
    for (int y = 0; y < d; y++) for (int x = 0; x < d; x++) {
        float A = 0, Rc = 0, G = 0, B = 0;
        for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
            float fx = x + (sx + 0.5f) / 4 - R, fy = y + (sy + 0.5f) / 4 - R, r = fx * fx + fy * fy;
            if (r > R * R) continue;
            float t = (fy + R) / (2 * R), cr, cg, cb;
            if (state == 0) { cr = 205 - 40 * t; cg = 212 - 40 * t; cb = 222 - 40 * t; }
            else if (state == 3) { cr = 20 + 10 * t; cg = 70 + 20 * t; cb = 150 + 20 * t; }
            else if (state == 2) { cr = 110 - 80 * t; cg = 185 - 90 * t; cb = 250 - 60 * t; }
            else { cr = 85 - 65 * t; cg = 155 - 85 * t; cb = 230 - 70 * t; }
            if (t < 0.5f && state) { float g2 = (0.5f - t) * 0.9f; cr += (255 - cr) * g2; cg += (255 - cg) * g2; cb += (255 - cb) * g2; }   // glass highlight
            float rr = __builtin_sqrtf(r);
            if (rr > R - 1.3f) { cr = state ? 30 : 140; cg = state ? 60 : 150; cb = state ? 120 : 165; }                         // rim
            float ux = fx / R * dir, uy = fy / R;
            if (in_arrow(ux * 1.05f, uy * 1.05f)) { cr = cg = cb = 255; }
            A += 1; Rc += cr; G += cg; B += cb;
        }
        A /= 16; Rc /= 16; G /= 16; B /= 16;
        px[y * d + x] = ((DWORD)(A * 255) << 24) | ((DWORD)Rc << 16) | ((DWORD)G << 8) | (DWORD)B;
    }
    HDC m = CreateCompatibleDC(dc); HGDIOBJ o = SelectObject(m, bm);
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; AlphaBlend(dc, x0, y0, d, d, m, 0, 0, d, d, bf);
    SelectObject(m, o); DeleteDC(m); DeleteObject(bm);
}
static RECT btn_rect(int id, int W) {
    RECT r = { 0, 0, 0, 0 };
    switch (id) {
    case BTN_BACK: SetRect(&r, 8, 7, 34, 33); break;
    case BTN_FWD: SetRect(&r, 37, 7, 63, 33); break;
    case BTN_UP: SetRect(&r, 68, 9, 90, 31); break;
    case BTN_REFRESH: SetRect(&r, W - 34, 9, W - 12, 31); break;
    }
    return r;
}
static void paint_top(HDC dc, int W) {
    vgrad(dc, 0, 0, W, TOP_H, RGB(232, 241, 251), RGB(203, 220, 240));
    fill(dc, 0, TOP_H - 1, W, 1, RGB(160, 182, 210));
    int canB = g_hpos > 0, canF = g_hpos + 1 < g_nhist;
    nav_button(dc, 8, 7, 26, 1, !canB ? 0 : g_down == BTN_BACK ? 3 : g_hot == BTN_BACK ? 2 : 1);
    nav_button(dc, 37, 7, 26, -1, !canF ? 0 : g_down == BTN_FWD ? 3 : g_hot == BTN_FWD ? 2 : 1);
    // up arrow (flat, highlights on hover)
    RECT u = btn_rect(BTN_UP, W);
    if (g_hot == BTN_UP) { HBRUSH b = CreateSolidBrush(RGB(229, 243, 255)); HPEN p = CreatePen(PS_SOLID, 1, RGB(140, 180, 225));
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p); RoundRect(dc, u.left, u.top, u.right, u.bottom, 5, 5); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p); }
    { COLORREF c = (g_cur && !ILIsEmpty(g_cur)) ? RGB(60, 80, 110) : RGB(170, 175, 185); int cx = (u.left + u.right) / 2, cy = (u.top + u.bottom) / 2;
      HPEN p = CreatePen(PS_SOLID, 2, c); HGDIOBJ op = SelectObject(dc, p);
      MoveToEx(dc, cx, cy + 6, NULL); LineTo(dc, cx, cy - 5); MoveToEx(dc, cx - 5, cy, NULL); LineTo(dc, cx, cy - 5); LineTo(dc, cx + 6, cy + 1);
      SelectObject(dc, op); DeleteObject(p); }
    // address box
    RECT a = { 96, 8, W - 8, 32 };
    fill(dc, a.left, a.top, a.right - a.left, a.bottom - a.top, RGB(255, 255, 255));
    HBRUSH fr = CreateSolidBrush(RGB(150, 170, 200)); FrameRect(dc, &a, fr); DeleteObject(fr);
    if (g_icoSmall) DrawIconEx(dc, a.left + 5, a.top + 4, g_icoSmall, 16, 16, 0, NULL, DI_NORMAL);
    // refresh glyph inside the right end of the box
    RECT rr = btn_rect(BTN_REFRESH, W);
    if (g_hot == BTN_REFRESH) fill(dc, rr.left, rr.top + 1, rr.right - rr.left, rr.bottom - rr.top - 2, RGB(229, 243, 255));
    { int cx = (rr.left + rr.right) / 2, cy = (rr.top + rr.bottom) / 2; HPEN p = CreatePen(PS_SOLID, 2, RGB(70, 110, 160)); HGDIOBJ op = SelectObject(dc, p);
      SelectObject(dc, GetStockObject(NULL_BRUSH)); Arc(dc, cx - 6, cy - 6, cx + 6, cy + 6, cx + 2, cy - 7, cx + 7, cy - 1);   // ~300 deg, gap at top right
      MoveToEx(dc, cx - 1, cy - 9, NULL); LineTo(dc, cx + 3, cy - 6); LineTo(dc, cx - 1, cy - 2);                             // arrow head
      SelectObject(dc, op); DeleteObject(p); }
}

static void layout(void) {
    RECT rc; GetClientRect(g_wnd, &rc);
    MoveWindow(g_addr, 96 + 26, 8 + 4, rc.right - 8 - 36 - (96 + 26), 17, TRUE);
    RECT b = { 0, TOP_H, rc.right, rc.bottom };
    if (g_peb) IExplorerBrowser_SetRect(g_peb, NULL, b);
    RECT t = { 0, 0, rc.right, TOP_H }; InvalidateRect(g_wnd, &t, FALSE);
}
static int hit(int x, int y, int W) {
    POINT p = { x, y };
    for (int id = BTN_BACK; id <= BTN_REFRESH; id++) { RECT r = btn_rect(id, W); if (PtInRect(&r, p)) return id; }
    return 0;
}
static void new_window(void) {
    wchar_t exe[MAX_PATH], cmd[1200]; GetModuleFileNameW(NULL, exe, MAX_PATH);
    wsprintfW(cmd, L"\"%s\" \"%s\"", exe, g_addrText);
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}

static WNDPROC g_editProc;
static LRESULT CALLBACK edit_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) { addr_go(); return 0; }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { SetWindowTextW(h, g_addrText); focus_view(); return 0; }
    if (m == WM_CHAR && (w == '\r' || w == 27)) return 0;
    if (m == WM_SETFOCUS) { LRESULT r = CallWindowProcW(g_editProc, h, m, w, l); PostMessageW(h, EM_SETSEL, 0, -1); return r; }
    return CallWindowProcW(g_editProc, h, m, w, l);
}

static LRESULT CALLBACK wndproc(HWND hw, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: {
        g_wnd = hw;
        g_addr = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, hw, NULL, NULL, NULL);
        SendMessageW(g_addr, WM_SETFONT, (WPARAM)g_font, 0);
        g_editProc = (WNDPROC)SetWindowLongPtrW(g_addr, GWLP_WNDPROC, (LONG_PTR)edit_proc);
        if (FAILED(CoCreateInstance(&CLSID_ExplorerBrowser, NULL, CLSCTX_INPROC_SERVER, &IID_IExplorerBrowser, (void**)&g_peb))) {
            MessageBoxW(hw, L"The Explorer browser component (ExplorerFrame.dll) could not be created.", L"Windows Explorer", MB_ICONERROR); return -1;
        }
        IUnknown_SetSite((IUnknown*)g_peb, (IUnknown*)&g_site);
        IExplorerBrowser_SetOptions(g_peb, EBO_SHOWFRAMES | EBO_NOBORDER);
        IExplorerBrowser_SetPropertyBag(g_peb, L"w5explorer");
        RECT rc; GetClientRect(hw, &rc); rc.top = TOP_H;
        FOLDERSETTINGS fs = { FVM_DETAILS, FWF_NOWEBVIEW | FWF_NOHEADERINALLVIEWS };
        HRESULT hri = IExplorerBrowser_Initialize(g_peb, hw, &rc, &fs);
        if (FAILED(hri)) { hrbox(L"The Explorer browser component could not be initialized.", hri); return -1; }
        IExplorerBrowser_Advise(g_peb, &g_events, &g_cookie);
        return 0;
    }
    case WM_APP + 7:
        if (g_startpidl) { browse(g_startpidl, SBSP_ABSOLUTE); if (!FAILED(g_navhr)) { ILFree(g_startpidl); g_startpidl = NULL; } }
        focus_view(); return 0;
    case WM_SIZE: layout(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize.x = 360; ((MINMAXINFO*)l)->ptMinTrackSize.y = 240; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps); RECT rc; GetClientRect(hw, &rc);
        HDC mem = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, rc.right, TOP_H); HGDIOBJ ob = SelectObject(mem, bm);
        paint_top(mem, rc.right); BitBlt(dc, 0, 0, rc.right, TOP_H, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bm); DeleteDC(mem); EndPaint(hw, &ps); return 0;
    }
    case WM_CTLCOLOREDIT: SetBkColor((HDC)w, RGB(255, 255, 255)); return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_MOUSEMOVE: {
        RECT rc; GetClientRect(hw, &rc); int h = hit((short)LOWORD(l), (short)HIWORD(l), rc.right);
        if (h != g_hot) { g_hot = h; RECT t = { 0, 0, rc.right, TOP_H }; InvalidateRect(hw, &t, FALSE); }
        TRACKMOUSEEVENT tm = { sizeof tm, TME_LEAVE, hw, 0 }; TrackMouseEvent(&tm); return 0;
    }
    case WM_MOUSELEAVE: g_hot = 0; InvalidateRect(hw, NULL, FALSE); return 0;
    case WM_LBUTTONDOWN: { RECT rc; GetClientRect(hw, &rc); g_down = hit((short)LOWORD(l), (short)HIWORD(l), rc.right); if (g_down) { SetCapture(hw); InvalidateRect(hw, NULL, FALSE); } return 0; }
    case WM_LBUTTONUP: {
        RECT rc; GetClientRect(hw, &rc); int h = hit((short)LOWORD(l), (short)HIWORD(l), rc.right), d = g_down;
        g_down = 0; ReleaseCapture(); InvalidateRect(hw, NULL, FALSE);
        if (h && h == d) {
            if (h == BTN_BACK) go_hist(-1); else if (h == BTN_FWD) go_hist(1); else if (h == BTN_UP) go_up(); else refresh();
        }
        return 0;
    }
    case WM_XBUTTONUP: go_hist(HIWORD(w) == XBUTTON1 ? -1 : 1); return TRUE;
    case WM_TIMER: if (w == 2) do_select();
        else if (w == 7) { KillTimer(hw, 7);
            if (FAILED(g_navhr) && g_startpidl && !g_retried) { g_retried = 1; g_navhr = S_OK; browse(g_startpidl, SBSP_ABSOLUTE); }
            else if (FAILED(g_navhr)) hrbox(L"Windows Explorer could not open this location.", g_navhr); }
        return 0;
    case WM_DESTROY:
        if (g_peb) { IExplorerBrowser_Unadvise(g_peb, g_cookie); IUnknown_SetSite((IUnknown*)g_peb, NULL); IExplorerBrowser_Destroy(g_peb); IExplorerBrowser_Release(g_peb); g_peb = NULL; }
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hw, m, w, l);
}

/* explorer.exe command lines: [path] | /e,path | /select,path | /root,path | /n | /idlist,:handle:pid,... | shell:... | ::{clsid} */
static PIDLIST_ABSOLUTE parse_cmdline(void) {
    const wchar_t *c = GetCommandLineW();
    if (*c == '"') { c++; while (*c && *c != '"') c++; if (*c) c++; } else while (*c && *c != ' ') c++;
    wchar_t tok[32][1024]; int nt = 0;
    while (*c && nt < 32) {
        while (*c == ' ' || *c == ',' || *c == '\t') c++;
        if (!*c) break;
        int n = 0;
        if (*c == '"') { c++; while (*c && *c != '"' && n < 1023) tok[nt][n++] = *c++; if (*c) c++; }
        else while (*c && *c != ',' && n < 1023) tok[nt][n++] = *c++;
        while (n && tok[nt][n - 1] == ' ') n--;
        tok[nt][n] = 0; if (n) nt++;
    }
    PIDLIST_ABSOLUTE p = NULL;
    for (int i = 0; i < nt; i++) {
        wchar_t *t = tok[i];
        if (!lstrcmpiW(t, L"-Embedding") || !StrCmpNIW(t, L"/factory", 8)) ExitProcess(0);   // COM activation of the old shell: not us
        if (!lstrcmpiW(t, L"/select") && i + 1 < nt) {
            PIDLIST_ABSOLUTE s = parse(tok[++i]);
            if (s) { if (p) ILFree(p); p = ILClone(s); ILRemoveLastID(p); g_select = s; }
        } else if (!lstrcmpiW(t, L"/idlist") && i + 1 < nt) {
            DWORD h = 0, pid = 0; wchar_t *q = tok[++i];
            if (*q == ':') { h = StrToIntW(q + 1); q = StrChrW(q + 1, ':'); if (q) pid = StrToIntW(q + 1); }
            // SHLockShared/SHUnlockShared are exported by ordinal only (shlwapi #8/#9)
            HMODULE sw = GetModuleHandleW(L"shlwapi.dll"); if (!sw) sw = LoadLibraryW(L"shlwapi.dll");
            void *(WINAPI *lock)(HANDLE, DWORD) = (void*)GetProcAddress(sw, (LPCSTR)8);
            BOOL (WINAPI *unlock)(void*) = (void*)GetProcAddress(sw, (LPCSTR)9);
            void *mem = (h && lock) ? lock((HANDLE)(ULONG_PTR)h, pid) : NULL;
            if (mem) { if (p) ILFree(p); p = ILClone((PCIDLIST_ABSOLUTE)mem); if (unlock) unlock(mem); }
        } else if (!lstrcmpiW(t, L"/root") && i + 1 < nt) {
            PIDLIST_ABSOLUTE r = parse(tok[++i]); if (r) { if (p) ILFree(p); p = r; }
        } else if (t[0] == '/' && t[1]) {
            /* /e /n /separate /seperate: nothing to do */
        } else {
            PIDLIST_ABSOLUTE r = parse(t);
            if (r && !is_folder(r)) {                  // explorer.exe somefile.txt opens it, like the real one
                SHELLEXECUTEINFOW se = { sizeof se, SEE_MASK_IDLIST }; se.lpIDList = r; se.nShow = SW_SHOWNORMAL; ShellExecuteExW(&se);
                ILFree(r); ExitProcess(0);
            }
            if (r) { if (p) ILFree(p); p = r; }
        }
    }
    if (!p) SHGetKnownFolderIDList(&FOLDERID_ComputerFolder, 0, NULL, &p);
    return p;
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE prev, PWSTR cmdline, int show) {
    (void)prev; (void)cmdline;
    OleInitialize(NULL);
    INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_STANDARD_CLASSES }; InitCommonControlsEx(&ic);
    PIDLIST_ABSOLUTE start = parse_cmdline();
    g_font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    WNDCLASSW wc = { 0 }; wc.lpfnWndProc = wndproc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.lpszClassName = L"W5Explorer"; RegisterClassW(&wc);
    // cascade new windows a little so they don't stack exactly
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int w = 900, h = 580; if (w > wa.right - wa.left - 40) w = wa.right - wa.left - 40; if (h > wa.bottom - wa.top - 40) h = wa.bottom - wa.top - 40;
    int off = 0; for (HWND o = NULL; (o = FindWindowExW(NULL, o, L"W5Explorer", NULL)) && off < 26 * 6; ) off += 26;   // cascade like the real one
    HWND hw = CreateWindowExW(0, L"W5Explorer", L"Windows Explorer", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                              wa.left + (wa.right - wa.left - w) / 2 - 60 + off, wa.top + (wa.bottom - wa.top - h) / 2 - 40 + off, w, h, NULL, NULL, hi, NULL);
    if (!hw) return 1;
    ShowWindow(hw, show ? show : SW_SHOWNORMAL); UpdateWindow(hw);
    /* navigate from inside the message loop, after the frame is visible: navigating a hidden,
       not-yet-pumping frame raced with ExplorerBrowser's async view creation (E_FAIL, blank view) */
    g_startpidl = start;
    PostMessageW(hw, WM_APP + 7, 0, 0);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) {
            int ctrl = GetKeyState(VK_CONTROL) & 0x8000, alt = msg.message == WM_SYSKEYDOWN || (GetKeyState(VK_MENU) & 0x8000);
            HWND f = GetFocus(); wchar_t cls[16] = L""; if (f) GetClassNameW(f, cls, 16);
            int inEdit = !lstrcmpiW(cls, L"Edit");
            UINT k = (UINT)msg.wParam;
            if (alt && k == VK_LEFT) { go_hist(-1); continue; }
            if (alt && k == VK_RIGHT) { go_hist(1); continue; }
            if (alt && k == VK_UP) { go_up(); continue; }
            if (k == VK_BACK && !inEdit) { go_hist(-1); continue; }
            if (k == VK_F4 || (alt && k == 'D') || (ctrl && k == 'L')) { SetFocus(g_addr); continue; }
            if (k == VK_F5) { refresh(); continue; }
            if (ctrl && k == 'N') { new_window(); continue; }
            if (ctrl && k == 'W') { DestroyWindow(g_wnd); continue; }
            if (f != g_addr && g_peb) {               // let DefView / the nav pane have Del, F2, Ctrl+C/V, etc.
                IInputObject *io = NULL;
                if (SUCCEEDED(IExplorerBrowser_QueryInterface(g_peb, &IID_IInputObject, (void**)&io))) {
                    HRESULT r = IInputObject_TranslateAcceleratorIO(io, &msg); IInputObject_Release(io);
                    if (r == S_OK) continue;
                }
            }
        }
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    OleUninitialize();
    return 0;
}
