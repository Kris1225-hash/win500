// w5shell - a tiny Win32 shell for the win500 project (Windows 11 in 500MB)
// Windows 7 flavoured: glass superbar with orb, icon-only task buttons, show-desktop strip,
// and a Win7-style two-column start menu rendered as a per-pixel-alpha layered window.
// explorer.exe stays as the file manager.
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <dwmapi.h>
/* W5_FOLDERID: local copies so we don't drag in libuuid's GUID table */
static const GUID W5_Documents = {0xFDD39AD0,0x238F,0x46AF,{0xAD,0xB4,0x6C,0x85,0x48,0x03,0x69,0xC7}};
static const GUID W5_Pictures  = {0x33E28130,0x4E1E,0x4676,{0x83,0x5A,0x98,0x39,0x5C,0x3B,0xC3,0xBB}};
static const GUID W5_Music     = {0x4BD8D571,0x6D19,0x48D3,{0xBE,0x97,0x42,0x22,0x20,0x08,0x0E,0x43}};
static const GUID W5_Downloads = {0x374DE290,0x123F,0x4565,{0x91,0x64,0x39,0xC4,0x92,0x5E,0x46,0x7B}};
static const GUID W5_Profile   = {0x5E6C858F,0x0E22,0x4760,{0x9A,0xFE,0xEA,0x33,0x17,0xB6,0x71,0x73}};

#define TB_H      40
#define ORB_W     54
#define TASK_W    62
#define CLOCK_W   78
#define SHOWDESK_W 14
#define MAXTASKS  64
#define WM_W5START (WM_APP+1)
#define WM_W5MINALL (WM_APP+2)

enum { ID_EXPLORER=100, ID_CMD, ID_TASKMGR, ID_CONTROL, ID_NOTEPAD, ID_REGEDIT, ID_RUN,
       ID_LOCK, ID_LOGOFF, ID_RESTART, ID_SHUTDOWN, ID_ABOUT, ID_DESKREFRESH, ID_DESKCPL,
       ID_DOCS, ID_PICS, ID_MUSIC, ID_COMPUTER, ID_PRINTERS, ID_USER, ID_DOWNLOADS };

static HINSTANCE g_hi;
static HWND g_desk, g_bar, g_menu, g_orb;
static BOOL g_orbHot;
#define ORB_SZ 52
static UINT g_shellmsg;
static HFONT g_font, g_fontBig, g_fontSmall;
static HWND g_tasks[MAXTASKS]; static int g_ntasks;
static RECT g_taskrc[MAXTASKS];
static HHOOK g_kbhook;
static BOOL g_winDown, g_winCombo;
static HWND g_prevFg;
static int g_scrW, g_scrH;
static int g_barHot = -2;          // -1 orb, -3 showdesk, >=0 task

typedef void (WINAPI *RunFileDlg_t)(HWND, HICON, LPCWSTR, LPCWSTR, LPCWSTR, UINT);

/* ---------------------------------------------------------------- actions */
// the keyboard hook swallows the Win key, so we're not "the last input receiver" and Windows
// refuses SetForegroundWindow; borrow the foreground thread's input state to get around it
static void force_foreground(HWND h) {
    HWND fg = GetForegroundWindow(); if (fg == h) return;
    DWORD ft = fg ? GetWindowThreadProcessId(fg, NULL) : 0, me = GetCurrentThreadId();
    if (ft && ft != me) AttachThreadInput(me, ft, TRUE);
    SetForegroundWindow(h); BringWindowToTop(h); SetFocus(h);
    if (ft && ft != me) AttachThreadInput(me, ft, FALSE);
}
static void launch(const wchar_t *file, const wchar_t *args) {
    if (GetForegroundWindow() != g_menu) force_foreground(g_bar);
    AllowSetForegroundWindow(ASFW_ANY);   // let the new app take the foreground
    ShellExecuteW(NULL, L"open", file, args, NULL, SW_SHOWNORMAL);
}
static void open_known(REFKNOWNFOLDERID id) {
    PWSTR p = NULL;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, NULL, &p))) { launch(L"explorer.exe", p); CoTaskMemFree(p); }
}
static void enable_shutdown_priv(void) {
    HANDLE tok; TOKEN_PRIVILEGES tp;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES|TOKEN_QUERY, &tok)) return;
    LookupPrivilegeValueW(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid);
    tp.PrivilegeCount = 1; tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL); CloseHandle(tok);
}
static void run_dialog(void) {
    RunFileDlg_t rfd = (RunFileDlg_t)GetProcAddress(GetModuleHandleW(L"shell32.dll"), MAKEINTRESOURCEA(61));
    force_foreground(g_bar);
    if (rfd) rfd(g_bar, NULL, NULL, NULL, NULL, 0);
}
static void do_cmd(int id) {
    switch (id) {
    case ID_EXPLORER: launch(L"explorer.exe", NULL); break;
    case ID_CMD:      launch(L"cmd.exe", NULL); break;
    case ID_TASKMGR:  launch(L"taskmgr.exe", NULL); break;
    case ID_CONTROL:  launch(L"control.exe", NULL); break;
    case ID_NOTEPAD:  launch(L"notepad.exe", NULL); break;
    case ID_REGEDIT:  launch(L"regedit.exe", NULL); break;
    case ID_RUN:      run_dialog(); break;
    case ID_LOCK:     LockWorkStation(); break;
    case ID_LOGOFF:   ExitWindowsEx(EWX_LOGOFF, 0); break;
    case ID_RESTART:  enable_shutdown_priv(); ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_FLAG_PLANNED); break;
    case ID_SHUTDOWN: enable_shutdown_priv(); ExitWindowsEx(EWX_POWEROFF|EWX_SHUTDOWN, SHTDN_REASON_FLAG_PLANNED); break;
    case ID_DOCS:     open_known(&W5_Documents); break;
    case ID_PICS:     open_known(&W5_Pictures); break;
    case ID_MUSIC:    open_known(&W5_Music); break;
    case ID_DOWNLOADS:open_known(&W5_Downloads); break;
    case ID_USER:     open_known(&W5_Profile); break;
    case ID_COMPUTER: launch(L"explorer.exe", L"shell:MyComputerFolder"); break;
    case ID_PRINTERS: launch(L"control.exe", L"printers"); break;
    case ID_ABOUT:
        MessageBoxW(g_bar, L"w5shell\n\nA tiny stand-in for the Windows shell, built so Windows 11\n"
                    L"fits in 500MB. Windows 7 start menu, recreated in plain GDI.\n"
                    L"Explorer is still here as the file manager.", L"About w5shell", MB_OK|MB_ICONINFORMATION); break;
    case ID_DESKREFRESH: InvalidateRect(g_desk, NULL, TRUE); break;
    case ID_DESKCPL:  launch(L"control.exe", L"desk.cpl"); break;
    }
}

