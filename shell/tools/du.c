#include <windows.h>
#include <stdio.h>
typedef struct { ULONGLONG s; wchar_t p[300]; } E; static E top[40]; static ULONGLONG total, nfiles;
static void add(ULONGLONG s,const wchar_t*p){ int i; for(i=0;i<40&&top[i].s>=s;i++); if(i==40) return; memmove(&top[i+1],&top[i],sizeof(E)*(39-i)); top[i].s=s; lstrcpynW(top[i].p,p,300); }
static void walk(const wchar_t *d){ wchar_t q[1024]; wsprintfW(q,L"%s\\*",d); WIN32_FIND_DATAW f; HANDLE h=FindFirstFileExW(q,FindExInfoBasic,&f,FindExSearchNameMatch,NULL,0); if(h==INVALID_HANDLE_VALUE) return;
  do{ if(!lstrcmpW(f.cFileName,L".")||!lstrcmpW(f.cFileName,L"..")) continue; wchar_t p[1024]; wsprintfW(p,L"%s\\%s",d,f.cFileName);
      if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){ if(!(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) walk(p); }
      else { ULONGLONG s=((ULONGLONG)f.nFileSizeHigh<<32)|f.nFileSizeLow; total+=s; nfiles++; add(s,p);} }while(FindNextFileW(h,&f)); FindClose(h); }
int wmain(void){ ULARGE_INTEGER fa,tb,tf; GetDiskFreeSpaceExW(L"C:\\",&fa,&tb,&tf); walk(L"C:");
  wprintf(L"volume %.1f MB, free %.1f MB, used %.1f MB; files %llu = %.1f MB\n",tb.QuadPart/1e6,tf.QuadPart/1e6,(tb.QuadPart-tf.QuadPart)/1e6,nfiles,total/1e6);
  for(int i=0;i<25;i++) wprintf(L"%8.2f %s\n",top[i].s/1e6,top[i].p); return 0; }
