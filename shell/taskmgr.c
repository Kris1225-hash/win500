// w5 Task Manager - a small Windows 7 style Task Manager for the win500 project.
// The Windows 11 one is XAML; this one is plain Win32 (comctl32 ListView/Tab + GDI graphs).
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <shellapi.h>

#define MAXP 512
#define HIST 120
enum { IDC_TAB = 10, IDC_LIST, IDC_BTN1, IDC_BTN2, IDC_BTN3, IDC_STATUS,
       IDM_RUN = 100, IDM_EXIT, IDM_ONTOP, IDM_REFRESH, IDM_ABOUT, IDM_SHUTDOWN, IDM_RESTART };

typedef struct { DWORD pid; wchar_t name[MAX_PATH]; ULONGLONG cpu100ns; SIZE_T mem; int cpuPct; wchar_t user[32]; } Proc;
static HWND g_wnd, g_tab, g_list, g_b1, g_b2, g_b3, g_status, g_perf;
static int g_page;                    // 0 apps, 1 processes, 2 performance
static Proc g_procs[MAXP]; static int g_nprocs;
static ULONGLONG g_prevSys, g_prevIdle;
static struct { DWORD pid; ULONGLONG t; } g_prevT[MAXP]; static int g_nprevT;
static int g_cpuHist[HIST], g_memHist[HIST], g_cpuNow, g_memNow;
static int g_sortCol = 0, g_sortDesc = 0;
static HWND g_apps[256]; static int g_napps;
static BOOL g_onTop;
static HFONT g_font;

static ULONGLONG ft64(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }

static void sample(void) {
    FILETIME idle, kern, user; GetSystemTimes(&idle, &kern, &user);
    ULONGLONG sys = ft64(kern) + ft64(user), id = ft64(idle);
    ULONGLONG dsys = sys - g_prevSys, didle = id - g_prevIdle;
    g_cpuNow = (g_prevSys && dsys) ? (int)((dsys - didle) * 100 / dsys) : 0;
    MEMORYSTATUSEX ms = { sizeof ms }; GlobalMemoryStatusEx(&ms); g_memNow = ms.dwMemoryLoad;
    memmove(g_cpuHist, g_cpuHist + 1, sizeof(int) * (HIST - 1)); g_cpuHist[HIST - 1] = g_cpuNow;
    memmove(g_memHist, g_memHist + 1, sizeof(int) * (HIST - 1)); g_memHist[HIST - 1] = g_memNow;
    // processes
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe = { sizeof pe }; g_nprocs = 0;
    static struct { DWORD pid; ULONGLONG t; } cur[MAXP]; int ncur = 0;
    if (Process32FirstW(snap, &pe)) do {
        if (g_nprocs >= MAXP) break;
        Proc *p = &g_procs[g_nprocs++]; ZeroMemory(p, sizeof *p);
        p->pid = pe.th32ProcessID; lstrcpynW(p->name, pe.th32ProcessID ? pe.szExeFile : L"System Idle Process", MAX_PATH);
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
        if (h) {
            FILETIME c, e, k, u;
            if (GetProcessTimes(h, &c, &e, &k, &u)) p->cpu100ns = ft64(k) + ft64(u);
            PROCESS_MEMORY_COUNTERS_EX pm = { sizeof pm };
            if (GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&pm, sizeof pm)) p->mem = pm.PrivateUsage;
            CloseHandle(h);
        }
        for (int i = 0; i < g_nprevT; i++) if (g_prevT[i].pid == p->pid && dsys) {
            p->cpuPct = (int)((p->cpu100ns - g_prevT[i].t) * 100 / dsys); break; }
        if (ncur < MAXP) { cur[ncur].pid = p->pid; cur[ncur].t = p->cpu100ns; ncur++; }
    } while (Process32NextW(snap, &pe));
    CloseHandle(snap);
    memcpy(g_prevT, cur, sizeof(cur[0]) * ncur); g_nprevT = ncur;
    g_prevSys = sys; g_prevIdle = id;
}