/* ---------------------------------------------------------------- tiny ARGB canvas */
typedef struct { int w, h; DWORD *px; BYTE *a; HDC dc; HBITMAP bm; HGDIOBJ old; } Canvas;
static void cv_init(Canvas *c, int w, int h) {
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB}};
    HDC sdc = GetDC(NULL); c->dc = CreateCompatibleDC(sdc); ReleaseDC(NULL, sdc);
    c->bm = CreateDIBSection(c->dc, &bi, DIB_RGB_COLORS, (void**)&c->px, NULL, 0);
    c->old = SelectObject(c->dc, c->bm); c->w = w; c->h = h;
    c->a = (BYTE*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, w*h);
    memset(c->px, 0, w*h*4);
}
static void cv_free(Canvas *c) { SelectObject(c->dc, c->old); DeleteObject(c->bm); DeleteDC(c->dc); HeapFree(GetProcessHeap(), 0, c->a); }
static inline DWORD rgb(int r, int g, int b) { return (r<<16)|(g<<8)|b; }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int in_rr(int x, int y, int x0, int y0, int x1, int y1, int r) {
    if (x < x0 || y < y0 || x >= x1 || y >= y1) return 0;
    int cx = x < x0 + r ? x0 + r : x >= x1 - r ? x1 - r - 1 : x;
    int cy = y < y0 + r ? y0 + r : y >= y1 - r ? y1 - r - 1 : y;
    int dx = x - cx, dy = y - cy;
    return dx*dx + dy*dy <= r*r;
}
static void blend_px(Canvas *c, int x, int y, int R, int G, int B, int alpha) {
    if (x < 0 || y < 0 || x >= c->w || y >= c->h) return;
    int i = y*c->w + x; DWORD d = c->px[i]; int da = c->a[i];
    int oa = alpha + da*(255-alpha)/255; if (!oa) return;
    int nr = (R*alpha + ((d>>16)&255)*da*(255-alpha)/255)/oa;
    int ng = (G*alpha + ((d>>8)&255)*da*(255-alpha)/255)/oa;
    int nb = (B*alpha + (d&255)*da*(255-alpha)/255)/oa;
    c->px[i] = rgb(clampi(nr,0,255), clampi(ng,0,255), clampi(nb,0,255)); c->a[i] = (BYTE)oa;
}
// vertical gradient (c0 top -> c1 bottom) inside a rounded rect, composited "over" with alpha
static void cv_grad_rr(Canvas *c, int x0, int y0, int x1, int y1, int r, DWORD c0, DWORD c1, int alpha) {
    for (int y = clampi(y0,0,c->h); y < clampi(y1,0,c->h); y++) {
        int t = (y1 - y0 > 1) ? (y - y0) * 255 / (y1 - y0 - 1) : 0;
        int R = (((c0>>16)&255)*(255-t) + ((c1>>16)&255)*t)/255;
        int G = (((c0>>8)&255)*(255-t) + ((c1>>8)&255)*t)/255;
        int B = ((c0&255)*(255-t) + (c1&255)*t)/255;
        for (int x = clampi(x0,0,c->w); x < clampi(x1,0,c->w); x++)
            if (in_rr(x, y, x0, y0, x1, y1, r)) blend_px(c, x, y, R, G, B, alpha);
    }
}
static void cv_fill_rr(Canvas *c, int x0, int y0, int x1, int y1, int r, DWORD col, int alpha) {
    cv_grad_rr(c, x0, y0, x1, y1, r, col, col, alpha);
}
static void cv_outline_rr(Canvas *c, int x0, int y0, int x1, int y1, int r, DWORD col, int alpha) {
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++)
        if (in_rr(x,y,x0,y0,x1,y1,r) && !in_rr(x,y,x0+1,y0+1,x1-1,y1-1,r>0?r-1:0))
            blend_px(c, x, y, (col>>16)&255, (col>>8)&255, col&255, alpha);
}
// GDI text; GDI clears the alpha byte of the DIB, but our alpha lives in c->a, raised to minA under the text box
static void cv_text(Canvas *c, const wchar_t *s, RECT *r, HFONT f, COLORREF col, UINT fmt, int minA) {
    SelectObject(c->dc, f); SetBkMode(c->dc, TRANSPARENT); SetTextColor(c->dc, col);
    DrawTextW(c->dc, s, -1, r, fmt|DT_NOPREFIX);
    if (minA) for (int y = clampi(r->top,0,c->h); y < clampi(r->bottom,0,c->h); y++)
        for (int x = clampi(r->left,0,c->w); x < clampi(r->right,0,c->w); x++) {
            int i = y*c->w + x; if (c->a[i] < minA) c->a[i] = (BYTE)minA;
        }
}
static void cv_icon(Canvas *c, HICON ic, int x, int y, int sz) {
    if (!ic) return;
    Canvas t; cv_init(&t, sz, sz);
    DrawIconEx(t.dc, 0, 0, ic, sz, sz, 0, NULL, DI_NORMAL);
    for (int yy = 0; yy < sz; yy++) for (int xx = 0; xx < sz; xx++) {
        DWORD s = t.px[yy*sz+xx]; int sa = s >> 24; if (!sa) continue;
        // DrawIconEx leaves premultiplied pixels: un-premultiply then blend
        int r = ((s>>16)&255)*255/sa, g = ((s>>8)&255)*255/sa, b = (s&255)*255/sa;
        blend_px(c, x+xx, y+yy, clampi(r,0,255), clampi(g,0,255), clampi(b,0,255), sa);
    }
    cv_free(&t);
}
// the diagonal light streaks of Aero glass
static void cv_streaks(Canvas *c, int x0, int y0, int x1, int y1, int r) {
    static const int band[][3] = { {60, 34, 26}, {150, 18, 14}, {230, 46, 20}, {330, 24, 12} }; // pos, width, alpha
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        if (!in_rr(x, y, x0, y0, x1, y1, r)) continue;
        int d = x - (y - y0) * 2 / 3;
        for (unsigned b = 0; b < sizeof band / sizeof band[0]; b++) {
            int dist = d - band[b][0]; if (dist < 0) dist = -dist;
            if (dist < band[b][1]) blend_px(c, x, y, 255, 255, 255, band[b][2] * (band[b][1] - dist) / band[b][1]);
        }
    }
}
static void cv_present(Canvas *c, HWND hw, int x, int y) {
    for (int i = 0; i < c->w*c->h; i++) {
        DWORD d = c->px[i]; int a = c->a[i];
        c->px[i] = ((DWORD)a<<24) | ((((d>>16)&255)*a/255)<<16) | ((((d>>8)&255)*a/255)<<8) | ((d&255)*a/255);
    }
    POINT dst = {x, y}, src = {0, 0}; SIZE sz = {c->w, c->h};
    BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(hw, NULL, &dst, &sz, c->dc, &src, 0, &bf, ULW_ALPHA);
}

