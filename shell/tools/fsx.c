#include <windows.h>
#include <winternl.h>
#include <stdio.h>
typedef struct { ULONGLONG ActualTotal, ActualAvailable, ActualPoolUnavailable, CallerTotal, CallerAvailable, CallerPoolUnavailable, Used, TotalReserved, VolumeStorageReserve, AvailableCommitted, PoolAvailable; ULONG SectorsPerAU, BytesPerSector; } FSX;
typedef NTSTATUS (NTAPI *QV)(HANDLE,PIO_STATUS_BLOCK,PVOID,ULONG,ULONG);
int wmain(void){ HANDLE h=CreateFileW(L"C:\\",0,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,NULL);
  QV q=(QV)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryVolumeInformationFile"); FSX x={0}; IO_STATUS_BLOCK io;
  NTSTATUS s=q(h,&io,&x,sizeof x,14 /*FileFsFullSizeInformationEx*/); double au=(double)x.SectorsPerAU*x.BytesPerSector/1e6;
  wprintf(L"status %08lx AU=%.0f\n actual total %.1f avail %.1f poolUnavail %.1f MB\n caller total %.1f avail %.1f\n used %.1f MB  totalReserved %.1f MB  volumeStorageReserve %.1f MB  availCommitted %.1f  poolAvail %.1f\n",
    s,au*1e6,x.ActualTotal*au,x.ActualAvailable*au,x.ActualPoolUnavailable*au,x.CallerTotal*au,x.CallerAvailable*au,x.Used*au,x.TotalReserved*au,x.VolumeStorageReserve*au,x.AvailableCommitted*au,x.PoolAvailable*au);
  return 0; }