static int cmp_proc(const void *a, const void *b) {
    const Proc *x = a, *y = b; int r = 0;
    switch (g_sortCol) {
    case 0: r = lstrcmpiW(x->name, y->name); break;
    case 1: r = (x->pid > y->pid) - (x->pid < y->pid); break;
    case 2: r = x->cpuPct - y->cpuPct; break;
    case 3: r = (x->mem > y->mem) - (x->mem < y->mem); break;
    }
    return g_sortDesc ? -r : r;
}
static BOOL CALLBACK enum_apps(HWND h, LPARAM lp) {
    (void)lp;
    if (g_napps >= 256 || !IsWindowVisible(h) || GetWindow(h, GW_OWNER) || h == g_wnd) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW)) return TRUE;
    if (!GetWindowTextLengthW(h)) return TRUE;
    g_apps[g_napps++] = h; return TRUE;
}
static void set_columns(void) {
    while (ListView_DeleteColumn(g_list, 0));
    LVCOLUMNW c = { LVCF_TEXT | LVCF_WIDTH | LVCF_FMT };
    if (g_page == 0) {
        c.pszText = L"Task"; c.cx = 330; ListView_InsertColumn(g_list, 0, &c);
        c.pszText = L"Status"; c.cx = 90; ListView_InsertColumn(g_list, 1, &c);
    } else {
        c.pszText = L"Image Name"; c.cx = 170; ListView_InsertColumn(g_list, 0, &c);
        c.fmt = LVCFMT_RIGHT;
        c.pszText = L"PID"; c.cx = 60; ListView_InsertColumn(g_list, 1, &c);
        c.pszText = L"CPU"; c.cx = 50; ListView_InsertColumn(g_list, 2, &c);
        c.pszText = L"Memory (Private Working Set)"; c.cx = 160; ListView_InsertColumn(g_list, 3, &c);
    }
}
static void fill_list(void) {
    wchar_t sel[MAX_PATH] = L""; DWORD selPid = 0; int si = ListView_GetNextItem(g_list, -1, LVNI_SELECTED);
    if (si >= 0) { LVITEMW it = { LVIF_PARAM, si }; ListView_GetItem(g_list, &it); selPid = (DWORD)it.lParam; ListView_GetItemText(g_list, si, 0, sel, MAX_PATH); }
    SendMessageW(g_list, WM_SETREDRAW, FALSE, 0);
    if (g_page == 1) {
        Proc sorted[MAXP]; memcpy(sorted, g_procs, sizeof(Proc) * g_nprocs);
        qsort(sorted, g_nprocs, sizeof(Proc), cmp_proc);
        int have = ListView_GetItemCount(g_list);
        while (have > g_nprocs) ListView_DeleteItem(g_list, --have);
        for (int i = 0; i < g_nprocs; i++) {
            Proc *p = &sorted[i]; wchar_t b[64];
            if (i >= have) { LVITEMW it = { LVIF_TEXT | LVIF_PARAM, i }; it.pszText = p->name; it.lParam = p->pid; ListView_InsertItem(g_list, &it); }
            else { LVITEMW it = { LVIF_TEXT | LVIF_PARAM, i }; it.pszText = p->name; it.lParam = p->pid; ListView_SetItem(g_list, &it); }
            wsprintfW(b, L"%u", p->pid); ListView_SetItemText(g_list, i, 1, b);
            wsprintfW(b, L"%02d", p->cpuPct > 99 ? 99 : p->cpuPct); ListView_SetItemText(g_list, i, 2, b);
            wchar_t kb[32]; NUMBERFMTW nf = {0, 0, 3, L".", L",", 1}; wchar_t raw[32]; wsprintfW(raw, L"%u", (unsigned)(p->mem / 1024));
            GetNumberFormatW(LOCALE_USER_DEFAULT, 0, raw, &nf, kb, 32); wsprintfW(b, L"%s K", kb);
            ListView_SetItemText(g_list, i, 3, b);
            BOOL sel = (selPid && p->pid == selPid);
            ListView_SetItemState(g_list, i, sel ? LVIS_SELECTED | LVIS_FOCUSED : 0, LVIS_SELECTED | LVIS_FOCUSED);
        }
        SendMessageW(g_list, WM_SETREDRAW, TRUE, 0);
        return;
    }
    ListView_DeleteAllItems(g_list);
    if (g_page == 0) {
        g_napps = 0; EnumWindows(enum_apps, 0);
        for (int i = 0; i < g_napps; i++) {
            wchar_t t[256]; GetWindowTextW(g_apps[i], t, 256);
            LVITEMW it = { LVIF_TEXT | LVIF_PARAM, i }; it.pszText = t; it.lParam = (LPARAM)g_apps[i];
            int idx = ListView_InsertItem(g_list, &it);
            BOOL hung = IsHungAppWindow(g_apps[i]);
            ListView_SetItemText(g_list, idx, 1, hung ? L"Not Responding" : L"Running");
            if ((HWND)(LPARAM)g_apps[i] == (HWND)(LPARAM)selPid || !lstrcmpW(t, sel)) ListView_SetItemState(g_list, idx, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        }
    }
    SendMessageW(g_list, WM_SETREDRAW, TRUE, 0);
}
static void update_status(void) {
    wchar_t a[64], b[64], c[64];
    wsprintfW(a, L"Processes: %d", g_nprocs); wsprintfW(b, L"CPU Usage: %d%%", g_cpuNow); wsprintfW(c, L"Physical Memory: %d%%", g_memNow);
    SendMessageW(g_status, SB_SETTEXTW, 0, (LPARAM)a); SendMessageW(g_status, SB_SETTEXTW, 1, (LPARAM)b); SendMessageW(g_status, SB_SETTEXTW, 2, (LPARAM)c);
}
static void draw_graph(HDC dc, RECT r, int *hist, int now, const wchar_t *title, const wchar_t *big) {
    // title box like the Win7 performance tab
    HBRUSH bg = GetSysColorBrush(COLOR_BTNFACE); FillRect(dc, &r, bg);
    SetBkMode(dc, TRANSPARENT); SelectObject(dc, g_font);
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    RECT tr = { r.left + 4, r.top, r.right, r.top + 16 }; DrawTextW(dc, title, -1, &tr, DT_SINGLELINE);
    RECT meter = { r.left + 4, r.top + 18, r.left + 74, r.bottom - 4 };
    RECT graph = { r.left + 82, r.top + 18, r.right - 4, r.bottom - 4 };
    HBRUSH blk = (HBRUSH)GetStockObject(BLACK_BRUSH);
    FillRect(dc, &meter, blk); FillRect(dc, &graph, blk);
    // meter: lit green segments
    int h = meter.bottom - meter.top - 20, lit = h * now / 100;
    HBRUSH g1 = CreateSolidBrush(RGB(0, 255, 0)), g0 = CreateSolidBrush(RGB(0, 70, 0));
    for (int y = 0; y < h; y += 3) { RECT s = { meter.left + 14, meter.bottom - 20 - y - 2, meter.right - 14, meter.bottom - 20 - y }; FillRect(dc, &s, y < lit ? g1 : g0); }
    SetTextColor(dc, RGB(0, 255, 0)); RECT bt = { meter.left, meter.bottom - 18, meter.right, meter.bottom - 2 }; DrawTextW(dc, big, -1, &bt, DT_CENTER | DT_SINGLELINE);
    // grid
    HPEN grid = CreatePen(PS_SOLID, 1, RGB(0, 128, 64)), line = CreatePen(PS_SOLID, 1, RGB(0, 255, 0));
    HGDIOBJ op = SelectObject(dc, grid);
    for (int x = graph.left; x < graph.right; x += 12) { MoveToEx(dc, x, graph.top, NULL); LineTo(dc, x, graph.bottom); }
    for (int y = graph.top; y < graph.bottom; y += 12) { MoveToEx(dc, graph.left, y, NULL); LineTo(dc, graph.right, y); }
    SelectObject(dc, line);
    int gw = graph.right - graph.left, gh = graph.bottom - graph.top - 1;
    for (int i = 0; i < HIST; i++) {
        int x = graph.right - 1 - (HIST - 1 - i) * gw / HIST, y = graph.bottom - 1 - hist[i] * gh / 100;
        if (i == 0) MoveToEx(dc, x, y, NULL); else LineTo(dc, x, y);
    }
    SelectObject(dc, op); DeleteObject(grid); DeleteObject(line); DeleteObject(g1); DeleteObject(g0);
}
static void paint_perf(HDC dc) {
    RECT rc; GetClientRect(g_perf, &rc);
    FillRect(dc, &rc, GetSysColorBrush(COLOR_BTNFACE));
    int half = (rc.bottom - rc.top) / 2 - 30;
    RECT a = { rc.left + 6, rc.top + 4, rc.right - 6, rc.top + 4 + half }, b = { rc.left + 6, a.bottom + 6, rc.right - 6, a.bottom + 6 + half };
    wchar_t s1[16], s2[32]; wsprintfW(s1, L"%d %%", g_cpuNow);
    MEMORYSTATUSEX ms = { sizeof ms }; GlobalMemoryStatusEx(&ms);
    wsprintfW(s2, L"%u MB", (unsigned)((ms.ullTotalPhys - ms.ullAvailPhys) >> 20));
    draw_graph(dc, a, g_cpuHist, g_cpuNow, L"CPU Usage History", s1);
    draw_graph(dc, b, g_memHist, g_memNow, L"Physical Memory Usage History", s2);
    RECT info = { rc.left + 8, b.bottom + 6, rc.right - 8, rc.bottom - 2 };
    wchar_t t[256]; wsprintfW(t, L"Physical Memory (MB)   Total %u   Available %u   \x2022   Windows 11 in 500MB, Task Manager in about 30KB",
                              (unsigned)(ms.ullTotalPhys >> 20), (unsigned)(ms.ullAvailPhys >> 20));
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT)); DrawTextW(dc, t, -1, &info, DT_SINGLELINE | DT_VCENTER);
}
static LRESULT CALLBACK perf_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps); RECT rc; GetClientRect(hw, &rc);
        HDC mem = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, rc.right, rc.bottom); HGDIOBJ ob = SelectObject(mem, bm);
        paint_perf(mem); BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bm); DeleteDC(mem); EndPaint(hw, &ps); return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}