/* ---------------------------------------------------------------- Win7 start menu */
#define SM_W 400
#define SM_H 540
#define SM_TOP 18          /* transparent margin so the user picture can stick out */
#define SM_LEFT_W 252
#define SM_ITEM_H 40

typedef struct { const wchar_t *name; const wchar_t *file; int cmd; HICON icon; BOOL present; } SmItem;
static SmItem g_items[] = {
    { L"Command Prompt",   L"cmd.exe",      ID_CMD },
    { L"Windows Explorer", L"explorer.exe", ID_EXPLORER },
    { L"Notepad",          L"notepad.exe",  ID_NOTEPAD },
    { L"Task Manager",     L"taskmgr.exe",  ID_TASKMGR },
    { L"Registry Editor",  L"regedit.exe",  ID_REGEDIT },
    { L"Control Panel",    L"control.exe",  ID_CONTROL },
};
#define NITEMS (int)(sizeof g_items / sizeof g_items[0])
typedef struct { const wchar_t *name; int cmd; } SmLink;
static wchar_t g_username[64];
static SmLink g_links[] = {
    { NULL, ID_USER }, { L"Documents", ID_DOCS }, { L"Pictures", ID_PICS }, { L"Music", ID_MUSIC },
    { L"Downloads", ID_DOWNLOADS }, { L"Computer", ID_COMPUTER }, { L"Control Panel", ID_CONTROL },
    { L"Devices and Printers", ID_PRINTERS }, { L"Run...", ID_RUN },
};
#define NLINKS (int)(sizeof g_links / sizeof g_links[0])
static int g_smHot = -1;            // 0.. items, 100+ links, 200 all programs, 300 shut down, 301 arrow
static wchar_t g_search[64]; static int g_searchLen;
static BOOL g_allProgs;
static int g_visible[NITEMS]; static int g_nvisible;

static void sm_filter(void) {
    g_nvisible = 0;
    for (int i = 0; i < NITEMS; i++) {
        if (!g_items[i].present) continue;
        if (g_searchLen) {
            wchar_t a[64], b[64]; lstrcpynW(a, g_items[i].name, 64); lstrcpynW(b, g_search, 64);
            CharLowerW(a); CharLowerW(b);
            if (!wcsstr(a, b)) continue;
        }
        g_visible[g_nvisible++] = i;
    }
}
static RECT sm_item_rc(int v) { RECT r = {12, SM_TOP + 12 + v*SM_ITEM_H, SM_LEFT_W - 4, SM_TOP + 12 + (v+1)*SM_ITEM_H - 2}; return r; }
static RECT sm_link_rc(int i) { int y0 = SM_TOP + 70 + i*31; RECT r = {SM_LEFT_W + 8, y0, SM_W - 10, y0 + 28}; return r; }
static RECT sm_allprog_rc(void) { RECT r = {12, SM_H - 82, SM_LEFT_W - 4, SM_H - 58}; return r; }
static RECT sm_search_rc(void) { RECT r = {14, SM_H - 40, SM_LEFT_W - 6, SM_H - 14}; return r; }
static RECT sm_shut_rc(void) { RECT r = {SM_LEFT_W + 14, SM_H - 42, SM_W - 40, SM_H - 14}; return r; }
static RECT sm_arrow_rc(void) { RECT r = {SM_W - 40, SM_H - 42, SM_W - 14, SM_H - 14}; return r; }

