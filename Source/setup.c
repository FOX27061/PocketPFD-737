#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0602
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <stdio.h>
#include <wchar.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "payload.inc"

#define CAP 2048
#define TITLE L"PocketPFD 737  ·  安装"
#define SUB L"\\Resources\\plugins\\PocketPFD"
#define ARCH L"\\win_x64"
#define PRODUCT ARCH L"\\PocketPFD.xpl"
typedef struct {WCHAR root[CAP],base[CAP],arch[CAP],file[CAP],backup[CAP];bool exists;} Plan;
enum Result { OK=0, SAME, EMPTY, BADPATH, WRONG_SIM, WRONG_VERSION, COLLISION, MAKE_DIR, WRITE_FAIL, BACKUP_FAIL, SWAP_FAIL, MISMATCH };
static DWORD why;
static bool regular(const WCHAR *p) {
    DWORD a=GetFileAttributesW(p);
    return a!=INVALID_FILE_ATTRIBUTES && !(a&FILE_ATTRIBUTE_DIRECTORY);
}
static bool directory(const WCHAR *p) {
    DWORD a=GetFileAttributesW(p);
    return a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY);
}
static bool safe_dir(const WCHAR *p) {
    DWORD a=GetFileAttributesW(p);
    return a==INVALID_FILE_ATTRIBUTES || ((a&FILE_ATTRIBUTE_DIRECTORY) && !(a&FILE_ATTRIBUTE_REPARSE_POINT));
}
static bool is_same(const WCHAR *file) {
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size;
    bool ok=GetFileSizeEx(h,&size) && size.QuadPart==(LONGLONG)sizeof PLUGIN_FILE;
    DWORD done=0;
    while(ok && done<sizeof PLUGIN_FILE){
        unsigned char buf[8192];
        DWORD n=0,need=(DWORD)sizeof PLUGIN_FILE-done;
        if(need>sizeof buf)need=sizeof buf;
        ok=ReadFile(h,buf,need,&n,NULL)&&n==need&&!memcmp(buf,PLUGIN_FILE+done,n);
        done+=n;
    }
    CloseHandle(h);return ok;
}
static unsigned file_major(const WCHAR *file) {
    DWORD ignored=0,n=GetFileVersionInfoSizeW(file,&ignored);
    if(!n||n>8*1024*1024)return 0;
    void *info=malloc(n);if(!info)return 0;
    unsigned result=0;UINT bytes=0;VS_FIXEDFILEINFO *f=NULL;
    if(GetFileVersionInfoW(file,0,n,info) && VerQueryValueW(info,L"\\",(void**)&f,&bytes) &&
       bytes>=sizeof(*f)&&f->dwSignature==0xFEEF04BD)
        result=HIWORD(f->dwFileVersionMS);
    free(info);return result;
}
static enum Result prepare(Plan *p,const WCHAR *input) {
    memset(p,0,sizeof *p);
    why=0;
    while(*input==L'"'||*input==L' '||*input==L'\t')++input;
    size_t n=wcslen(input);
    while(n && (input[n-1]==L' '||input[n-1]==L'\t'||input[n-1]==L'"'||input[n-1]==L'\r'||input[n-1]==L'\n'))--n;
    if(!n)return EMPTY;
    if(n>=CAP-160)return BADPATH;
    WCHAR buf[CAP];wmemcpy(buf,input,n);buf[n]=0;
    for(size_t i=0;i<n;i++)if(buf[i]=='/')buf[i]='\\';
    DWORD len=GetFullPathNameW(buf,CAP,p->root,NULL);
    if(!len || len>=CAP-160)return BADPATH;
    if(len>=12&&!_wcsicmp(p->root+len-12,L"\\X-Plane.exe"))len-=12;
    while(len&&p->root[len-1]=='\\')--len;
    if(len<2)return BADPATH;
    p->root[len]=0;
    swprintf(buf,CAP,L"%ls\\X-Plane.exe",p->root);
    if(!regular(buf))return WRONG_SIM;
    unsigned major=file_major(buf);
    if(major>=7&&major<=11)return WRONG_VERSION;
    swprintf(buf,CAP,L"%ls\\Resources\\plugins",p->root);
    if(!directory(buf))return WRONG_SIM;
    swprintf(buf,CAP,L"%ls\\Resources\\plugins\\XPLM_64.dll",p->root);
    if(!regular(buf))return WRONG_SIM;
    swprintf(p->base,CAP,L"%ls" SUB,p->root);
    swprintf(p->arch,CAP,L"%ls" ARCH,p->base);
    swprintf(p->file,CAP,L"%ls" PRODUCT,p->base);
    if(!safe_dir(p->base)||!safe_dir(p->arch))return COLLISION;
    DWORD attr=GetFileAttributesW(p->file);
    if(attr!=INVALID_FILE_ATTRIBUTES){
        if(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return COLLISION;
        p->exists=true;
        if(is_same(p->file))return SAME;
    }
    return OK;
}
static enum Result install(Plan *p) {
    if(!directory(p->base)&&!CreateDirectoryW(p->base,NULL)){why=GetLastError();return MAKE_DIR;}
    if(!directory(p->arch)&&!CreateDirectoryW(p->arch,NULL)){why=GetLastError();return MAKE_DIR;}
    if(!safe_dir(p->base)||!safe_dir(p->arch))return COLLISION;
    WCHAR tmp[CAP];
    swprintf(tmp,CAP,L"%ls\\PocketPFD-%lu-%llu.tmp",p->arch,(unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64());
    HANDLE h=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE){why=GetLastError();return WRITE_FAIL;}
    DWORD n=0;
    bool ok=WriteFile(h,PLUGIN_FILE,(DWORD)sizeof PLUGIN_FILE,&n,NULL) && n==sizeof PLUGIN_FILE && FlushFileBuffers(h);
    why=ok?0:GetLastError();
    CloseHandle(h);
    if(!ok){DeleteFileW(tmp);return WRITE_FAIL;}
    if(!is_same(tmp)){DeleteFileW(tmp);return MISMATCH;}
    if(p->exists){
        SYSTEMTIME now;GetLocalTime(&now);
        swprintf(p->backup,CAP,L"%ls.%04d%02d%02d-%02d%02d%02d-%03d.bak",p->file,(int)now.wYear,(int)now.wMonth,(int)now.wDay,
            (int)now.wHour,(int)now.wMinute,(int)now.wSecond,(int)now.wMilliseconds);
        if(!CopyFileW(p->file,p->backup,TRUE)){why=GetLastError();DeleteFileW(tmp);return BACKUP_FAIL;}
    }
    if(!MoveFileExW(tmp,p->file,MOVEFILE_WRITE_THROUGH|(p->exists?MOVEFILE_REPLACE_EXISTING:0))){
        why=GetLastError();DeleteFileW(tmp);return SWAP_FAIL;
    }
    if(!is_same(p->file))return MISMATCH;
    return OK;
}
#ifdef TEST_INSTALL
int wmain(int argc,WCHAR **argv) {
    if(argc!=2)return 100;
    Plan p;
    enum Result r=prepare(&p,argv[1]);
    if(r==OK)r=install(&p);
    printf("result=%u error=%lu existed=%d\n",(unsigned)r,(unsigned long)why,(int)p.exists);
    return(int)r;
}
#else

static HFONT ui,brand,sub,heading;
static HWND edit,go,choose,cancel;
static int dpi=96;
static bool installed=false;
enum {ID_PATH=101,ID_BROWSE=102,ID_GO=103,ID_CANCEL=104,WW=595,HH=350};
static int px(int v) {return MulDiv(v,dpi,96);}
static HFONT make_font(int size,int weight,const WCHAR *face){
    return CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
}
static void text(HDC dc,HFONT font,int x,int y,int w,int h,COLORREF c,const WCHAR *s) {
    RECT r={px(x),px(y),px(x+w),px(y+h)};
    SelectObject(dc,font);SetTextColor(dc,c);SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,s,-1,&r,DT_VCENTER|DT_LEFT|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
}
static void fill_color(HDC dc,RECT r,COLORREF rgb){
    SetDCBrushColor(dc,rgb);
    FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
/* Owner-drawn 737-style pushbuttons. Native tab navigation, focus
   handling and the path edit control are preserved. */
static void keycap(DRAWITEMSTRUCT *d) {
    HDC dc=d->hDC;
    RECT r=d->rcItem;
    int saved=SaveDC(dc);
    bool pressed=(d->itemState&ODS_SELECTED)!=0;
    fill_color(dc,r,RGB(17,20,22));
    InflateRect(&r,-px(2),-px(2));
    if(pressed)OffsetRect(&r,0,px(1));
    fill_color(dc,r,pressed?RGB(27,29,30):RGB(112,115,114));
    r.top+=px(1);r.left+=px(1);
    fill_color(dc,r,RGB(23,26,27));
    r.bottom-=px(2);r.right-=px(1);
    fill_color(dc,r,pressed?RGB(31,34,34):RGB(48,52,54));
    bool main=d->CtlID==ID_GO;
    WCHAR s[64]={0};GetWindowTextW(d->hwndItem,s,64);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,RGB(247,245,229));
    SelectObject(dc,ui);
    RECT label=r;
    if(main)label.right-=px(28);
    DrawTextW(dc,s,-1,&label,DT_VCENTER|DT_CENTER|DT_SINGLELINE|DT_NOPREFIX);
    if(main){
        int y=(r.top+r.bottom)/2;
        RECT lamp={r.right-px(37),y-px(5),r.right-px(9),y+px(5)};
        fill_color(dc,lamp,RGB(11,15,14));
        InflateRect(&lamp,-px(2),-px(2));
        fill_color(dc,lamp,RGB(143,250,120));
    }
    if(d->itemState&ODS_FOCUS){
        InflateRect(&r,-px(2),-px(2));DrawFocusRect(dc,&r);
    }
    RestoreDC(dc,saved);
}
static HWND control(HWND w,const WCHAR *cls,const WCHAR *s,int x,int y,int width,int height,int id,DWORD style){
    HWND r=CreateWindowExW(id==ID_PATH?WS_EX_CLIENTEDGE:0,cls,s,WS_CHILD|WS_VISIBLE|WS_TABSTOP|style,
                     px(x),px(y),px(width),px(height),w,(HMENU)(intptr_t)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(r,WM_SETFONT,(WPARAM)ui,TRUE);
    return r;
}
static void paint(HWND w,HDC dc) {
    RECT r;GetClientRect(w,&r);
    fill_color(dc,r,RGB(70,77,83));
    r.bottom=px(86);
    fill_color(dc,r,RGB(19,23,26));
    RECT seam={0,px(86),r.right,px(88)};
    fill_color(dc,seam,RGB(110,115,119));
    DrawIconEx(dc,px(23),px(17),LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1)),px(52),px(52),0,NULL,DI_NORMAL);
    text(dc,brand,85,8,355,44,RGB(248,246,230),L"PocketPFD 737");
    text(dc,sub,87,49,410,22,RGB(210,214,211),L"X-Plane 12   /   Zibo & LevelUp 737   /   Windows x64");
    RECT plate={px(488),px(28),px(564),px(58)};
    fill_color(dc,plate,RGB(88,94,95));
    InflateRect(&plate,-px(1),-px(1));
    fill_color(dc,plate,RGB(13,18,16));
    text(dc,sub,502,31,72,24,RGB(158,255,136),L"v 4.2.0");
    COLORREF ink=RGB(248,245,229),muted=RGB(226,229,225);
    if(!installed) {
        text(dc,heading,26,102,545,33,ink,L"选择 X-Plane 12 安装目录");
        text(dc,ui,26,138,545,23,muted,L"请先退出模拟器。点击“浏览”选择 X-Plane.exe，也可以粘贴主目录。");
        text(dc,sub,26,212,545,23,muted,L"将安装到  Resources\\plugins\\PocketPFD\\win_x64\\PocketPFD.xpl");
        text(dc,sub,26,237,545,22,muted,L"27 块机模原屏，支持机外显示、USB 连接和 EFB / FMC / MCP 操控。");
    } else {
        text(dc,heading,26,100,545,36,ink,L"安装完成，请启动 X-Plane 12");
        text(dc,ui,26,146,545,23,ink,L"1. 加载 Zibo 737 或 LevelUp 737，打开 Plugins → PocketPFD 737。");
        text(dc,ui,26,177,545,23,ink,L"2. 用 Wi-Fi 选 Connect phone / tablet，有线选 Connect by USB cable。");
        text(dc,ui,26,208,545,23,ink,L"3. 手机扫码配对。选屏后可直接点 EFB，也可切换 FMC 或 MCP。");
        text(dc,sub,26,245,545,20,muted,L"二维码可控制机模，请勿分享。仅在可信的专用网络允许通信。");
    }
    r.top=px(277);r.bottom=px(HH);
    fill_color(dc,r,RGB(35,39,42));
    r.top+=px(2);fill_color(dc,r,RGB(57,62,66));
    text(dc,sub,26,298,310,28,muted,L"仅供模拟飞行   ·   无需在移动设备安装应用");
}
static void suggest(HWND field){
    WCHAR path[CAP],tmp[CAP]; Plan p;
    DWORD r=GetModuleFileNameW(NULL,path,CAP);
    if(r && r<CAP){
        WCHAR *slash=wcsrchr(path,'\\');if(slash)*slash=0;
        if(prepare(&p,path)<=SAME){SetWindowTextW(field,p.root);return;}
    }
    /* Common Steam libraries. Only suggest existing, verified X-Plane roots. */
    DWORD drives=GetLogicalDrives();
    for(int i=2;i<26;i++){
        if(!(drives&(1UL<<i)))continue;
        WCHAR drive[]=L"C:\\";drive[0]=(WCHAR)(L'A'+i);
        if(GetDriveTypeW(drive)!=DRIVE_FIXED)continue;
        const WCHAR *folders[]={L"SteamLibrary\\steamapps\\common\\X-Plane 12",
              L"Program Files (x86)\\Steam\\steamapps\\common\\X-Plane 12",
              L"Steam\\steamapps\\common\\X-Plane 12",L"X-Plane 12"};
        for(unsigned k=0;k<sizeof folders/sizeof folders[0];k++){
            swprintf(tmp,CAP,L"%ls%ls",drive,folders[k]);
            if(prepare(&p,tmp)<=SAME){SetWindowTextW(field,p.root);return;}
        }
    }
    r=GetEnvironmentVariableW(L"LOCALAPPDATA",path,CAP);
    if(!r||r>=CAP-80)return;
    swprintf(tmp,CAP,L"%ls\\x-plane_install_12.txt",path);
    FILE *f=_wfopen(tmp,L"rb");if(!f)return;
    char line[8192];
    while(fgets(line,sizeof line,f)){
        char *start=line;
        if(!strncmp(start,"\xef\xbb\xbf",3))start+=3;
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,start,-1,path,CAP) &&
           !MultiByteToWideChar(CP_ACP,0,start,-1,path,CAP))continue;
        if(prepare(&p,path)<=SAME){SetWindowTextW(field,p.root);break;}
    }
    fclose(f);
}
static void browse(HWND w) {
    WCHAR file[CAP]={0},dir[CAP]={0};
    GetWindowTextW(edit,dir,CAP);
    OPENFILENAMEW ofn={0};
    ofn.lStructSize=sizeof ofn;ofn.hwndOwner=w;
    ofn.lpstrFile=file;ofn.nMaxFile=CAP;
    ofn.lpstrFilter=L"X-Plane 12 (X-Plane.exe)\0X-Plane.exe\0程序 (*.exe)\0*.exe\0\0";
    ofn.lpstrTitle=L"选择 X-Plane 12 主目录中的 X-Plane.exe";
    ofn.lpstrInitialDir=directory(dir)?dir:NULL;
    ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(GetOpenFileNameW(&ofn)){
        WCHAR *slash=wcsrchr(file,'\\');
        if(!slash||_wcsicmp(slash+1,L"X-Plane.exe")){
            MessageBoxW(w,L"请选择 X-Plane.exe 主程序。",TITLE,MB_ICONINFORMATION);return;
        }
        *slash=0;SetWindowTextW(edit,file);SetFocus(go);
    }
}
static void start_install(HWND w) {
    if(installed){DestroyWindow(w);return;}
    WCHAR msg[CAP+256],folder[CAP];Plan plan;
    GetWindowTextW(edit,folder,CAP);
    enum Result r=prepare(&plan,folder);
    if(r==EMPTY){browse(w);return;}
    if(r==OK && plan.exists){
        swprintf(msg,CAP+256,L"检测到已有插件。安装会把旧文件备份为 .bak 后更新。是否继续？\n\n%ls",plan.file);
        if(MessageBoxW(w,msg,TITLE,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    }
    if(r==OK)r=install(&plan);
    if(r==OK||r==SAME){
        installed=true;
        ShowWindow(edit,SW_HIDE);ShowWindow(choose,SW_HIDE);ShowWindow(cancel,SW_HIDE);
        SetWindowTextW(go,L"完成");SetFocus(go);InvalidateRect(w,NULL,TRUE);return;
    }
    const WCHAR *help;
    switch(r){
        case WRONG_VERSION:help=L"这个目录看起来属于旧版模拟器。请选 X-Plane 12 的主程序。";break;
        case WRONG_SIM:help=L"未找到 X-Plane.exe 或 Resources\\plugins\\XPLM_64.dll。请选择完整的 X-Plane 12 主目录。";break;
        case BADPATH:help=L"路径无效或太长。请重新选择主目录。";break;
        case COLLISION:help=L"目标路径存在同名文件、目录或链接。请检查 PocketPFD 文件夹后再试。";break;
        case BACKUP_FAIL:help=L"无法备份已有插件，未替换原文件。请关闭模拟器并检查写入权限。";break;
        case MISMATCH:help=L"插件文件校验未通过，请使用压缩包手动安装。";break;
        default:help=L"无法写入插件。请退出模拟器并检查路径、写入权限和剩余空间，或使用压缩包手动安装。";break;
    }
    if(why)swprintf(msg,CAP+256,L"%ls\n\nWindows 错误代码 %lu",help,(unsigned long)why);
    else swprintf(msg,CAP+256,L"%ls",help);
    MessageBoxW(w,msg,TITLE,MB_ICONWARNING);
}
static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
      case WM_CREATE:
        edit=control(w,L"EDIT",L"",26,172,443,33,ID_PATH,ES_AUTOHSCROLL);
        SendMessageW(edit,EM_SETLIMITTEXT,CAP-1,0);
        choose=control(w,L"BUTTON",L"浏览…",478,171,91,35,ID_BROWSE,BS_OWNERDRAW);
        cancel=control(w,L"BUTTON",L"取消",350,294,88,37,ID_CANCEL,BS_OWNERDRAW);
        go=control(w,L"BUTTON",L"安装插件",448,294,121,37,ID_GO,BS_OWNERDRAW);
        suggest(edit);
        SetFocus(GetWindowTextLengthW(edit)>0?go:choose);
        return 0;
      case WM_DRAWITEM:
        if(b&&((DRAWITEMSTRUCT*)b)->CtlType==ODT_BUTTON){keycap((DRAWITEMSTRUCT*)b);return TRUE;}
        return FALSE;
      case WM_CTLCOLOREDIT:
        SetTextColor((HDC)a,RGB(243,246,228));SetBkColor((HDC)a,RGB(20,23,23));
        SetDCBrushColor((HDC)a,RGB(20,23,23));return (LRESULT)GetStockObject(DC_BRUSH);
      case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paint(w,dc);EndPaint(w,&ps);return 0;}
      case WM_PRINTCLIENT:paint(w,(HDC)a);return 0;
      case WM_COMMAND:
        switch(LOWORD(a)){
          case ID_BROWSE:browse(w);break;
          case ID_GO:case IDOK:start_install(w);break;
          case ID_CANCEL:case IDCANCEL:DestroyWindow(w);break;
        }
        return 0;
      case WM_DESTROY:PostQuitMessage(0);return 0;
      default:return DefWindowProcW(w,msg,a,b);
    }
}
#ifdef TEST_LAYOUT
#include "tests/layout.inc"
#endif
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,WCHAR *args,int show) {
    (void)prev;(void)args;
    HDC dc=GetDC(NULL);dpi=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(NULL,dc);
    if(dpi<80||dpi>480)dpi=96;
    ui=make_font(15,400,L"Microsoft YaHei UI");
    brand=make_font(29,650,L"Segoe UI");
    sub=make_font(13,400,L"Microsoft YaHei UI");
    heading=make_font(19,650,L"Microsoft YaHei UI");
    WNDCLASSW c={0};c.hInstance=inst;c.lpfnWndProc=proc;c.lpszClassName=L"PocketPFD.Install.1";
    c.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));c.hCursor=LoadCursorW(NULL,IDC_ARROW);
    c.hbrBackground=(HBRUSH)GetStockObject(DKGRAY_BRUSH);
    if(!RegisterClassW(&c))return 1;
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT r={0,0,px(WW),px(HH)},work={0};
    AdjustWindowRect(&r,style,FALSE);SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int width=r.right-r.left,height=r.bottom-r.top;
    HWND w=CreateWindowExW(0,c.lpszClassName,TITLE,style,(work.left+work.right-width)/2,
                    (work.top+work.bottom-height)/2,width,height,NULL,NULL,inst,NULL);
    if(!w)return 1;
#ifdef TEST_LAYOUT
    int testResult=snapshot(w);
    DestroyWindow(w);
    return testResult;
#endif
    ShowWindow(w,show);UpdateWindow(w);
    MSG m;
    while(GetMessageW(&m,NULL,0,0)>0){
        if(m.message==WM_KEYDOWN && m.wParam==VK_RETURN && GetFocus()==edit){start_install(w);continue;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_RETURN &&
           (GetFocus()==go||GetFocus()==cancel||GetFocus()==choose)){
            SendMessageW(GetFocus(),BM_CLICK,0,0);continue;
        }
        if(!IsDialogMessageW(w,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    }
    DeleteObject(ui);DeleteObject(brand);DeleteObject(sub);DeleteObject(heading);
    return 0;
}
#endif