static void layout(void) {
    RECT rc; GetClientRect(g_wnd, &rc);
    SendMessageW(g_status, WM_SIZE, 0, 0); RECT sr; GetWindowRect(g_status, &sr); int sh = sr.bottom - sr.top;
    int parts[3] = { 110, 240, -1 }; SendMessageW(g_status, SB_SETPARTS, 3, (LPARAM)parts);
    MoveWindow(g_tab, 6, 6, rc.right - 12, rc.bottom - sh - 12, TRUE);
    RECT tr = { 6, 6, rc.right - 6, rc.bottom - sh - 6 }; TabCtrl_AdjustRect(g_tab, FALSE, &tr);
    int btnY = tr.bottom - 30;
    MoveWindow(g_list, tr.left + 4, tr.top + 4, tr.right - tr.left - 8, btnY - tr.top - 10, TRUE);
    MoveWindow(g_perf, tr.left + 2, tr.top + 2, tr.right - tr.left - 4, tr.bottom - tr.top - 4, TRUE);
    ShowWindow(g_perf, g_page == 2 ? SW_SHOW : SW_HIDE);
    if (g_page == 2) SetWindowPos(g_perf, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    MoveWindow(g_b1, tr.right - 100, btnY, 92, 24, TRUE);
    MoveWindow(g_b2, tr.right - 200, btnY, 92, 24, TRUE);
    MoveWindow(g_b3, tr.right - 300, btnY, 92, 24, TRUE);
    int show = g_page != 2 ? SW_SHOW : SW_HIDE;
    ShowWindow(g_list, show); ShowWindow(g_b1, show); ShowWindow(g_b2, g_page == 0 ? SW_SHOW : SW_HIDE); ShowWindow(g_b3, g_page == 0 ? SW_SHOW : SW_HIDE);
    SetWindowTextW(g_b1, g_page == 0 ? L"&New Task..." : L"&End Process");
    SetWindowTextW(g_b2, L"&Switch To"); SetWindowTextW(g_b3, L"&End Task");
    InvalidateRect(g_wnd, NULL, TRUE);
}
static void run_dialog(void) {
    typedef void (WINAPI *RunFileDlg_t)(HWND, HICON, LPCWSTR, LPCWSTR, LPCWSTR, UINT);
    RunFileDlg_t rfd = (RunFileDlg_t)GetProcAddress(LoadLibraryW(L"shell32.dll"), MAKEINTRESOURCEA(61));
    if (rfd) rfd(g_wnd, NULL, NULL, L"Create New Task", L"Type the name of a program, folder, document, or Internet resource, and Windows will open it for you.", 0);
}
static void end_process(void) {
    int si = ListView_GetNextItem(g_list, -1, LVNI_SELECTED); if (si < 0) return;
    LVITEMW it = { LVIF_PARAM, si }; ListView_GetItem(g_list, &it);
    wchar_t name[MAX_PATH]; ListView_GetItemText(g_list, si, 0, name, MAX_PATH);
    wchar_t q[MAX_PATH + 160]; wsprintfW(q, L"Do you want to end %s?\n\nIf an open program is associated with this process, it will close and you will lose any unsaved data.", name);
    if (MessageBoxW(g_wnd, q, L"Windows Task Manager", MB_YESNO | MB_ICONWARNING) != IDYES) return;
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)it.lParam);
    if (!h || !TerminateProcess(h, 1)) MessageBoxW(g_wnd, L"The operation could not be completed.\n\nAccess is denied.", L"Unable to Terminate Process", MB_ICONERROR);
    if (h) CloseHandle(h);
    sample(); fill_list();
}
static LRESULT CALLBACK wnd_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        g_wnd = hw; HINSTANCE hi = GetModuleHandleW(NULL);
        g_font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_tab = CreateWindowExW(0, WC_TABCONTROLW, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10, hw, (HMENU)IDC_TAB, hi, NULL);
        TCITEMW ti = { TCIF_TEXT };
        ti.pszText = L"Applications"; TabCtrl_InsertItem(g_tab, 0, &ti);
        ti.pszText = L"Processes"; TabCtrl_InsertItem(g_tab, 1, &ti);
        ti.pszText = L"Performance"; TabCtrl_InsertItem(g_tab, 2, &ti);
        g_list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL, WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                 0, 0, 10, 10, hw, (HMENU)IDC_LIST, hi, NULL);
        ListView_SetExtendedListViewStyle(g_list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        g_b1 = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 10, 10, hw, (HMENU)IDC_BTN1, hi, NULL);
        g_b2 = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 10, 10, hw, (HMENU)IDC_BTN2, hi, NULL);
        g_b3 = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 10, 10, hw, (HMENU)IDC_BTN3, hi, NULL);
        g_perf = CreateWindowExW(0, L"W5Perf", NULL, WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 10, 10, hw, NULL, hi, NULL);
        g_status = CreateWindowExW(0, STATUSCLASSNAMEW, NULL, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, hw, (HMENU)IDC_STATUS, hi, NULL);
        HWND ctl[] = { g_tab, g_list, g_b1, g_b2, g_b3, g_status };
        for (unsigned i = 0; i < sizeof ctl / sizeof ctl[0]; i++) SendMessageW(ctl[i], WM_SETFONT, (WPARAM)g_font, TRUE);
        g_page = 1; TabCtrl_SetCurSel(g_tab, 1);
        sample(); set_columns(); fill_list(); layout(); update_status();
        SetTimer(hw, 1, 1000, NULL);
        return 0; }
    case WM_SIZE: layout(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)lp)->ptMinTrackSize.x = 420; ((MINMAXINFO*)lp)->ptMinTrackSize.y = 400; return 0;
    case WM_TIMER: sample(); if (g_page != 2) fill_list(); else InvalidateRect(g_perf, NULL, FALSE); update_status(); return 0;
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR*)lp;
        if (n->idFrom == IDC_TAB && n->code == TCN_SELCHANGE) { g_page = TabCtrl_GetCurSel(g_tab); set_columns(); fill_list(); layout(); }
        if (n->idFrom == IDC_LIST && n->code == LVN_COLUMNCLICK && g_page == 1) {
            int c = ((NMLISTVIEW*)lp)->iSubItem; if (c == g_sortCol) g_sortDesc = !g_sortDesc; else { g_sortCol = c; g_sortDesc = c >= 2; }
            fill_list(); }
        if (n->idFrom == IDC_LIST && n->code == NM_DBLCLK && g_page == 0) SendMessageW(hw, WM_COMMAND, IDC_BTN2, 0);
        return 0; }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BTN1: if (g_page == 0) run_dialog(); else end_process(); break;
        case IDC_BTN2: { int si = ListView_GetNextItem(g_list, -1, LVNI_SELECTED); if (si >= 0 && g_page == 0) {
            LVITEMW it = { LVIF_PARAM, si }; ListView_GetItem(g_list, &it); HWND h = (HWND)it.lParam;
            if (IsIconic(h)) ShowWindow(h, SW_RESTORE); SwitchToThisWindow(h, TRUE); ShowWindow(hw, SW_MINIMIZE); } break; }
        case IDC_BTN3: { int si = ListView_GetNextItem(g_list, -1, LVNI_SELECTED); if (si >= 0 && g_page == 0) {
            LVITEMW it = { LVIF_PARAM, si }; ListView_GetItem(g_list, &it); PostMessageW((HWND)it.lParam, WM_CLOSE, 0, 0); } break; }
        case IDM_RUN: run_dialog(); break;
        case IDM_EXIT: DestroyWindow(hw); break;
        case IDM_ONTOP: g_onTop = !g_onTop; SetWindowPos(hw, g_onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            CheckMenuItem(GetMenu(hw), IDM_ONTOP, g_onTop ? MF_CHECKED : MF_UNCHECKED); break;
        case IDM_REFRESH: sample(); fill_list(); update_status(); break;
        case IDM_SHUTDOWN: case IDM_RESTART: {
            HANDLE tok; TOKEN_PRIVILEGES tp;
            if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
                LookupPrivilegeValueW(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid); tp.PrivilegeCount = 1;
                tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL); CloseHandle(tok); }
            ExitWindowsEx(LOWORD(wp) == IDM_RESTART ? EWX_REBOOT : EWX_POWEROFF | EWX_SHUTDOWN, SHTDN_REASON_FLAG_PLANNED); break; }
        case IDM_ABOUT: MessageBoxW(hw, L"Windows Task Manager (w5)\n\nWindows 11's Task Manager is XAML; this one is plain Win32\nso the 500MB edition can do without the XAML stack.",
                                    L"About Task Manager", MB_ICONINFORMATION); break;
        }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, PWSTR cmd, int show) {
    (void)hp; (void)cmd;
    HWND prev = FindWindowW(L"W5TaskManager", NULL);
    if (prev) { ShowWindow(prev, SW_RESTORE); SetForegroundWindow(prev); return 0; }
    INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES }; InitCommonControlsEx(&ic);
    SetProcessDPIAware();
    WNDCLASSW wc = {0}; wc.lpfnWndProc = wnd_proc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE); wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.lpszClassName = L"W5TaskManager"; RegisterClassW(&wc);
    WNDCLASSW pc = {0}; pc.lpfnWndProc = perf_proc; pc.hInstance = hi; pc.hCursor = LoadCursor(NULL, IDC_ARROW); pc.lpszClassName = L"W5Perf"; RegisterClassW(&pc);
    HMENU bar = CreateMenu(), f = CreatePopupMenu(), o = CreatePopupMenu(), v = CreatePopupMenu(), sd = CreatePopupMenu(), h = CreatePopupMenu();
    AppendMenuW(f, 0, IDM_RUN, L"&New Task (Run...)"); AppendMenuW(f, MF_SEPARATOR, 0, NULL); AppendMenuW(f, 0, IDM_EXIT, L"E&xit Task Manager");
    AppendMenuW(o, 0, IDM_ONTOP, L"&Always On Top");
    AppendMenuW(v, 0, IDM_REFRESH, L"&Refresh Now");
    AppendMenuW(sd, 0, IDM_RESTART, L"&Restart"); AppendMenuW(sd, 0, IDM_SHUTDOWN, L"Turn &Off");
    AppendMenuW(h, 0, IDM_ABOUT, L"&About Task Manager");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)f, L"&File"); AppendMenuW(bar, MF_POPUP, (UINT_PTR)o, L"&Options");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)v, L"&View"); AppendMenuW(bar, MF_POPUP, (UINT_PTR)sd, L"Shut &Down");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)h, L"&Help");
    HWND hw = CreateWindowExW(0, L"W5TaskManager", L"Windows Task Manager", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 560, 560, NULL, bar, hi, NULL);
    ShowWindow(hw, show); UpdateWindow(hw);
    MSG msg; while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_TAB && (GetKeyState(VK_CONTROL) & 0x8000)) {   // Ctrl+Tab / Ctrl+Shift+Tab switches tabs
            int n = (TabCtrl_GetCurSel(g_tab) + ((GetKeyState(VK_SHIFT) & 0x8000) ? 2 : 1)) % 3;
            TabCtrl_SetCurSel(g_tab, n); NMHDR nh = { g_tab, IDC_TAB, TCN_SELCHANGE }; SendMessageW(hw, WM_NOTIFY, IDC_TAB, (LPARAM)&nh); continue;
        }
        if (!IsDialogMessageW(hw, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); } }
    return 0;
}