static void hilite(Canvas *c, RECT r) {   // the Win7 light-blue selection
    cv_grad_rr(c, r.left, r.top, r.right, r.bottom, 3, rgb(236,245,253), rgb(207,228,250), 255);
    cv_outline_rr(c, r.left, r.top, r.right, r.bottom, 3, rgb(125,162,206), 255);
}
static void sm_render(void) {
    Canvas c; cv_init(&c, SM_W, SM_H);
    // glass frame
    cv_grad_rr(&c, 0, SM_TOP, SM_W, SM_H, 7, rgb(78,118,160), rgb(26,52,88), 222);
    cv_grad_rr(&c, 1, SM_TOP+1, SM_W-1, SM_TOP+70, 6, rgb(255,255,255), rgb(170,200,230), 40);
    cv_streaks(&c, 0, SM_TOP, SM_W, SM_H, 7);
    cv_outline_rr(&c, 0, SM_TOP, SM_W, SM_H, 7, rgb(10,20,35), 235);
    cv_outline_rr(&c, 1, SM_TOP+1, SM_W-1, SM_H-1, 6, rgb(170,200,230), 90);
    // left white program pane
    cv_fill_rr(&c, 8, SM_TOP+8, SM_LEFT_W, SM_H-50, 4, rgb(255,255,255), 255);
    cv_outline_rr(&c, 8, SM_TOP+8, SM_LEFT_W, SM_H-50, 4, rgb(110,130,160), 255);
    for (int v = 0; v < g_nvisible; v++) {
        SmItem *it = &g_items[g_visible[v]]; RECT r = sm_item_rc(v);
        if (g_smHot == v || (g_searchLen && v == 0 && g_smHot < 0)) hilite(&c, r);
        cv_icon(&c, it->icon, r.left + 6, r.top + (r.bottom - r.top - 32)/2, 32);
        RECT tr = {r.left + 46, r.top, r.right - 4, r.bottom};
        cv_text(&c, it->name, &tr, g_font, RGB(20,20,20), DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS, 0);
    }
    if (!g_nvisible) {
        RECT tr = {22, SM_TOP + 22, SM_LEFT_W - 10, SM_TOP + 70};
        cv_text(&c, g_searchLen ? L"No programs match.\nPress Enter to run it as a command." : L"", &tr, g_font, RGB(110,110,110), DT_WORDBREAK, 0);
    }
    if (g_allProgs) {
        RECT tr = {22, SM_TOP + 20 + g_nvisible*SM_ITEM_H, SM_LEFT_W - 10, SM_TOP + 140 + g_nvisible*SM_ITEM_H};
        cv_text(&c, L"That's all of them.\nWindows 11 in 500MB doesn't have room for more :)", &tr, g_font, RGB(110,110,110), DT_WORDBREAK, 0);
    }
    { RECT ap = sm_allprog_rc();
      cv_fill_rr(&c, ap.left + 4, ap.top - 6, ap.right - 4, ap.top - 5, 0, rgb(214,219,226), 255);
      if (g_smHot == 200) hilite(&c, ap);
      RECT tr = {ap.left + 30, ap.top, ap.right, ap.bottom};
      cv_text(&c, g_allProgs ? L"Back" : L"All Programs", &tr, g_font, RGB(20,20,20), DT_SINGLELINE|DT_VCENTER, 0);
      for (int k = 0; k < 5; k++) for (int j = -k; j <= k; j++) {
          int X = g_allProgs ? ap.left + 12 + k : ap.left + 18 - k, Y = (ap.top + ap.bottom)/2 + j;
          blend_px(&c, X, Y, 70, 70, 70, 255);
      } }
    { RECT s = sm_search_rc();
      cv_fill_rr(&c, s.left, s.top, s.right, s.bottom, 3, rgb(255,255,255), 255);
      cv_outline_rr(&c, s.left, s.top, s.right, s.bottom, 3, rgb(110,130,160), 255);
      RECT tr = {s.left + 8, s.top, s.right - 26, s.bottom};
      if (g_searchLen) { wchar_t buf[80]; wsprintfW(buf, L"%s|", g_search);
          cv_text(&c, buf, &tr, g_font, RGB(0,0,0), DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS, 0); }
      else cv_text(&c, L"Search programs and files", &tr, g_font, RGB(130,130,130), DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS, 0);
      int mx = s.right - 16, my = (s.top + s.bottom)/2 - 2;
      for (int y = -6; y <= 6; y++) for (int x = -6; x <= 6; x++) { int d = x*x + y*y; if (d >= 14 && d <= 25) blend_px(&c, mx+x, my+y, 70,90,120, 255); }
      for (int k = 0; k < 5; k++) { blend_px(&c, mx+4+k, my+4+k, 70,90,120, 255); blend_px(&c, mx+5+k, my+4+k, 70,90,120, 255); } }
    // user picture frame poking out over the top edge (Win7 trademark)
    { int px0 = SM_LEFT_W + (SM_W - SM_LEFT_W)/2 - 30, py0 = 0;
      cv_grad_rr(&c, px0 - 4, py0, px0 + 64, py0 + 68, 7, rgb(252,253,255), rgb(190,206,226), 250);
      cv_outline_rr(&c, px0 - 4, py0, px0 + 64, py0 + 68, 7, rgb(60,80,110), 255);
      cv_grad_rr(&c, px0 + 2, py0 + 6, px0 + 58, py0 + 62, 3, rgb(255,190,90), rgb(214,86,38), 255);
      for (int y = 0; y < 56; y++) for (int x = 0; x < 56; x++) {
          int hx = x - 28, hy = y - 21, bx = x - 28, by = y - 58;
          if (hx*hx + hy*hy <= 110 || (bx*bx + by*by*2 <= 24*24*2 && y > 35))
              blend_px(&c, px0 + 2 + x, py0 + 6 + y, 255, 244, 228, 255);
      } }
    for (int i = 0; i < NLINKS; i++) {
        RECT r = sm_link_rc(i);
        if (i == 1 || i == 5 || i == 8) cv_fill_rr(&c, r.left + 4, r.top - 3, r.right - 4, r.top - 2, 0, rgb(130,160,195), 110);
        if (g_smHot == 100 + i) {
            cv_grad_rr(&c, r.left, r.top, r.right, r.bottom, 3, rgb(205,228,252), rgb(120,160,210), 120);
            cv_outline_rr(&c, r.left, r.top, r.right, r.bottom, 3, rgb(225,238,255), 180);
        }
        RECT tr = {r.left + 10, r.top, r.right - 4, r.bottom};
        cv_text(&c, g_links[i].name ? g_links[i].name : g_username, &tr, g_font, RGB(255,255,255), DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS, 0);
    }
    { RECT s = sm_shut_rc(), a = sm_arrow_rc();
      cv_grad_rr(&c, s.left, s.top, a.right, s.bottom, 3, rgb(100,132,172), rgb(34,60,96), 240);
      if (g_smHot == 300) cv_grad_rr(&c, s.left, s.top, s.right, s.bottom, 3, rgb(150,190,235), rgb(60,100,150), 240);
      if (g_smHot == 301) cv_grad_rr(&c, a.left, a.top, a.right, a.bottom, 3, rgb(150,190,235), rgb(60,100,150), 240);
      cv_outline_rr(&c, s.left, s.top, a.right, s.bottom, 3, rgb(12,26,46), 255);
      cv_fill_rr(&c, a.left, s.top + 3, a.left + 1, s.bottom - 3, 0, rgb(12,26,46), 210);
      RECT tr = s; cv_text(&c, L"Shut down", &tr, g_font, RGB(255,255,255), DT_SINGLELINE|DT_VCENTER|DT_CENTER, 0);
      for (int k = 0; k < 4; k++) for (int j = -k; j <= k; j++) blend_px(&c, a.left + 14 - k, (a.top + a.bottom)/2 + j, 255,255,255, 255); }
    RECT wr; GetWindowRect(g_menu, &wr);
    cv_present(&c, g_menu, wr.left, wr.top);
    cv_free(&c);
}
static int sm_hit(int x, int y) {
    POINT p = {x, y};
    for (int v = 0; v < g_nvisible; v++) { RECT r = sm_item_rc(v); if (PtInRect(&r, p)) return v; }
    for (int i = 0; i < NLINKS; i++) { RECT r = sm_link_rc(i); if (PtInRect(&r, p)) return 100 + i; }
    RECT r = sm_allprog_rc(); if (PtInRect(&r, p)) return 200;
    r = sm_shut_rc(); if (PtInRect(&r, p)) return 300;
    r = sm_arrow_rc(); if (PtInRect(&r, p)) return 301;
    return -1;
}
static void orb_render(void);
static void sm_hide_ex(BOOL restore) {
    if (IsWindowVisible(g_menu)) {
        BOOL hadFocus = GetForegroundWindow() == g_menu;
        ShowWindow(g_menu, SW_HIDE);
        // never leave the keyboard focus on a hidden window
        if (hadFocus) {
            if (restore && g_prevFg && IsWindow(g_prevFg) && IsWindowVisible(g_prevFg)) SetForegroundWindow(g_prevFg);
            else SetForegroundWindow(g_bar);
        }
    }
    InvalidateRect(g_bar, NULL, FALSE); if (g_orb) orb_render();
}
static void sm_hide(void) { sm_hide_ex(FALSE); }
static void sm_activate(int hit) {
    if (hit >= 0 && hit < g_nvisible) { sm_hide(); do_cmd(g_items[g_visible[hit]].cmd); }
    else if (hit >= 100 && hit < 100 + NLINKS) { sm_hide(); do_cmd(g_links[hit-100].cmd); }
    else if (hit == 200) { g_allProgs = !g_allProgs; sm_render(); }
    else if (hit == 300) { sm_hide(); do_cmd(ID_SHUTDOWN); }
    else if (hit == 301) {
        HMENU m = CreatePopupMenu();
        AppendMenuW(m, MF_STRING, ID_LOGOFF, L"Log off");
        AppendMenuW(m, MF_STRING, ID_LOCK, L"Lock");
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        AppendMenuW(m, MF_STRING, ID_RESTART, L"Restart");
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        AppendMenuW(m, MF_STRING, ID_ABOUT, L"About w5shell");
        RECT wr; GetWindowRect(g_menu, &wr); RECT a = sm_arrow_rc();
        int id = TrackPopupMenu(m, TPM_RETURNCMD|TPM_LEFTALIGN|TPM_TOPALIGN, wr.left + a.right, wr.top + a.top, 0, g_menu, NULL);
        DestroyMenu(m); if (id) { sm_hide(); do_cmd(id); }
    }
}
static LRESULT CALLBACK menu_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_MOUSEMOVE: {
        int h = sm_hit((short)LOWORD(lp), (short)HIWORD(lp));
        if (h != g_smHot) { g_smHot = h; sm_render(); }
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, hw, 0}; TrackMouseEvent(&t);
        return 0; }
    case WM_MOUSELEAVE: if (g_smHot != -1) { g_smHot = -1; sm_render(); } return 0;
    case WM_LBUTTONUP: sm_activate(sm_hit((short)LOWORD(lp), (short)HIWORD(lp))); return 0;
    case WM_ACTIVATE: if (LOWORD(wp) == WA_INACTIVE && IsWindowVisible(hw)) { ShowWindow(hw, SW_HIDE); InvalidateRect(g_bar, NULL, FALSE); orb_render(); } return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { sm_hide_ex(TRUE); return 0; }
        if (wp == VK_RETURN) {
            if (g_nvisible && (g_searchLen || (g_smHot >= 0 && g_smHot < g_nvisible)))
                sm_activate(g_smHot >= 0 && g_smHot < g_nvisible ? g_smHot : 0);
            else if (g_searchLen) { sm_hide(); launch(g_search, NULL); }
            return 0; }
        if (wp == VK_DOWN || wp == VK_UP) {
            int n = g_nvisible; if (!n) return 0;
            int h = (g_smHot >= 0 && g_smHot < n) ? g_smHot : -1;
            h = wp == VK_DOWN ? (h + 1) % n : (h <= 0 ? n - 1 : h - 1);
            g_smHot = h; sm_render(); return 0; }
        return 0;
    case WM_CHAR:
        if (wp == 8) { if (g_searchLen) g_search[--g_searchLen] = 0; }
        else if (wp >= 32 && g_searchLen < 60) { g_search[g_searchLen++] = (wchar_t)wp; g_search[g_searchLen] = 0; }
        else return 0;
        g_smHot = -1; sm_filter(); sm_render(); return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}
