// w5 control.exe - a Windows 7 style "All Control Panel Items" for the win500 project.
// The 25H2 Control Panel home needs WinUI3 + AppX; the classic .cpl applets don't, so we list those.
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <cpl.h>
#include <shellapi.h>

typedef struct { wchar_t file[MAX_PATH]; int idx; wchar_t name[128]; wchar_t info[256]; HICON icon; } Applet;
static Applet g_ap[96]; static int g_nap;
static HWND g_wnd, g_list;
static HIMAGELIST g_il;
static HFONT g_font, g_fontTitle;

static void run_cpl(const wchar_t *file, int idx, const wchar_t *extra) {
    wchar_t args[MAX_PATH * 2];
    if (idx >= 0) wsprintfW(args, L"shell32.dll,Control_RunDLL \"%s\",@%d%s%s", file, idx, extra ? L"," : L"", extra ? extra : L"");
    else wsprintfW(args, L"shell32.dll,Control_RunDLL \"%s\"%s%s", file, extra ? L"," : L"", extra ? extra : L"");
    AllowSetForegroundWindow(ASFW_ANY);
    ShellExecuteW(NULL, L"open", L"rundll32.exe", args, NULL, SW_SHOWNORMAL);
}
static void enumerate(void) {
    wchar_t dir[MAX_PATH], pat[MAX_PATH]; GetSystemDirectoryW(dir, MAX_PATH); wsprintfW(pat, L"%s\\*.cpl", dir);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        wchar_t path[MAX_PATH]; wsprintfW(path, L"%s\\%s", dir, fd.cFileName);
        HMODULE m = LoadLibraryExW(path, NULL, 0); if (!m) continue;
        APPLET_PROC proc = (APPLET_PROC)GetProcAddress(m, "CPlApplet");
        if (proc && proc(g_wnd, CPL_INIT, 0, 0)) {
            int n = (int)proc(g_wnd, CPL_GETCOUNT, 0, 0);
            for (int i = 0; i < n && g_nap < 96; i++) {
                Applet *a = &g_ap[g_nap]; ZeroMemory(a, sizeof *a);
                NEWCPLINFOW ni = { sizeof ni };
                proc(g_wnd, CPL_NEWINQUIRE, i, (LPARAM)&ni);
                if (ni.dwSize == sizeof ni && ni.szName[0]) {
                    lstrcpynW(a->name, ni.szName, 128); lstrcpynW(a->info, ni.szInfo, 256); a->icon = ni.hIcon ? CopyIcon(ni.hIcon) : NULL;
                } else {
                    CPLINFO ci = {0}; proc(g_wnd, CPL_INQUIRE, i, (LPARAM)&ci);
                    if (ci.idName && ci.idName != CPL_DYNAMIC_RES) LoadStringW(m, ci.idName, a->name, 128);
                    if (ci.idInfo && ci.idInfo != CPL_DYNAMIC_RES) LoadStringW(m, ci.idInfo, a->info, 256);
                    if (ci.idIcon && ci.idIcon != CPL_DYNAMIC_RES) a->icon = (HICON)LoadImageW(m, MAKEINTRESOURCEW(ci.idIcon), IMAGE_ICON, 32, 32, 0);
                }
                if (!a->name[0]) continue;
                if (!a->icon) ExtractIconExW(path, 0, &a->icon, NULL, 1);
                lstrcpynW(a->file, path, MAX_PATH); a->idx = i; g_nap++;
            }
            proc(g_wnd, CPL_EXIT, 0, 0);
        }
        FreeLibrary(m);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    // sort by name
    for (int i = 0; i < g_nap; i++) for (int j = i + 1; j < g_nap; j++)
        if (lstrcmpiW(g_ap[j].name, g_ap[i].name) < 0) { Applet t = g_ap[i]; g_ap[i] = g_ap[j]; g_ap[j] = t; }
}
static const struct { const wchar_t *file; int idx; const wchar_t *name, *info; } g_static[] = {
    { L"timedate.cpl", -1, L"Date and Time", L"Set the date, time, and time zone for your computer." },
    { L"main.cpl", 0, L"Mouse", L"Customize your mouse settings, such as the button configuration, double-click speed, mouse pointers, and motion speed." },
    { L"main.cpl", 1, L"Keyboard", L"Change cursor blink rate and character repeat rate." },
    { L"mmsys.cpl", -1, L"Sound", L"Configure your audio devices or change the sound scheme for your computer." },
    { L"intl.cpl", -1, L"Region", L"Customize settings for the display of languages, numbers, times, and dates." },
    { L"sysdm.cpl", -1, L"System", L"Computer name, hardware, performance, startup and recovery, and remote settings." },
    { L"ncpa.cpl", -1, L"Network Connections", L"View and configure network adapters." },
    { L"appwiz.cpl", -1, L"Programs and Features", L"Uninstall or change programs on your computer." },
    { L"powercfg.cpl", -1, L"Power Options", L"Conserve energy or maximize performance by choosing how your computer manages power." },
    { L"inetcpl.cpl", -1, L"Internet Options", L"Configure Internet display and connection settings." },
    { L"desk.cpl", -1, L"Display", L"Change the appearance of your display." },
    { L"joy.cpl", -1, L"Game Controllers", L"Add, remove, and configure game controllers." },
    { L"telephon.cpl", -1, L"Phone and Modem", L"Configure your telephone dialing rules and modem properties." },
    { L"hdwwiz.cpl", -1, L"Add Hardware", L"Install drivers for older hardware." },
};
static void enumerate_static(void) {
    wchar_t dir[MAX_PATH]; GetSystemDirectoryW(dir, MAX_PATH);
    for (unsigned i = 0; i < sizeof g_static / sizeof g_static[0] && g_nap < 96; i++) {
        Applet *a = &g_ap[g_nap]; ZeroMemory(a, sizeof *a);
        wsprintfW(a->file, L"%s\\%s", dir, g_static[i].file);
        if (GetFileAttributesW(a->file) == INVALID_FILE_ATTRIBUTES) continue;
        a->idx = g_static[i].idx; lstrcpynW(a->name, g_static[i].name, 128); lstrcpynW(a->info, g_static[i].info, 256);
        ExtractIconExW(a->file, g_static[i].idx > 0 ? g_static[i].idx : 0, &a->icon, NULL, 1);
        if (!a->icon) ExtractIconExW(a->file, 0, &a->icon, NULL, 1);
        if (!a->icon) a->icon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1));   // fall back to the Control Panel icon
        g_nap++;
    }
}
static void layout(void) {
    RECT rc; GetClientRect(g_wnd, &rc);
    MoveWindow(g_list, 16, 92, rc.right - 32, rc.bottom - 108, TRUE);
}
static LRESULT CALLBACK wnd_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        g_wnd = hw;
        g_font = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_fontTitle = CreateFontW(-21, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_list = CreateWindowExW(0, WC_LISTVIEWW, NULL, WS_CHILD | WS_VISIBLE | LVS_ICON | LVS_SINGLESEL | LVS_AUTOARRANGE | LVS_SHAREIMAGELISTS,
                                 0, 0, 10, 10, hw, (HMENU)1, GetModuleHandleW(NULL), NULL);
        SendMessageW(g_list, WM_SETFONT, (WPARAM)g_font, TRUE);
        ListView_SetExtendedListViewStyle(g_list, LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP | LVS_EX_ONECLICKACTIVATE | LVS_EX_UNDERLINEHOT);
        ListView_SetIconSpacing(g_list, 150, 84);
        enumerate_static();
        g_il = ImageList_Create(32, 32, ILC_COLOR32, g_nap, 4);
        for (int i = 0; i < g_nap; i++) {
            int img = g_ap[i].icon ? ImageList_AddIcon(g_il, g_ap[i].icon) : -1;
            LVITEMW it = { LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM, i }; it.pszText = g_ap[i].name; it.iImage = img; it.lParam = i;
            ListView_InsertItem(g_list, &it);
        }
        ListView_SetImageList(g_list, g_il, LVSIL_NORMAL);
        layout(); return 0; }
    case WM_SIZE: layout(); return 0;
    case WM_ERASEBKGND: {
        HDC dc = (HDC)wp; RECT rc; GetClientRect(hw, &rc);
        HBRUSH w = (HBRUSH)GetStockObject(WHITE_BRUSH); FillRect(dc, &rc, w);
        // Win7 control panel header: soft blue gradient strip + title
        TRIVERTEX v[2] = { { 0, 0, 0xf200, 0xf700, 0xfe00, 0xff00 }, { rc.right, 80, 0xffff, 0xffff, 0xffff, 0xff00 } };
        GRADIENT_RECT gr = { 0, 1 }; GradientFill(dc, v, 2, &gr, 1, GRADIENT_FILL_RECT_V);
        SetBkMode(dc, TRANSPARENT); SelectObject(dc, g_fontTitle); SetTextColor(dc, RGB(30, 57, 145));
        RECT t = { 24, 22, rc.right - 24, 52 }; DrawTextW(dc, L"Adjust your computer's settings", -1, &t, DT_SINGLELINE);
        SelectObject(dc, g_font); SetTextColor(dc, RGB(90, 90, 90));
        RECT t2 = { 26, 54, rc.right - 24, 76 }; wchar_t s[96]; wsprintfW(s, L"All Control Panel Items \x2022 %d items", g_nap);
        DrawTextW(dc, s, -1, &t2, DT_SINGLELINE);
        return 1; }
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR*)lp;
        if (n->idFrom == 1 && (n->code == LVN_ITEMACTIVATE)) {
            int i = ((NMITEMACTIVATE*)lp)->iItem;
            if (i >= 0) { LVITEMW it = { LVIF_PARAM, i }; ListView_GetItem(g_list, &it); run_cpl(g_ap[it.lParam].file, g_ap[it.lParam].idx, NULL); }
        }
        if (n->idFrom == 1 && n->code == LVN_GETINFOTIPW) {
            NMLVGETINFOTIPW *t = (NMLVGETINFOTIPW*)lp; LVITEMW it = { LVIF_PARAM, t->iItem }; ListView_GetItem(g_list, &it);
            lstrcpynW(t->pszText, g_ap[it.lParam].info, t->cchTextMax);
        }
        return 0; }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}
