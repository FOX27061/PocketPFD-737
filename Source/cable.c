/* Optional, user-started Android bridge. No service, download or driver
   installation. Only a chosen local adb.exe on a single USB transport.
   No shell, device file access, screenshots, or persistent identifiers. */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0602
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <winhttp.h>
#include <wchar.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#define TITLE L"PocketPFD 737  ·  Android USB"
#define PATH_SIZE 32768

static bool is_pocket(const char *p){
    return p&&strstr(p,"{\"version\":\"4.")==p&&strstr(p,"\"source\":\"panel\"")&&
           strstr(p,"\"displays\":27")&&strstr(p,"\"family\":");
}
static bool matches(HINTERNET session,int port){
    bool ok=false;
    HINTERNET c=WinHttpConnect(session,L"127.0.0.1",(INTERNET_PORT)port,0);
    if(!c)return false;
    HINTERNET req=WinHttpOpenRequest(c,L"GET",L"/status",NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0);
    if(req){
        DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
        DWORD code=0,n=sizeof code;
        if(WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable)&&
           WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)&&
           WinHttpReceiveResponse(req,NULL)&&
           WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX,&code,&n,WINHTTP_NO_HEADER_INDEX)&&code==200){
            char tmp[768]={0};DWORD done=0,count=0;
            while(done<sizeof tmp-1&&WinHttpReadData(req,tmp+done,(DWORD)sizeof tmp-1-done,&count)&&count)done+=count;
            ok=is_pocket(tmp);
        }
        WinHttpCloseHandle(req);
    }
    WinHttpCloseHandle(c);
    return ok;
}
static int get_port(void){
    HINTERNET s=WinHttpOpen(L"PocketPFD-USB/4.2",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,
                            WINHTTP_NO_PROXY_BYPASS,0);
    if(!s)return 0;
    WinHttpSetTimeouts(s,500,380,650,700);
    int result=0;
    for(int i=7371;i<=7379;i++)if(matches(s,i)){result=i;break;}
    WinHttpCloseHandle(s);
    return result;
}
static bool build_line(wchar_t *line,size_t n,const wchar_t *exe,int port,bool remove){
    if(!line||!exe||port<7371||port>7379||wcslen(exe)>PATH_SIZE-96||wcspbrk(exe,L"\"\r\n"))return false;
    const wchar_t *base=wcsrchr(exe,L'\\');
    if(!base||_wcsicmp(base+1,L"adb.exe")||exe[0]==L'\\'||exe[1]!=L':')return false;
    int used=remove?swprintf(line,n,L"\"%ls\" -d reverse --remove tcp:%d",exe,port):
             swprintf(line,n,L"\"%ls\" -d reverse --no-rebind tcp:%d tcp:%d",exe,port,port);
    return used>0&&(size_t)used<n;
}
#ifndef TEST_CABLE
static bool reverse_port(const wchar_t *exe,int port,bool remove){
    wchar_t args[PATH_SIZE];
    if(!build_line(args,PATH_SIZE,exe,port,remove))return false;
    wchar_t folder[PATH_SIZE];wcscpy(folder,exe);*wcsrchr(folder,L'\\')=0;
    STARTUPINFOW startup={0};startup.cb=sizeof startup;
    startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;
    PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(exe,args,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,folder,&startup,&pi))return false;
    CloseHandle(pi.hThread);
    DWORD result=1;
    if(WaitForSingleObject(pi.hProcess,INFINITE)==WAIT_OBJECT_0)GetExitCodeProcess(pi.hProcess,&result);
    CloseHandle(pi.hProcess);return result==0;
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,PWSTR cmd,int visible){
    (void)instance;(void)previous;(void)cmd;(void)visible;
    int port=get_port();
    if(!port){
        MessageBoxW(NULL,L"请先启动 X-Plane 12 并确认 PocketPFD 正在共享，再打开本工具。",TITLE,MB_ICONINFORMATION);
        return 1;
    }
    int go=MessageBoxW(NULL,
      L"仅供需要免热点直连的安卓设备使用。\n\n"
      L"普通 USB 网络共享无需运行本工具。也可在模拟器中选 Connect by USB cable (QR)。\n\n"
      L"直连请用数据线接入一台安卓设备，开启 USB 调试，仅授权你信任的电脑。下一步请选择 Google 官方平台工具里的 adb.exe。\n\n"
      L"连接期间该设备可操作模拟器。确认要在本次连接中转发 PocketPFD 端口吗？",TITLE,
      MB_OKCANCEL|MB_DEFBUTTON2|MB_ICONINFORMATION);
    if(go!=IDOK)return 0;
    wchar_t path[PATH_SIZE]={0};
    OPENFILENAMEW dlg={0};dlg.lStructSize=sizeof dlg;dlg.lpstrFile=path;dlg.nMaxFile=PATH_SIZE;
    dlg.lpstrTitle=L"选择已安装的 Google Android SDK Platform-Tools 中的 adb.exe";
    dlg.lpstrFilter=L"Android Debug Bridge (adb.exe)\0adb.exe\0\0";
    dlg.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(!GetOpenFileNameW(&dlg))return 0;
    if(port!=get_port()||!reverse_port(path,port,false)){
        MessageBoxW(NULL,L"没有建立新连接。请检查数据线、USB 驱动和手机上的调试授权，仅连接一台设备。\n\n"
            L"如果已经开着连接窗口，继续使用原窗口即可，本工具不会覆盖其他映射。",TITLE,MB_ICONWARNING);
        return 2;
    }
    wchar_t info[680];
    swprintf(info,680,L"已建立 USB 直连。在安卓设备浏览器打开\n\n"
        L"http://127.0.0.1:%d/\n\n"
        L"请保留本窗口，使用期间不要更换设备。可直接操作 EFB、FMC 和 MCP，无需扫码。\n\n"
        L"结束使用时先点“确定”撤销本次转发，再拔线。不再需要调试时可以在手机上关闭。",port);
    MessageBoxW(NULL,info,TITLE,MB_OK|MB_ICONINFORMATION);
    if(!reverse_port(path,port,true)){
        MessageBoxW(NULL,L"未确认转发已撤销。请断开 USB 数据线并关闭手机的 USB 调试。",TITLE,MB_ICONINFORMATION);
        return 3;
    }
    return 0;
}
#else
/* This executable never starts another process or contacts a USB device. */
int main(void){
    wchar_t cmd[512];const wchar_t *p=L"C:\\Program Files\\platform-tools\\adb.exe";
    if(!build_line(cmd,512,p,7371,false)||wcscmp(cmd,L"\"C:\\Program Files\\platform-tools\\adb.exe\" -d reverse --no-rebind tcp:7371 tcp:7371"))return 2;
    if(!build_line(cmd,512,p,7379,true)||!wcsstr(cmd,L" -d reverse --remove tcp:7379"))return 3;
    if(build_line(cmd,512,p,7380,false)||build_line(cmd,512,L"C:\\other.exe",7372,false)||
       build_line(cmd,512,L"\\\\bad\\adb.exe",7371,false)||is_pocket("HTTP/1.1 200 OK"))return 4;
    int port=get_port();printf("Android USB command validation passed. Local PocketPFD port: %d\n",port);
    return port?0:5;
}
#endif