typedef struct { int AccentState, AccentFlags, GradientColor, AnimationId; } ACCENTPOLICY;
typedef struct { int Attrib; PVOID pData; SIZE_T cbData; } WINCOMPATTRDATA;
static void enable_blur(HWND h) {   // Win7-ish blur behind via the (undocumented) accent API
    typedef BOOL (WINAPI *SWCA_t)(HWND, WINCOMPATTRDATA*);
    SWCA_t swca = (SWCA_t)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute");
    if (!swca) return;
    ACCENTPOLICY ap = {3 /*ACCENT_ENABLE_BLURBEHIND*/, 0, 0, 0};
    WINCOMPATTRDATA d = {19 /*WCA_ACCENT_POLICY*/, &ap, sizeof ap};
    swca(h, &d);
}
static void show_start_menu(void) {
    if (IsWindowVisible(g_menu)) { sm_hide_ex(TRUE); return; }
    g_prevFg = GetForegroundWindow();
    g_searchLen = 0; g_search[0] = 0; g_smHot = -1; g_allProgs = FALSE; sm_filter();
    SetWindowPos(g_menu, HWND_TOPMOST, 0, g_scrH - TB_H - SM_H, SM_W, SM_H, SWP_NOACTIVATE);
    sm_render();
    ShowWindow(g_menu, SW_SHOW); force_foreground(g_menu);
    InvalidateRect(g_bar, NULL, FALSE); orb_render();
}

