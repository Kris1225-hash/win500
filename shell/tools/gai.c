#include <winsock2.h>
#include <ws2tcpip.h>
#include <windns.h>
#include <stdio.h>
int wmain(int c,wchar_t**v){ const wchar_t*n=c>1?v[1]:L"one.one.one.one"; WSADATA w; int r=WSAStartup(MAKEWORD(2,2),&w); wprintf(L"WSAStartup %d\n",r);
  PDNS_RECORDW rec=NULL; DNS_STATUS ds=DnsQuery_W(n,DNS_TYPE_A,DNS_QUERY_STANDARD,NULL,&rec,NULL); wprintf(L"DnsQuery_W A: %ld\n",ds); if(rec) DnsRecordListFree(rec,DnsFreeRecordList);
  ADDRINFOW h={0},*res=NULL; h.ai_family=AF_UNSPEC; int g=GetAddrInfoW(n,NULL,&h,&res); wprintf(L"GetAddrInfoW: %d (WSAGetLastError %d)\n",g,WSAGetLastError());
  for(ADDRINFOW*p=res;p;p=p->ai_next){ wchar_t s[64]; DWORD l=64; WSAAddressToStringW(p->ai_addr,(DWORD)p->ai_addrlen,NULL,s,&l); wprintf(L"  %ls\n",s);} 
  h.ai_family=AF_INET; g=GetAddrInfoW(n,NULL,&h,&res); wprintf(L"GetAddrInfoW(AF_INET): %d\n",g);
  g=GetAddrInfoW(L"localhost",NULL,&h,&res); wprintf(L"GetAddrInfoW(localhost): %d\n",g); return 0; }