static const struct { const wchar_t *name, *cpl; } g_names[] = {
    { L"Microsoft.DateAndTime", L"timedate.cpl" }, { L"Microsoft.Mouse", L"main.cpl" }, { L"Microsoft.Keyboard", L"main.cpl,@1" },
    { L"Microsoft.Sound", L"mmsys.cpl" }, { L"Microsoft.RegionAndLanguage", L"intl.cpl" }, { L"Microsoft.System", L"sysdm.cpl" },
    { L"Microsoft.NetworkAndSharingCenter", L"ncpa.cpl" }, { L"Microsoft.ProgramsAndFeatures", L"appwiz.cpl" },
    { L"Microsoft.PowerOptions", L"powercfg.cpl" }, { L"Microsoft.InternetOptions", L"inetcpl.cpl" },
    { L"Microsoft.Display", L"desk.cpl" }, { L"Microsoft.GameControllers", L"joy.cpl" },
};
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, PWSTR cmd, int show) {
    (void)hp;
    // control <file.cpl[,...]>  /  control /name X  ->  run directly like the real control.exe
    if (cmd && *cmd) {
        wchar_t a[MAX_PATH * 2]; lstrcpynW(a, cmd, MAX_PATH * 2); wchar_t *s = a; while (*s == L' ') s++;
        if (!_wcsnicmp(s, L"/name ", 6)) {
            s += 6; while (*s == L' ') s++;
            for (unsigned i = 0; i < sizeof g_names / sizeof g_names[0]; i++) if (!lstrcmpiW(s, g_names[i].name)) { s = (wchar_t*)g_names[i].cpl; goto runit; }
            s = L"";
        }
        runit:
        if (wcsstr(s, L".cpl") || wcsstr(s, L".CPL")) {
            wchar_t file[MAX_PATH]; lstrcpynW(file, s, MAX_PATH); wchar_t *rest = wcschr(file, L','); if (rest) *rest++ = 0;
            if (*file == L'"') { memmove(file, file + 1, (lstrlenW(file)) * 2); wchar_t *q = wcschr(file, L'"'); if (q) *q = 0; }
            wchar_t full[MAX_PATH];
            if (!wcschr(file, L'\\')) { GetSystemDirectoryW(full, MAX_PATH); lstrcatW(full, L"\\"); lstrcatW(full, file); } else lstrcpynW(full, file, MAX_PATH);
            run_cpl(full, -1, rest);
            return 0;
        }
    }
    INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_LISTVIEW_CLASSES }; InitCommonControlsEx(&ic);
    SetProcessDPIAware();
    WNDCLASSW wc = {0}; wc.lpfnWndProc = wnd_proc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.lpszClassName = L"W5ControlPanel"; RegisterClassW(&wc);
    HWND hw = CreateWindowExW(0, L"W5ControlPanel", L"All Control Panel Items", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 820, 560, NULL, NULL, hi, NULL);
    ShowWindow(hw, show); UpdateWindow(hw);
    MSG msg; while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
