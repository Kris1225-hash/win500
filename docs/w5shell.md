# The w5 apps

The Windows 11 shell can't live in 500 MB. Start, the taskbar and the explorer window frame
are XAML/AppX, and every one of them drags in tens of megabytes. These are the
replacements. All plain Win32 C, built with mingw-w64 on Linux (`shell/Makefile`), no C++
runtime, no XAML, no AppX. Icons come out of the bench's own Windows files at build time
(`builder/lib/geticons.py`), so the repo doesn't contain Microsoft artwork.

```
make -C shell ICONS=/path/with/icos OUT=build     # or just: win500 shell
```

## w5shell.exe (37 KB) - the shell

Set as `Winlogon\Shell`, so it starts instead of explorer.exe.

- desktop window with wallpaper, show-desktop strip
- **superbar**: Win7-style glass bar with the orb, icon-only task buttons (click to
  activate/minimize), tray clock
- **start menu**: Win7 two-column layout drawn as a per-pixel-alpha layered window, with a
  search box ("Search programs and files"). Left column: Command Prompt, Windows Explorer,
  Notepad, Task Manager, Registry Editor, All Programs; right column: user, Documents,
  Pictures, Music, Downloads, Computer, Control Panel, Devices and Printers; Shut down with
  Restart / Log off next to it
- desktop context menu: Refresh, Screen resolution, Open Command Prompt / Windows Explorer
- keys: **Win** opens start, **Win+R** Run, **Win+E** explorer, **Win+D/M** minimize all,
  **Win+Pause** Control Panel, **Ctrl+Shift+Esc** Task Manager. **Win+L** does nothing:
  there's no lock screen in this image.
- tracks windows via `RegisterShellHookWindow`, so `HSHELL_WINDOWCREATED/DESTROYED/ACTIVATED`
  keep the task buttons in sync

Its window classes aren't called `Progman`/`Shell_TrayWnd` on purpose. Pieces of shell32
that find those classes try to talk to a Win11 taskbar that isn't there.

## explorer.exe (77 KB) - the file manager

Replaces `C:\Windows\explorer.exe`. It's a Win7-style frame (round back/forward buttons,
address bar, search box) around shell32's own **`IExplorerBrowser`**. Everything inside the
frame is the real thing: DefView, the command bar, the navigation pane, Quick Access,
context menus, drag and drop, copy dialogs.

- folders open **in the same window**: the `Folder\shell\opennewwindow` verb is pointed at it,
  and navigation stays in-frame
- navigation errors are retried once after a second, then shown as a message box with the
  HRESULT and its text. A blank window used to be the only symptom when a shell DLL was missing.
- the Win11 explorer.exe can't be used here: without AppX deployment services it never
  opens a window, and with them its title bar (a XAML island) is still missing

## Taskmgr.exe (58 KB)

Windows 7 layout: an Applications tab (top-level windows, switch to / end task / create new
task), a Processes tab (toolhelp snapshot: image name, PID, CPU), and a Performance tab with
CPU usage history. Asks for
`highestAvailable`, so it can see and end everything. Scrolling keeps its position across
refreshes (the first version jumped to the top every second).

## notepad.exe (56 KB)

Edit control based Notepad: new, open, save, save as, undo, cut/copy/paste/delete, find,
select all, word wrap, font, status bar. Installed as both `C:\Windows\notepad.exe` and `System32\notepad.exe`.

## control.exe (50 KB) - Control Panel

Enumerates the `.cpl` applets that survived (date/time, display, mouse/keyboard, network
connections, power options, system, region, phone and modem, Bluetooth) and launches
them. `control sysdm.cpl` style command lines work too.

## winver.exe (25 KB)

The About box. The real winver is a XAML app now. Reads the version, build and UBR from the
registry, plus the registered owner.

## tools/

| tool | what |
|---|---|
| `regdel.exe` | recursive registry delete that ignores ACLs (SeBackup/SeRestore + `REG_OPTION_BACKUP_RESTORE` + `NtDeleteKey`). Reads a list of keys. **The builder uses this** for the ~125,000 dead keys. |
| `ps.exe` | process list via toolhelp (there's no tasklist/WMI in the image) |
| `du.exe` | top 25 biggest files on C: |
| `fsx.exe` | `FileFsFullSizeInformationEx`: what NTFS really counts as used/free/reserved |
| `gai.exe` | `DnsQuery_W` vs `getaddrinfo`, to tell "DNS works" from "nslookup works" |
| `shdiag.exe` | logs shell view creation HRESULTs to `C:\Users\Public\shdiag.log` (for a blank explorer) |
