/* regdel.exe LISTFILE : delete registry key trees (HKLM\... per line, UTF-8/ASCII) ignoring ACLs via SeRestore/SeBackup */
#include <windows.h>
#include <stdio.h>
typedef LONG (NTAPI *NtDeleteKey_t)(HANDLE);
static NtDeleteKey_t pNtDeleteKey;
static void priv(const wchar_t *n){ HANDLE t; TOKEN_PRIVILEGES tp={1}; OpenProcessToken(GetCurrentProcess(),TOKEN_ADJUST_PRIVILEGES,&t);
  LookupPrivilegeValueW(NULL,n,&tp.Privileges[0].Luid); tp.Privileges[0].Attributes=SE_PRIVILEGE_ENABLED; AdjustTokenPrivileges(t,FALSE,&tp,0,NULL,NULL); CloseHandle(t);}
static int deltree(HKEY root,const wchar_t *path){
  HKEY k; DWORD disp;
  if(RegCreateKeyExW(root,path,0,NULL,REG_OPTION_BACKUP_RESTORE,KEY_ALL_ACCESS|DELETE,NULL,&k,&disp)!=ERROR_SUCCESS) return 0;
  if(disp==REG_CREATED_NEW_KEY){ pNtDeleteKey(k); RegCloseKey(k); return 0; }
  wchar_t name[512]; int n=0;
  for(;;){ DWORD len=512; if(RegEnumKeyExW(k,0,name,&len,NULL,NULL,NULL,NULL)!=ERROR_SUCCESS) break;
    wchar_t sub[4096]; wsprintfW(sub,L"%s\\%s",path,name); int r=deltree(root,sub); if(!r) { /* avoid infinite loop */ HKEY c; if(RegCreateKeyExW(root,sub,0,NULL,REG_OPTION_BACKUP_RESTORE,KEY_ALL_ACCESS|DELETE,NULL,&c,&disp)==0){ pNtDeleteKey(c); RegCloseKey(c);} break; } n+=r; }
  LONG s=pNtDeleteKey(k); RegCloseKey(k); return s==0 ? n+1 : n;
}
int wmain(int argc,wchar_t**argv){
  if(argc<2) return 1;
  pNtDeleteKey=(NtDeleteKey_t)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtDeleteKey");
  priv(L"SeRestorePrivilege"); priv(L"SeBackupPrivilege"); priv(L"SeTakeOwnershipPrivilege");
  FILE *f=_wfopen(argv[1],L"r"); if(!f) return 2; char line[4096]; long keys=0,ok=0,fail=0;
  while(fgets(line,sizeof line,f)){ size_t L=strlen(line); while(L&&(line[L-1]=='\n'||line[L-1]=='\r')) line[--L]=0; if(!L) continue;
    wchar_t w[4096]; MultiByteToWideChar(CP_UTF8,0,line,-1,w,4096); HKEY root=HKEY_LOCAL_MACHINE; wchar_t *p=w;
    if(!_wcsnicmp(p,L"HKEY_LOCAL_MACHINE\\",19)) p+=19; else if(!_wcsnicmp(p,L"HKLM\\",5)) p+=5; else continue;
    int r=deltree(root,p); keys+=r; if(r) ok++; else fail++; }
  fclose(f); printf("regdel: %ld trees deleted, %ld failed/missing, %ld keys\n",ok,fail,keys); return 0;
}