/* ---------------------------------------------------------------- taskbar */
static BOOL is_task(HWND h) {
    if (h == g_bar || h == g_desk || h == g_menu || !IsWindowVisible(h)) return FALSE;
    if (GetWindow(h, GW_OWNER)) return FALSE;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW)) return FALSE;
    if (GetWindowTextLengthW(h) == 0) return FALSE;
    int cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked) return FALSE;
    return TRUE;
}
static BOOL CALLBACK enum_cb(HWND h, LPARAM lp) { (void)lp; if (g_ntasks < MAXTASKS && is_task(h)) g_tasks[g_ntasks++] = h; return TRUE; }
static void refresh_tasks(void) {
    HWND old[MAXTASKS]; int nold = g_ntasks; memcpy(old, g_tasks, sizeof old);
    g_ntasks = 0; EnumWindows(enum_cb, 0);
    HWND neworder[MAXTASKS]; int n = 0;
    for (int i = 0; i < nold; i++) for (int j = 0; j < g_ntasks; j++) if (old[i] == g_tasks[j]) { neworder[n++] = old[i]; break; }
    for (int j = 0; j < g_ntasks; j++) { BOOL seen = FALSE; for (int i = 0; i < n; i++) if (neworder[i] == g_tasks[j]) seen = TRUE; if (!seen) neworder[n++] = g_tasks[j]; }
    memcpy(g_tasks, neworder, sizeof(HWND)*n); g_ntasks = n;
    InvalidateRect(g_bar, NULL, FALSE);
}
static HICON window_icon(HWND h) {
    DWORD_PTR ic = 0;
    SendMessageTimeoutW(h, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 50, &ic);
    if (!ic) SendMessageTimeoutW(h, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG, 50, &ic);
    if (!ic) SendMessageTimeoutW(h, WM_GETICON, ICON_SMALL, 0, SMTO_ABORTIFHUNG, 50, &ic);
    if (!ic) ic = (DWORD_PTR)GetClassLongPtrW(h, GCLP_HICON);
    if (!ic) ic = (DWORD_PTR)GetClassLongPtrW(h, GCLP_HICONSM);
    return (HICON)ic;
}
static void paint_bar(HWND hw) {
    PAINTSTRUCT ps; HDC wdc = BeginPaint(hw, &ps);
    RECT rc; GetClientRect(hw, &rc);
    Canvas c; cv_init(&c, rc.right, rc.bottom);
    // superbar glass
    cv_grad_rr(&c, 0, 0, rc.right, rc.bottom, 0, rgb(66,94,126), rgb(18,30,48), 255);
    cv_grad_rr(&c, 0, 0, rc.right, rc.bottom/2, 0, rgb(255,255,255), rgb(255,255,255), 22);
    cv_fill_rr(&c, 0, 0, rc.right, 1, 0, rgb(10,16,26), 255);
    cv_fill_rr(&c, 0, 1, rc.right, 2, 0, rgb(150,180,210), 120);
    // task buttons, icon only (Win7 superbar)
    HWND fg = GetForegroundWindow();
    int x0 = ORB_W + 6;
    for (int i = 0; i < g_ntasks; i++) {
        HWND h = g_tasks[i];
        RECT b = { x0 + i*TASK_W, 2, x0 + (i+1)*TASK_W - 2, TB_H - 2 };
        g_taskrc[i] = b;
        BOOL active = (h == fg) && !IsIconic(h), hot = (g_barHot == i);
        if (active || hot) {
            cv_grad_rr(&c, b.left, b.top, b.right, b.bottom, 3, rgb(160,200,240), rgb(60,100,150), active ? 150 : 95);
            cv_outline_rr(&c, b.left, b.top, b.right, b.bottom, 3, rgb(205,228,255), active ? 190 : 120);
        } else {
            cv_grad_rr(&c, b.left, b.top, b.right, b.bottom, 3, rgb(120,150,185), rgb(50,70,100), 60);
            cv_outline_rr(&c, b.left, b.top, b.right, b.bottom, 3, rgb(150,180,215), 70);
        }
        cv_icon(&c, window_icon(h), b.left + (b.right-b.left-24)/2, b.top + (b.bottom-b.top-24)/2, 24);
    }
    // clock
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t tm[32], dt[32];
    GetTimeFormatEx(NULL, TIME_NOSECONDS, &st, NULL, tm, 32);
    GetDateFormatEx(NULL, DATE_SHORTDATE, &st, NULL, dt, 32, NULL);
    RECT cr1 = { rc.right - SHOWDESK_W - CLOCK_W, 3, rc.right - SHOWDESK_W - 4, TB_H/2 + 1 };
    RECT cr2 = { rc.right - SHOWDESK_W - CLOCK_W, TB_H/2 - 1, rc.right - SHOWDESK_W - 4, TB_H - 3 };
    cv_text(&c, tm, &cr1, g_font, RGB(255,255,255), DT_SINGLELINE|DT_CENTER|DT_BOTTOM, 0);
    cv_text(&c, dt, &cr2, g_font, RGB(255,255,255), DT_SINGLELINE|DT_CENTER|DT_TOP, 0);
    // show desktop strip
    { int sx = rc.right - SHOWDESK_W;
      cv_grad_rr(&c, sx, 0, rc.right, rc.bottom, 0, rgb(130,160,195), rgb(40,60,90), g_barHot == -3 ? 170 : 70);
      cv_fill_rr(&c, sx, 2, sx + 1, rc.bottom - 2, 0, rgb(170,200,230), 120); }
    BitBlt(wdc, 0, 0, rc.right, rc.bottom, c.dc, 0, 0, SRCCOPY);
    cv_free(&c);
    EndPaint(hw, &ps);
}
static void minimize_all(void) {
    refresh_tasks();
    for (int i = 0; i < g_ntasks; i++) if (!IsIconic(g_tasks[i])) ShowWindowAsync(g_tasks[i], SW_MINIMIZE);
}
static void click_task(int i) {
    HWND h = g_tasks[i];
    if (IsIconic(h)) { ShowWindowAsync(h, SW_RESTORE); SetForegroundWindow(h); }
    else if (GetForegroundWindow() == h) ShowWindowAsync(h, SW_MINIMIZE);
    else { SwitchToThisWindow(h, TRUE); SetForegroundWindow(h); }
    InvalidateRect(g_bar, NULL, FALSE);
}
static int bar_hit(int x) {
    if (x < ORB_W) return -1;
    if (x >= g_scrW - SHOWDESK_W) return -3;
    for (int i = 0; i < g_ntasks; i++) if (x >= g_taskrc[i].left && x < g_taskrc[i].right) return i;
    return -2;
}
static LRESULT CALLBACK bar_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    if (m == g_shellmsg && g_shellmsg) {
        switch (wp & 0x7fff) {
        case HSHELL_WINDOWCREATED: case HSHELL_WINDOWDESTROYED: case HSHELL_REDRAW: refresh_tasks(); break;
        case HSHELL_WINDOWACTIVATED: InvalidateRect(hw, NULL, FALSE); break;
        }
        return 0;
    }
    switch (m) {
    case WM_PAINT: paint_bar(hw); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: refresh_tasks(); return 0;
    case WM_MOUSEMOVE: {
        int h = bar_hit((short)LOWORD(lp)); if (h != g_barHot) { g_barHot = h; InvalidateRect(hw, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, hw, 0}; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: g_barHot = -2; InvalidateRect(hw, NULL, FALSE); return 0;
    case WM_LBUTTONDOWN: if (bar_hit((short)LOWORD(lp)) == -1) show_start_menu(); return 0;
    case WM_LBUTTONUP: {
        int h = bar_hit((short)LOWORD(lp));
        if (h >= 0) click_task(h);
        else if (h == -3) minimize_all();
        else if (h == -2 && (short)LOWORD(lp) > g_scrW - SHOWDESK_W - CLOCK_W) launch(L"control.exe", L"timedate.cpl");
        return 0; }
    case WM_RBUTTONUP: {
        int h = bar_hit((short)LOWORD(lp));
        POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)}; ClientToScreen(hw, &pt);
        HMENU mm = CreatePopupMenu();
        if (h >= 0) AppendMenuW(mm, MF_STRING, 1, L"Close window");
        else { AppendMenuW(mm, MF_STRING, ID_TASKMGR, L"Start Task Manager");
               AppendMenuW(mm, MF_STRING, 0xD0, L"Show the desktop");
               AppendMenuW(mm, MF_SEPARATOR, 0, NULL);
               AppendMenuW(mm, MF_STRING, ID_ABOUT, L"About w5shell"); }
        SetForegroundWindow(hw);
        int id = TrackPopupMenu(mm, TPM_RETURNCMD|TPM_BOTTOMALIGN, pt.x, pt.y, 0, hw, NULL);
        DestroyMenu(mm);
        if (id == 1 && h >= 0) PostMessageW(g_tasks[h], WM_CLOSE, 0, 0);
        else if (id == 0xD0) minimize_all(); else if (id) do_cmd(id);
        return 0; }
    case WM_COMMAND: do_cmd(LOWORD(wp)); return 0;
    case WM_HOTKEY: if (wp == 1) launch(L"taskmgr.exe", NULL); return 0;
    case WM_W5START: show_start_menu(); return 0;
    case WM_W5MINALL: minimize_all(); return 0;
    case WM_DISPLAYCHANGE:
        g_scrW = GetSystemMetrics(SM_CXSCREEN); g_scrH = GetSystemMetrics(SM_CYSCREEN);
        SetWindowPos(hw, HWND_TOPMOST, 0, g_scrH - TB_H, g_scrW, TB_H, SWP_NOACTIVATE);
        SetWindowPos(g_desk, HWND_BOTTOM, 0, 0, g_scrW, g_scrH, SWP_NOACTIVATE);
        { RECT wa = {0, 0, g_scrW, g_scrH - TB_H}; SystemParametersInfoW(SPI_SETWORKAREA, 0, &wa, SPIF_SENDCHANGE); }
        return 0;
    case WM_CLOSE: return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}

