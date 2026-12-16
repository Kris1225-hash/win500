# w5shell apps: plain Win32 C, built with mingw-w64 on Linux.
#   make ICONS=dir-with-.ico-files [OUT=build]
# icons come from the bench's own Windows files (builder/lib/geticons.py), they are not in this repo.
CC      = x86_64-w64-mingw32-gcc
WINDRES = x86_64-w64-mingw32-windres
CFLAGS  = -municode -Os -s -Wall
OUT    ?= build
ICONS  ?= $(OUT)
GUI     = w5shell explorer notepad taskmgr control winver
TOOLS   = regdel ps du fsx gai shdiag

all: $(GUI:%=$(OUT)/%.exe) $(TOOLS:%=$(OUT)/%.exe)

$(OUT):
	mkdir -p $@

# resources: icon + manifest (common controls v6, dpi aware; taskmgr asks for highestAvailable)
$(OUT)/%.rc: | $(OUT)
	printf '1 ICON "$*.ico"\n1 24 "%s"\n' $(if $(filter taskmgr,$*),taskmgr.manifest,notepad.manifest) > $@
$(OUT)/%.res: $(OUT)/%.rc
	$(WINDRES) -I$(ICONS) -I. $< -O coff -o $@

LIBS_w5shell  = -lgdi32 -lmsimg32 -ldwmapi -lshell32 -luser32 -ladvapi32 -lole32 -luuid
LIBS_explorer = -lole32 -lshell32 -lshlwapi -lcomctl32 -lgdi32 -lmsimg32 -luser32 -luuid
LIBS_notepad  = -lcomdlg32 -lcomctl32 -lshell32 -lgdi32 -luser32
LIBS_taskmgr  = -lcomctl32 -lshell32 -lgdi32 -luser32 -lpsapi
LIBS_control  = -lcomctl32 -lshell32 -lgdi32 -luser32 -lmsimg32
LIBS_winver   = -lgdi32 -lmsimg32 -luser32 -ladvapi32

$(OUT)/w5shell.exe: w5shell.c | $(OUT)
	$(CC) $(CFLAGS) -mwindows -o $@ $< $(LIBS_w5shell)
$(OUT)/explorer.exe $(OUT)/notepad.exe $(OUT)/taskmgr.exe $(OUT)/control.exe $(OUT)/winver.exe: $(OUT)/%.exe: %.c $(OUT)/%.res
	$(CC) $(CFLAGS) -mwindows -o $@ $^ $(LIBS_$*)

# console tools (regdel is used by the builder; the rest are debugging aids)
LIBS_regdel = -ladvapi32
LIBS_gai    = -lws2_32 -ldnsapi
LIBS_shdiag = -lole32 -lshell32 -luuid
$(OUT)/regdel.exe $(OUT)/ps.exe $(OUT)/du.exe $(OUT)/fsx.exe $(OUT)/gai.exe: $(OUT)/%.exe: tools/%.c | $(OUT)
	$(CC) $(CFLAGS) -mconsole -o $@ $< $(LIBS_$*)
$(OUT)/shdiag.exe: tools/shdiag.c | $(OUT)
	$(CC) $(CFLAGS) -mwindows -o $@ $< $(LIBS_shdiag)

clean:
	rm -rf $(OUT)
.PHONY: all clean
