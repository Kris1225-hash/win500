// w5 notepad - a small classic-Notepad clone for the win500 project.
// Windows 11 25H2's notepad.exe is only a stub that sends you to the Store, so here is a real one.
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellapi.h>

enum { IDM_NEW=1, IDM_OPEN, IDM_SAVE, IDM_SAVEAS, IDM_EXIT, IDM_UNDO, IDM_CUT, IDM_COPY, IDM_PASTE, IDM_DEL,
       IDM_FIND, IDM_FINDNEXT, IDM_SELALL, IDM_TIME, IDM_WRAP, IDM_FONT, IDM_STATUS, IDM_ABOUT };

static HWND g_main, g_edit, g_status;
static HFONT g_font;
static LOGFONTW g_lf;
static wchar_t g_path[MAX_PATH];
static BOOL g_wrap = FALSE, g_showStatus = TRUE;
static UINT g_findMsg; static FINDREPLACEW g_fr; static wchar_t g_findWhat[256]; static HWND g_findDlg;
static WNDPROC g_editProc;

static void update_title(void) {
    wchar_t t[MAX_PATH + 32];
    const wchar_t *name = g_path[0] ? wcsrchr(g_path, L'\\') ? wcsrchr(g_path, L'\\') + 1 : g_path : L"Untitled";
    wsprintfW(t, L"%s%s - Notepad", SendMessageW(g_edit, EM_GETMODIFY, 0, 0) ? L"*" : L"", name);
    SetWindowTextW(g_main, t);
}
static void update_status(void) {
    if (!g_status) return;
    DWORD s = 0; SendMessageW(g_edit, EM_GETSEL, (WPARAM)&s, 0);
    int line = (int)SendMessageW(g_edit, EM_LINEFROMCHAR, s, 0);
    int col = (int)(s - SendMessageW(g_edit, EM_LINEINDEX, line, 0));
    wchar_t b[64]; wsprintfW(b, L"  Ln %d, Col %d", line + 1, col + 1);
    SendMessageW(g_status, SB_SETTEXTW, 0, (LPARAM)b);
    SendMessageW(g_status, SB_SETTEXTW, 1, (LPARAM)L"  UTF-8");
}
static void layout(void) {
    RECT rc; GetClientRect(g_main, &rc); int sh = 0;
    if (g_status && g_showStatus) { SendMessageW(g_status, WM_SIZE, 0, 0); RECT sr; GetWindowRect(g_status, &sr); sh = sr.bottom - sr.top;
        int parts[2] = { rc.right - 140, -1 }; SendMessageW(g_status, SB_SETPARTS, 2, (LPARAM)parts); }
    MoveWindow(g_edit, 0, 0, rc.right, rc.bottom - sh, TRUE);
}
static BOOL confirm_discard(void) {
    if (!SendMessageW(g_edit, EM_GETMODIFY, 0, 0)) return TRUE;
    wchar_t q[MAX_PATH + 64];
    wsprintfW(q, L"Do you want to save changes to %s?", g_path[0] ? g_path : L"Untitled");
    int r = MessageBoxW(g_main, q, L"Notepad", MB_YESNOCANCEL | MB_ICONWARNING);
    if (r == IDCANCEL) return FALSE;
    if (r == IDYES) { SendMessageW(g_main, WM_COMMAND, IDM_SAVE, 0); return !SendMessageW(g_edit, EM_GETMODIFY, 0, 0); }
    return TRUE;
}
static BOOL load_file(const wchar_t *path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    DWORD sz = GetFileSize(f, NULL), rd = 0;
    BYTE *buf = (BYTE*)HeapAlloc(GetProcessHeap(), 0, sz + 4);
    ReadFile(f, buf, sz, &rd, NULL); CloseHandle(f); buf[rd] = buf[rd+1] = buf[rd+2] = buf[rd+3] = 0;
    wchar_t *w;
    if (rd >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) w = (wchar_t*)(buf + 2);           // UTF-16LE
    else {
        int off = (rd >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) ? 3 : 0;
        UINT cp = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (char*)buf + off, rd - off, NULL, 0) || rd == (DWORD)off ? CP_UTF8 : CP_ACP;
        int n = MultiByteToWideChar(cp, 0, (char*)buf + off, rd - off, NULL, 0);
        w = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (n + 1) * 2);
        MultiByteToWideChar(cp, 0, (char*)buf + off, rd - off, w, n); w[n] = 0;
    }
    SetWindowTextW(g_edit, w);
    if (w != (wchar_t*)(buf + 2)) HeapFree(GetProcessHeap(), 0, w);
    HeapFree(GetProcessHeap(), 0, buf);
    lstrcpynW(g_path, path, MAX_PATH);
    SendMessageW(g_edit, EM_SETMODIFY, FALSE, 0); update_title(); update_status();
    return TRUE;
}
static BOOL save_file(const wchar_t *path) {
    int n = GetWindowTextLengthW(g_edit);
    wchar_t *w = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (n + 1) * 2);
    GetWindowTextW(g_edit, w, n + 1);
    int bn = WideCharToMultiByte(CP_UTF8, 0, w, n, NULL, 0, NULL, NULL);
    char *b = (char*)HeapAlloc(GetProcessHeap(), 0, bn + 1);
    WideCharToMultiByte(CP_UTF8, 0, w, n, b, bn, NULL, NULL);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    BOOL ok = FALSE;
    if (f != INVALID_HANDLE_VALUE) { DWORD wr; ok = WriteFile(f, b, bn, &wr, NULL) && wr == (DWORD)bn; CloseHandle(f); }
    HeapFree(GetProcessHeap(), 0, w); HeapFree(GetProcessHeap(), 0, b);
    if (!ok) { MessageBoxW(g_main, L"Could not save the file.", L"Notepad", MB_ICONERROR); return FALSE; }
    lstrcpynW(g_path, path, MAX_PATH); SendMessageW(g_edit, EM_SETMODIFY, FALSE, 0); update_title();
    return TRUE;
}
static BOOL file_dialog(BOOL save, wchar_t *out) {
    OPENFILENAMEW of = { sizeof of };
    of.hwndOwner = g_main; of.lpstrFilter = L"Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    of.lpstrFile = out; of.nMaxFile = MAX_PATH; of.lpstrDefExt = L"txt";
    of.Flags = save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    return save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of);
}
static void apply_font(void) {
    HFONT nf = CreateFontIndirectW(&g_lf);
    SendMessageW(g_edit, WM_SETFONT, (WPARAM)nf, TRUE);
    if (g_font) DeleteObject(g_font); g_font = nf;
}
static LRESULT CALLBACK edit_sub(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    LRESULT r = CallWindowProcW(g_editProc, h, m, wp, lp);
    if (m == WM_KEYUP || m == WM_LBUTTONUP || m == WM_CHAR) update_status();
    return r;
}
static void make_edit(void) {
    wchar_t *text = NULL; int n = 0; BOOL mod = FALSE;
    if (g_edit) { n = GetWindowTextLengthW(g_edit); text = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (n + 1) * 2);
        GetWindowTextW(g_edit, text, n + 1); mod = (BOOL)SendMessageW(g_edit, EM_GETMODIFY, 0, 0); DestroyWindow(g_edit); }
    DWORD st = WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL | (g_wrap ? 0 : WS_HSCROLL | ES_AUTOHSCROLL);
    g_edit = CreateWindowExW(0, L"EDIT", NULL, st, 0, 0, 10, 10, g_main, (HMENU)100, GetModuleHandleW(NULL), NULL);
    SendMessageW(g_edit, EM_SETLIMITTEXT, 0, 0);
    g_editProc = (WNDPROC)SetWindowLongPtrW(g_edit, GWLP_WNDPROC, (LONG_PTR)edit_sub);
    apply_font();
    if (text) { SetWindowTextW(g_edit, text); HeapFree(GetProcessHeap(), 0, text); SendMessageW(g_edit, EM_SETMODIFY, mod, 0); }
    layout(); SetFocus(g_edit);
}
static void find_next(BOOL down) {
    if (!g_findWhat[0]) { SendMessageW(g_main, WM_COMMAND, IDM_FIND, 0); return; }
    int n = GetWindowTextLengthW(g_edit);
    wchar_t *t = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (n + 1) * 2); GetWindowTextW(g_edit, t, n + 1);
    DWORD s = 0, e = 0; SendMessageW(g_edit, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
    int L = lstrlenW(g_findWhat), hit = -1;
    BOOL mc = (g_fr.Flags & FR_MATCHCASE) != 0;
    if (down) { for (int i = e; i + L <= n; i++) if ((mc ? wcsncmp : _wcsnicmp)(t + i, g_findWhat, L) == 0) { hit = i; break; } }
    else { for (int i = (int)s - 1; i >= 0; i--) if (i + L <= n && (mc ? wcsncmp : _wcsnicmp)(t + i, g_findWhat, L) == 0) { hit = i; break; } }
    HeapFree(GetProcessHeap(), 0, t);
    if (hit >= 0) { SendMessageW(g_edit, EM_SETSEL, hit, hit + L); SendMessageW(g_edit, EM_SCROLLCARET, 0, 0); update_status(); }
    else { wchar_t m[320]; wsprintfW(m, L"Cannot find \"%s\"", g_findWhat); MessageBoxW(g_findDlg ? g_findDlg : g_main, m, L"Notepad", MB_ICONINFORMATION); }
}
static HMENU build_menu(void) {
    HMENU bar = CreateMenu(), f = CreatePopupMenu(), e = CreatePopupMenu(), o = CreatePopupMenu(), v = CreatePopupMenu(), h = CreatePopupMenu();
    AppendMenuW(f, 0, IDM_NEW, L"&New\tCtrl+N"); AppendMenuW(f, 0, IDM_OPEN, L"&Open...\tCtrl+O");
    AppendMenuW(f, 0, IDM_SAVE, L"&Save\tCtrl+S"); AppendMenuW(f, 0, IDM_SAVEAS, L"Save &As...");
    AppendMenuW(f, MF_SEPARATOR, 0, NULL); AppendMenuW(f, 0, IDM_EXIT, L"E&xit");
    AppendMenuW(e, 0, IDM_UNDO, L"&Undo\tCtrl+Z"); AppendMenuW(e, MF_SEPARATOR, 0, NULL);
    AppendMenuW(e, 0, IDM_CUT, L"Cu&t\tCtrl+X"); AppendMenuW(e, 0, IDM_COPY, L"&Copy\tCtrl+C");
    AppendMenuW(e, 0, IDM_PASTE, L"&Paste\tCtrl+V"); AppendMenuW(e, 0, IDM_DEL, L"De&lete\tDel");
    AppendMenuW(e, MF_SEPARATOR, 0, NULL); AppendMenuW(e, 0, IDM_FIND, L"&Find...\tCtrl+F");
    AppendMenuW(e, 0, IDM_FINDNEXT, L"Find &Next\tF3"); AppendMenuW(e, MF_SEPARATOR, 0, NULL);
    AppendMenuW(e, 0, IDM_SELALL, L"Select &All\tCtrl+A"); AppendMenuW(e, 0, IDM_TIME, L"Time/&Date\tF5");
    AppendMenuW(o, 0, IDM_WRAP, L"&Word Wrap"); AppendMenuW(o, 0, IDM_FONT, L"&Font...");
    AppendMenuW(v, MF_CHECKED, IDM_STATUS, L"&Status Bar");
    AppendMenuW(h, 0, IDM_ABOUT, L"&About Notepad");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)f, L"&File"); AppendMenuW(bar, MF_POPUP, (UINT_PTR)e, L"&Edit");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)o, L"F&ormat"); AppendMenuW(bar, MF_POPUP, (UINT_PTR)v, L"&View");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)h, L"&Help");
    return bar;
}
static LRESULT CALLBACK wnd_proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    if (m == g_findMsg && g_findMsg) {
        FINDREPLACEW *fr = (FINDREPLACEW*)lp;
        if (fr->Flags & FR_DIALOGTERM) { g_findDlg = NULL; return 0; }
        if (fr->Flags & FR_FINDNEXT) find_next((fr->Flags & FR_DOWN) != 0);
        return 0;
    }
    switch (m) {
    case WM_CREATE:
        g_main = hw;
        g_status = CreateWindowExW(0, STATUSCLASSNAMEW, NULL, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, hw, (HMENU)101, GetModuleHandleW(NULL), NULL);
        make_edit(); update_title(); update_status(); return 0;
    case WM_SIZE: layout(); return 0;
    case WM_SETFOCUS: SetFocus(g_edit); return 0;
    case WM_CLOSE: if (confirm_discard()) DestroyWindow(hw); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    case WM_DROPFILES: { wchar_t p[MAX_PATH]; if (DragQueryFileW((HDROP)wp, 0, p, MAX_PATH) && confirm_discard()) load_file(p); DragFinish((HDROP)wp); return 0; }
    case WM_INITMENUPOPUP:
        CheckMenuItem(GetMenu(hw), IDM_WRAP, g_wrap ? MF_CHECKED : MF_UNCHECKED);
        CheckMenuItem(GetMenu(hw), IDM_STATUS, g_showStatus ? MF_CHECKED : MF_UNCHECKED);
        EnableMenuItem(GetMenu(hw), IDM_UNDO, SendMessageW(g_edit, EM_CANUNDO, 0, 0) ? MF_ENABLED : MF_GRAYED);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == 100 && HIWORD(wp) == EN_CHANGE) { update_title(); return 0; }
        switch (LOWORD(wp)) {
        case IDM_NEW: if (confirm_discard()) { SetWindowTextW(g_edit, L""); g_path[0] = 0; SendMessageW(g_edit, EM_SETMODIFY, FALSE, 0); update_title(); } break;
        case IDM_OPEN: if (confirm_discard()) { wchar_t p[MAX_PATH] = L""; if (file_dialog(FALSE, p)) load_file(p); } break;
        case IDM_SAVE: if (g_path[0]) { save_file(g_path); break; } /* fall through */
        case IDM_SAVEAS: { wchar_t p[MAX_PATH]; lstrcpynW(p, g_path[0] ? g_path : L"*.txt", MAX_PATH); if (file_dialog(TRUE, p)) save_file(p); } break;
        case IDM_EXIT: SendMessageW(hw, WM_CLOSE, 0, 0); break;
        case IDM_UNDO: SendMessageW(g_edit, EM_UNDO, 0, 0); break;
        case IDM_CUT: SendMessageW(g_edit, WM_CUT, 0, 0); break;
        case IDM_COPY: SendMessageW(g_edit, WM_COPY, 0, 0); break;
        case IDM_PASTE: SendMessageW(g_edit, WM_PASTE, 0, 0); break;
        case IDM_DEL: SendMessageW(g_edit, WM_CLEAR, 0, 0); break;
        case IDM_SELALL: SendMessageW(g_edit, EM_SETSEL, 0, -1); break;
        case IDM_TIME: { SYSTEMTIME st; GetLocalTime(&st); wchar_t a[64], b[64], c[140];
            GetTimeFormatEx(NULL, TIME_NOSECONDS, &st, NULL, a, 64); GetDateFormatEx(NULL, DATE_SHORTDATE, &st, NULL, b, 64, NULL);
            wsprintfW(c, L"%s %s", a, b); SendMessageW(g_edit, EM_REPLACESEL, TRUE, (LPARAM)c); } break;
        case IDM_FIND:
            if (g_findDlg) { SetFocus(g_findDlg); break; }
            ZeroMemory(&g_fr, sizeof g_fr); g_fr.lStructSize = sizeof g_fr; g_fr.hwndOwner = hw;
            g_fr.lpstrFindWhat = g_findWhat; g_fr.wFindWhatLen = 256; g_fr.Flags = FR_DOWN;
            g_findDlg = FindTextW(&g_fr); break;
        case IDM_FINDNEXT: find_next(TRUE); break;
        case IDM_WRAP: g_wrap = !g_wrap; make_edit(); break;
        case IDM_FONT: { CHOOSEFONTW cf = { sizeof cf }; cf.hwndOwner = hw; cf.lpLogFont = &g_lf;
            cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT; if (ChooseFontW(&cf)) apply_font(); } break;
        case IDM_STATUS: g_showStatus = !g_showStatus; ShowWindow(g_status, g_showStatus ? SW_SHOW : SW_HIDE); layout(); break;
        case IDM_ABOUT: MessageBoxW(hw, L"Notepad\n\nWindows 11's notepad.exe is just a link to the Store these days,\n"
                                      L"so the 500MB edition got its own. About 20KB.", L"About Notepad", MB_ICONINFORMATION); break;
        }
        return 0;
    }
    return DefWindowProcW(hw, m, wp, lp);
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, PWSTR cmd, int show) {
    (void)hp;
    INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_BAR_CLASSES }; InitCommonControlsEx(&ic);
    SetProcessDPIAware();
    g_findMsg = RegisterWindowMessageW(FINDMSGSTRINGW);
    ZeroMemory(&g_lf, sizeof g_lf); g_lf.lfHeight = -15; lstrcpyW(g_lf.lfFaceName, L"Consolas"); g_lf.lfCharSet = DEFAULT_CHARSET;
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = wnd_proc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.lpszClassName = L"Notepad";
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    RegisterClassW(&wc);
    HWND hw = CreateWindowExW(WS_EX_ACCEPTFILES, L"Notepad", L"Notepad", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 760, 520,
                              NULL, build_menu(), hi, NULL);
    ShowWindow(hw, show); UpdateWindow(hw);
    // command line: optional file name (quotes allowed)
    if (cmd && *cmd) {
        wchar_t p[MAX_PATH]; lstrcpynW(p, cmd, MAX_PATH);
        wchar_t *s = p; while (*s == L' ') s++;
        if (*s == L'"') { s++; wchar_t *q = wcschr(s, L'"'); if (q) *q = 0; }
        if (*s && !load_file(s)) lstrcpynW(g_path, s, MAX_PATH), update_title();
    }
    ACCEL acc[] = { {FCONTROL|FVIRTKEY,'N',IDM_NEW}, {FCONTROL|FVIRTKEY,'O',IDM_OPEN}, {FCONTROL|FVIRTKEY,'S',IDM_SAVE},
                    {FCONTROL|FVIRTKEY,'F',IDM_FIND}, {FVIRTKEY,VK_F3,IDM_FINDNEXT}, {FVIRTKEY,VK_F5,IDM_TIME},
                    {FCONTROL|FVIRTKEY,'A',IDM_SELALL} };
    HACCEL ha = CreateAcceleratorTableW(acc, sizeof acc / sizeof acc[0]);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (g_findDlg && IsDialogMessageW(g_findDlg, &msg)) continue;
        if (!TranslateAcceleratorW(hw, ha, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    return 0;
}