/* ---------------------------------------------------------------- the orb (own layered window, pokes out above the bar like Win7) */
static void orb_render(void) {
    Canvas c; cv_init(&c, ORB_SZ, ORB_SZ);
    int cx = ORB_SZ/2, cy = ORB_SZ/2, R = 19; BOOL hot = g_orbHot || IsWindowVisible(g_menu);
    for (int y = -cy; y < cy; y++) for (int x = -cx; x < cx; x++) {   // soft outer glow
        int d2 = x*x + y*y; if (d2 <= R*R || d2 > (R+6)*(R+6)) continue;
        int a = (hot ? 110 : 55) * ((R+6)*(R+6) - d2) / ((R+6)*(R+6) - R*R);
        blend_px(&c, cx + x, cy + y, 120, 200, 255, a);
    }
    for (int y = -R; y <= R; y++) for (int x = -R; x <= R; x++) {
        int d2 = x*x + y*y; if (d2 > R*R) continue;
        int t = (y + R) * 255 / (2*R);
        int r = hot ? 74 + t/6 : 30 + t/7, g = hot ? 168 - t/4 : 106 - t/5, b = hot ? 245 - t/6 : 200 - t/4;
        if (d2 > (R-2)*(R-2)) { r = 12; g = 30; b = 62; }
        blend_px(&c, cx + x, cy + y, clampi(r,0,255), clampi(g,0,255), clampi(b,0,255), 255);
    }
    cv_grad_rr(&c, cx-14, cy-17, cx+14, cy-2, 12, rgb(255,255,255), rgb(190,225,255), 80);   // gloss
    cv_fill_rr(&c, cx-9, cy-8, cx-1, cy,   1, rgb(242,80,34), 255);
    cv_fill_rr(&c, cx+1, cy-9, cx+9, cy-1, 1, rgb(127,186,0), 255);
    cv_fill_rr(&c, cx-9, cy+1, cx-1, cy+9, 1, rgb(0,164,239), 255);
    cv_fill_rr(&c, cx+1, cy,   cx+9, cy+8, 1, rgb(255,185,0), 255);
    cv_present(&c, g_orb, (ORB_W - ORB_SZ)/2, g_scrH - TB_H/2 - ORB_SZ/2 - 3);
    cv_free(&c);
}
static LRESULT CALLBACK orb_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_MOUSEMOVE: if (!g_orbHot) { g_orbHot = TRUE; orb_render(); TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, hw, 0}; TrackMouseEvent(&t); } return 0;
    case WM_MOUSELEAVE: g_orbHot = FALSE; orb_render(); return 0;
    case WM_LBUTTONDOWN: show_start_menu(); orb_render(); return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    }
    return DefWindowProcW(hw, m, wp, lp);
}

/* ---------------------------------------------------------------- desktop */
static void paint_desk(HWND hw) {
    PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps);
    RECT rc; GetClientRect(hw, &rc);
    TRIVERTEX v[2] = { { 0, 0, 0x0800, 0x2400, 0x5400, 0xff00 }, { rc.right, rc.bottom, 0x1e00, 0x8800, 0xd800, 0xff00 } };
    GRADIENT_RECT g = {0, 1}; GradientFill(dc, v, 2, &g, 1, GRADIENT_FILL_RECT_V);
    SetBkMode(dc, TRANSPARENT);
    int cx = rc.right/2, cy = rc.bottom/2 - 60;
    HBRUSH w = CreateSolidBrush(RGB(255,255,255));
    RECT q[4] = {{cx-70,cy-70,cx-4,cy-4},{cx+4,cy-70,cx+70,cy-4},{cx-70,cy+4,cx-4,cy+70},{cx+4,cy+4,cx+70,cy+70}};
    for (int i = 0; i < 4; i++) FillRect(dc, &q[i], w);
    DeleteObject(w);
    SelectObject(dc, g_fontBig); SetTextColor(dc, RGB(255,255,255));
    RECT t1 = {0, cy+90, rc.right, cy+140}; DrawTextW(dc, L"Windows 11", -1, &t1, DT_CENTER|DT_SINGLELINE);
    SelectObject(dc, g_fontSmall); SetTextColor(dc, RGB(200,225,255));
    RECT t2 = {0, cy+142, rc.right, cy+170}; DrawTextW(dc, L"500MB edition \x00b7 w5shell", -1, &t2, DT_CENTER|DT_SINGLELINE);
    EndPaint(hw, &ps);
}
static LRESULT CALLBACK desk_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: paint_desk(hw); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_WINDOWPOSCHANGING: ((WINDOWPOS*)lp)->hwndInsertAfter = HWND_BOTTOM; return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_RBUTTONUP: {
        HMENU mm = CreatePopupMenu();
        AppendMenuW(mm, MF_STRING, ID_DESKREFRESH, L"Refresh");
        AppendMenuW(mm, MF_STRING, ID_CMD, L"Open Command Prompt");
        AppendMenuW(mm, MF_STRING, ID_EXPLORER, L"Open Windows Explorer");
        AppendMenuW(mm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(mm, MF_STRING, ID_DESKCPL, L"Screen resolution");
        POINT p = {(short)LOWORD(lp), (short)HIWORD(lp)}; ClientToScreen(hw, &p);
        SetForegroundWindow(g_bar);
        int id = TrackPopupMenu(mm, TPM_RETURNCMD, p.x, p.y, 0, g_bar, NULL);
        DestroyMenu(mm); if (id) do_cmd(id); return 0; }
    case WM_CLOSE: return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}

