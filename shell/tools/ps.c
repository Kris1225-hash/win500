#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
int wmain(void){
  HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); PROCESSENTRY32W e; e.dwSize=sizeof e;
  if(s==INVALID_HANDLE_VALUE) return 1;
  for(BOOL ok=Process32FirstW(s,&e);ok;ok=Process32NextW(s,&e)){
    DWORD sid=0; ProcessIdToSessionId(e.th32ProcessID,&sid);
    wprintf(L"%6lu %6lu s%lu %ls\n",e.th32ProcessID,e.th32ParentProcessID,sid,e.szExeFile);
  }
  CloseHandle(s); return 0;
}
