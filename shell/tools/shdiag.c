#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdio.h>
static FILE *L;
#define LOG(...) do{fprintf(L,__VA_ARGS__);fprintf(L,"\n");fflush(L);}while(0)
static void tryview(HWND hw, const KNOWNFOLDERID *id, const char *name){
    PIDLIST_ABSOLUTE p=NULL; HRESULT hr=SHGetKnownFolderIDList(id,0,NULL,&p); LOG("%s: idlist %08lx",name,hr); if(FAILED(hr)) return;
    IShellFolder *d=NULL,*f=NULL; SHGetDesktopFolder(&d);
    hr=IShellFolder_BindToObject(d,(PCUIDLIST_RELATIVE)p,NULL,&IID_IShellFolder,(void**)&f); LOG("%s: bind %08lx",name,hr);
    if(SUCCEEDED(hr)){ IShellView *v=NULL; hr=IShellFolder_CreateViewObject(f,hw,&IID_IShellView,(void**)&v); LOG("%s: CreateViewObject %08lx",name,hr);
        if(SUCCEEDED(hr)){ FOLDERSETTINGS fs={FVM_DETAILS,0}; RECT rc={0,0,400,300}; HWND vw=NULL;
            hr=IShellView_CreateViewWindow(v,NULL,&fs,NULL,&rc,&vw); LOG("%s: CreateViewWindow %08lx hwnd=%p",name,hr,vw); IShellView_Release(v);} 
        IShellFolder_Release(f);}
    IShellFolder_Release(d); CoTaskMemFree(p);
}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE pi,PWSTR c,int s){
    L=fopen("C:\\Users\\Public\\shdiag.log","w"); if(!L) return 2; HRESULT hr=OleInitialize(NULL); LOG("OleInitialize %08lx",hr);
    HWND hw=CreateWindowExW(0,L"STATIC",L"diag",WS_OVERLAPPEDWINDOW|WS_VISIBLE,0,0,600,400,NULL,NULL,hi,NULL);
    tryview(hw,&FOLDERID_ComputerFolder,"Computer"); tryview(hw,&FOLDERID_Documents,"Documents"); tryview(hw,&FOLDERID_Windows,"WindowsDir");
    IExplorerBrowser *eb=NULL; hr=CoCreateInstance(&CLSID_ExplorerBrowser,NULL,CLSCTX_INPROC_SERVER,&IID_IExplorerBrowser,(void**)&eb); LOG("EB create %08lx",hr);
    if(SUCCEEDED(hr)){ RECT rc={0,0,600,400}; FOLDERSETTINGS fs={FVM_DETAILS,0}; hr=IExplorerBrowser_Initialize(eb,hw,&rc,&fs); LOG("EB init %08lx",hr);
        PIDLIST_ABSOLUTE p=NULL; SHGetKnownFolderIDList(&FOLDERID_Documents,0,NULL,&p);
        hr=IExplorerBrowser_BrowseToIDList(eb,p,SBSP_ABSOLUTE); LOG("EB browse Documents %08lx",hr);
        IExplorerBrowser_SetOptions(eb,0); }
    /* a few classes DefView likely needs */
    static const struct { const char *n; CLSID c; } cls[]={
      {"FolderView/DefView items",{0x1820fed0,0x473e,0x11d0,{0xa9,0x6c,0x00,0xc0,0x4f,0xd7,0x05,0xa2}}},
      {"PropertySystem",{0xb8967f85,0x58ae,0x4f46,{0x9f,0xb2,0x5d,0x79,0x04,0x79,0x8f,0x4b}}},
    };
    for(unsigned i=0;i<sizeof cls/sizeof*cls;i++){ IUnknown *u=NULL; hr=CoCreateInstance(&cls[i].c,NULL,CLSCTX_ALL,&IID_IUnknown,(void**)&u); LOG("CoCreate %s %08lx",cls[i].n,hr); if(u) IUnknown_Release(u);}
    MSG m; DWORD t=GetTickCount(); while(GetTickCount()-t<1500){ while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);} Sleep(20);} 
    LOG("done"); fclose(L); return 0;
}