/* ---------------------------------------------------------------- keyboard */
static LRESULT CALLBACK kb_proc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        KBDLLHOOKSTRUCT *k = (KBDLLHOOKSTRUCT*)lp;
        BOOL down = (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN);
        if (k->vkCode == VK_LWIN || k->vkCode == VK_RWIN) {
            if (down) { if (!g_winDown) { g_winDown = TRUE; g_winCombo = FALSE; } }
            else { g_winDown = FALSE; if (!g_winCombo) PostMessageW(g_bar, WM_W5START, 0, 0); }
            return 1;
        }
        if (g_winDown && down) {
            g_winCombo = TRUE;
            switch (k->vkCode) {
            case 'R': PostMessageW(g_bar, WM_COMMAND, ID_RUN, 0); return 1;
            case 'E': PostMessageW(g_bar, WM_COMMAND, ID_EXPLORER, 0); return 1;
            case 'D': case 'M': PostMessageW(g_bar, WM_W5MINALL, 0, 0); return 1;
            case 'X': PostMessageW(g_bar, WM_W5START, 0, 0); return 1;
            case VK_PAUSE: PostMessageW(g_bar, WM_COMMAND, ID_CONTROL, 0); return 1;
            case 'L': return CallNextHookEx(g_kbhook, code, wp, lp);
            }
        }
    }
    return CallNextHookEx(g_kbhook, code, wp, lp);
}

/* ---------------------------------------------------------------- main */
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, PWSTR cmd, int show) {
    (void)hp; (void)cmd; (void)show;
    g_hi = hi;
    if (CreateMutexW(NULL, TRUE, L"w5shell.single") && GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    SetProcessDPIAware();
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    g_scrW = GetSystemMetrics(SM_CXSCREEN); g_scrH = GetSystemMetrics(SM_CYSCREEN);
    g_font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontBig = CreateFontW(-40, 0, 0, 0, FW_LIGHT, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Light");
    g_fontSmall = CreateFontW(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    DWORD un = 64; if (!GetUserNameW(g_username, &un)) lstrcpyW(g_username, L"User");
    for (int i = 0; i < NITEMS; i++) {
        wchar_t path[MAX_PATH];
        g_items[i].present = SearchPathW(NULL, g_items[i].file, NULL, MAX_PATH, path, NULL) > 0;
        if (g_items[i].present) ExtractIconExW(path, 0, &g_items[i].icon, NULL, 1);
    }
    WNDCLASSW wc = {0};
    wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpfnWndProc = desk_proc; wc.lpszClassName = L"W5Desktop"; wc.style = CS_DBLCLKS; RegisterClassW(&wc);
    wc.lpfnWndProc = bar_proc;  wc.lpszClassName = L"W5Taskbar"; wc.style = 0; RegisterClassW(&wc);
    wc.lpfnWndProc = menu_proc; wc.lpszClassName = L"W5StartMenu"; RegisterClassW(&wc);
    wc.lpfnWndProc = orb_proc; wc.lpszClassName = L"W5Orb"; RegisterClassW(&wc);
    g_desk = CreateWindowExW(WS_EX_TOOLWINDOW, L"W5Desktop", L"Program Manager", WS_POPUP|WS_VISIBLE,
                             0, 0, g_scrW, g_scrH, NULL, NULL, hi, NULL);
    g_bar = CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST, L"W5Taskbar", L"", WS_POPUP|WS_VISIBLE,
                            0, g_scrH - TB_H, g_scrW, TB_H, NULL, NULL, hi, NULL);
    g_menu = CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED, L"W5StartMenu", L"Start menu", WS_POPUP,
                             0, g_scrH - TB_H - SM_H, SM_W, SM_H, g_bar, NULL, hi, NULL);
    g_orb = CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED, L"W5Orb", L"Start", WS_POPUP,
                            (ORB_W - ORB_SZ)/2, g_scrH - TB_H/2 - ORB_SZ/2 - 3, ORB_SZ, ORB_SZ, g_bar, NULL, hi, NULL);
    orb_render(); ShowWindow(g_orb, SW_SHOWNOACTIVATE);

    SetWindowPos(g_desk, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    RECT wa = {0, 0, g_scrW, g_scrH - TB_H};
    SystemParametersInfoW(SPI_SETWORKAREA, 0, &wa, SPIF_SENDCHANGE);
    MINIMIZEDMETRICS mm = { sizeof mm }; SystemParametersInfoW(SPI_GETMINIMIZEDMETRICS, sizeof mm, &mm, 0);
    mm.iArrange |= ARW_HIDE; SystemParametersInfoW(SPI_SETMINIMIZEDMETRICS, sizeof mm, &mm, 0);
    typedef BOOL (WINAPI *SetShellWindow_t)(HWND);
    SetShellWindow_t ssw = (SetShellWindow_t)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetShellWindow");
    if (ssw) ssw(g_desk);
    g_shellmsg = RegisterWindowMessageW(L"SHELLHOOK");
    RegisterShellHookWindow(g_bar);
    RegisterHotKey(g_bar, 1, MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT, VK_ESCAPE);
    g_kbhook = SetWindowsHookExW(WH_KEYBOARD_LL, kb_proc, hi, 0);
    SetTimer(g_bar, 1, 1000, NULL);
    refresh_tasks();
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
