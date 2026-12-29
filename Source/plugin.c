#include "pocket.h"
#include "network.inc"
#include "vendor/qrcodegen.h"
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>
#include <XPLMMenus.h>
#include <XPLMDisplay.h>
#include <XPLMGraphics.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static int enabled,port,rootItem=-1,addressItem=-1,shareItem=-1;
static XPLMMenuID menu;
static int liveItem=-1,rateItem=-1;
static bool usbOnly;
static uint64_t nextUsbScan;
static XPLMWindowID window;
static Networks nets;
static unsigned char qr[qrcodegen_BUFFER_LEN_FOR_VERSION(5)];
static char link[72],loopback[72];
static bool qrReady;
static uint64_t updateAt,hideAt;
static int autoHide;
static const char *title="PocketPFD 737";
#include "camera.inc"
enum { QR_OPEN=1,NEXT_IP,TOGGLE,REFRESH,AUTOMATIC,FULL_PASS,DARK_PASS,LIT_PASS,USB_OPEN,LIVE_TOGGLE,RATE_CYCLE,VIEW_BASE=20 };
enum { WIDTH=505, HEIGHT=270 };
static float white[3]={.98f,.97f,.91f},mint[3]={.62f,1,.55f},gray[3]={.85f,.87f,.85f},amber[3]={1,.78f,.36f};

void plugin_log(const char *format,...) {
    char buf[512]="[PocketPFD] ";
    va_list args; va_start(args,format);
    vsnprintf(buf+12,sizeof buf-12,format,args);
    va_end(args);
    XPLMDebugString(buf);
}
static void update_options(void){
    if(!menu)return;
    XPLMSetMenuItemName(menu,liveItem,capture_outside(0)?"Live outside: On":"Live outside: Off",0);
    int rate=capture_rate(-1);
    XPLMSetMenuItemName(menu,rateItem,rate==60?"Capture: 60 fps":rate==30?"Capture: 30 fps":
        rate==20?"Capture: 20 fps":"Capture: Auto (up to 60 fps)",0);
}
static void set_link(void) {
    qrReady=false;
    SecureZeroMemory(qr,sizeof qr);
    if(!port) {
        link[0]=0;
        strcpy(loopback,"Server stopped");
    } else {
        snprintf(loopback,sizeof loopback,"http://127.0.0.1:%d/",port);
        if(nets.count>0&&(!usbOnly||usb_link(&nets,-1)>=0)) {
            snprintf(link,sizeof link,"http://%s:%d/",nets.ip[nets.index],port);
            uint8_t scratch[sizeof qr];
            char pair[112];
            if(*control_key())snprintf(pair,sizeof pair,"%s#k=%s",link,control_key());
            else snprintf(pair,sizeof pair,"%s",link);
            qrReady=qrcodegen_encodeText(pair,scratch,qr,qrcodegen_Ecc_MEDIUM,5,5,qrcodegen_Mask_AUTO,true);
            SecureZeroMemory(pair,sizeof pair);
            SecureZeroMemory(scratch,sizeof scratch);
        } else link[0]=0;
    }
    if(menu) {
        XPLMSetMenuItemName(menu,addressItem,*link?link:loopback,0);
        XPLMSetMenuItemName(menu,shareItem,port?"Stop sharing":"Start sharing",0);
    }
}
static void sync_links(void) {
    if(!port)return;
    Networks n;
    web_networks(&n);
    if(n.count==nets.count && !memcmp(n.ip,nets.ip,sizeof n.ip)&&!memcmp(n.kind,nets.kind,sizeof n.kind))return;
    for(int i=0;i<n.count;i++){
        if(nets.count && !strcmp(nets.ip[nets.index],n.ip[i])) n.index=i;
        plugin_log("Phone / tablet: http://%s:%d/\n",n.ip[i],port);
    }
    if(usbOnly){
        int i=usb_link(&n,-1);
        if(i>=0)n.index=i;
    }
    nets=n;
    set_link();
}
static void select_link(bool usb){
    usbOnly=usb;nextUsbScan=0;
    if(usb){
        int best=usb_link(&nets,-1);
        if(best>=0)nets.index=best;
    }else if(nets.count&&nets.kind[nets.index]){
        for(int i=0;i<nets.count;i++)if(!nets.kind[i]){nets.index=i;break;}
    }
    set_link();
}
static void next_link(void) {
    web_refresh();
    sync_links();
    if(usbOnly){
        int i=usb_link(&nets,nets.index);
        if(i>=0)nets.index=i;
    }else if(nets.count>1) nets.index=(nets.index+1)%nets.count;
    set_link();
}
static void sharing(int on) {
    if(!on) {
        camera_release();capture_stop();web_stop();port=0;
        plugin_log("Web server stopped.\n");
    } else {
        capture_reset();
        port=web_start();
        if(port) plugin_log("Ready. Local check: http://127.0.0.1:%d/\n",port);
        else plugin_log("Could not listen on %d-%d. WinSock error %d.\n",DEFAULT_PORT,LAST_PORT,web_last_error());
    }
    memset(&nets,0,sizeof nets); updateAt=0;
    set_link();
}
static float loop(float a,float b,int k,void *ref) {
    (void)a;(void)b;(void)k;(void)ref;
    if(port) {
        camera_tick();
        capture_tick();
        control_tick();
        uint64_t now=GetTickCount64();
        if(window && autoHide){
            if(!web_clients())hideAt=0;
            else if(!hideAt)hideAt=now+4500;
            else if(now>=hideAt){
                XPLMSetWindowIsVisible(window,0);
                autoHide=0;
            }
        }
        if(usbOnly && now>=nextUsbScan){
            web_refresh();nextUsbScan=now+(qrReady?4000:1200);
        }
        if(now>=updateAt){sync_links();updateAt=now+450;}
    }
    return -1.0f;
}
static void label(int x,int y,float *rgb,const char *s) {
    XPLMDrawString(rgb,x,y,s,NULL,xplmFont_Proportional);
}
static void quad(int x,int y,int w,int h) {
    glVertex2i(x,y); glVertex2i(x,y+h); glVertex2i(x+w,y+h); glVertex2i(x+w,y);
}
static void fastener(int x,int y) {
    glColor3f(.1f,.11f,.11f);quad(x-4,y-4,8,8);
    glColor3f(.47f,.48f,.47f);quad(x-3,y-2,6,5);quad(x-2,y-3,4,6);
    glColor3f(.09f,.1f,.1f);quad(x-2,y,5,1);quad(x,y-2,1,5);
}
static void keycap(int x,int y,int w,int h) {
    glColor3f(.085f,.089f,.092f);quad(x-2,y-3,w+4,h+5);
    glColor3f(.42f,.44f,.43f);quad(x,y+1,w,h);
    glColor3f(.16f,.17f,.18f);quad(x+1,y,w-2,h-1);
    glColor3f(.12f,.13f,.135f);quad(x+2,y+1,w-4,h/2-1);
    glColor3f(.04f,.05f,.04f);quad(x+w-52,y+h/2-5,42,10);
    glColor3f(.54f,.96f,.45f);quad(x+w-51,y+h/2-4,40,7);
}
static void draw(XPLMWindowID w,void *ref) {
    (void)ref;
    int l,t,r,b;
    XPLMGetWindowGeometry(w,&l,&t,&r,&b);
    XPLMSetGraphicsState(0,0,0,0,0,0,0);
    /* The simulator normally culls CCW faces. A reversed projection
       can change the winding. Draw this flat window double-sided and
       restore the caller's culling before invoking any SDK text calls. */
    const GLboolean culling=glIsEnabled(GL_CULL_FACE);
    if(culling)glDisable(GL_CULL_FACE);
    glBegin(GL_QUADS);
    glColor3f(.12f,.14f,.15f);quad(l,b,r-l,t-b);
    glColor3f(.34f,.365f,.38f);quad(l+2,b+2,r-l-4,t-b-4);
    glColor3f(.255f,.28f,.298f);quad(l+2,b+2,r-l-4,55);
    fastener(l+9,t-10);fastener(r-10,t-10);fastener(l+9,b+10);fastener(r-10,b+10);
    glColor3f(.12f,.135f,.15f);quad(l+212,t-211,276,193);
    glColor3f(.065f,.077f,.083f);quad(l+214,t-209,272,189);
    keycap(l+222,b+16,260,30);
    if(qrReady){
        const int s=4,n=qrcodegen_getSize(qr);
        int x=l+18,y=t-26;
        glColor3f(.09f,.1f,.11f);quad(x-4,y-(n+8)*s-4,(n+8)*s+8,(n+8)*s+8);
        glColor3f(1,1,1); quad(x,y-(n+8)*s,(n+8)*s,(n+8)*s);
        glColor3f(0,0,0);
        for(int j=0;j<n;j++) for(int i=0;i<n;i++)
            if(qrcodegen_getModule(qr,i,j))quad(x+(i+4)*s,y-(j+5)*s,s,s);
    }
    glEnd();
    if(culling)glEnable(GL_CULL_FACE);
    char tmp[128];
    int x=l+224;
    if(qrReady) {
        label(l+18,b+33,white,*control_key()?"SCAN ON PHONE TO PAIR":"SCAN ON PHONE TO VIEW");
        const unsigned kind=nets.kind[nets.index];
        label(x,t-40,mint,kind==LINK_ANDROID?"USB  /  ANDROID":kind==LINK_APPLE?"USB  /  APPLE":
            kind==LINK_USB?"USB  /  ETHERNET":"WI-FI  /  LAN");
        label(x,t-66,white,link);
        snprintf(tmp,sizeof tmp,"URL: VIEW ONLY     /     %d connected",web_clients());
        label(x,t-88,gray,tmp);
    } else if(port && usbOnly) {
        label(l+18,t-52,amber,"WAITING FOR USB");
        label(l+18,t-82,white,"Connect a data cable.");
        label(l+18,t-112,gray,"Android");
        label(l+18,t-132,white,"USB tethering");
        label(l+18,t-162,gray,"iPhone / Cellular iPad");
        label(l+18,t-182,white,"Personal Hotspot");
        label(x,t-40,mint,"USB NETWORK");
        label(x,t-66,white,"Looking for a wired address...");
        label(x,t-88,gray,"Return to QR menu for Wi-Fi.");
    } else if(port) {
        label(l+18,t-62,amber,"NO LAN ADDRESS");
        label(l+18,t-85,gray,"Connect to Wi-Fi or LAN.");
        label(x,t-40,mint,"LOCAL BROWSER TEST");
        label(x,t-66,white,loopback);
        label(x,t-88,gray,"Waiting for a private IPv4 address.");
    } else {
        label(l+18,t-62,amber,"SHARING OFF");
        if(web_last_error()) {
            snprintf(tmp,sizeof tmp,"Port %d-%d unavailable (%d).",DEFAULT_PORT,LAST_PORT,web_last_error());
            label(x,t-66,amber,tmp);
        } else label(x,t-66,white,"Use the button below to start.");
    }
    if(port) {
        Status s; web_status(&s);
        const char *family=s.family==ZIBO?"Zibo 737":s.family==LEVELUP?"LevelUp 737":"Load Zibo or LevelUp 737";
        label(x,t-124,white,family);
        if(s.state==STREAMING) {
            snprintf(tmp,sizeof tmp,"%s   /   %d px   /   %u.%u fps",camera_active()?"CAM":s.external?"EXT":"INT",s.viewport,s.fps10/10,s.fps10%10);
            label(x,t-146,mint,tmp);
        }else if(s.family)label(x,t-146,gray,s.state==WAIT_SCREEN?"Waiting for phone or tablet":s.state==NO_CALLBACK?"Gauge callback unavailable":
            s.state==NO_CONTEXT?"Panel buffer unavailable":"Waiting for cockpit rendering");
        label(x,t-174,gray,*control_key()?"PC + QR: EFB / FMC / MCP":"PC LOCAL CONTROL");
        label(x,t-194,white,loopback);
    }
    label(x+10,b+26,white,port?(usbOnly?(qrReady?"NEXT USB / REFRESH":"REFRESH USB"):(nets.count>1?"NEXT ADDRESS   >":"REFRESH NETWORK")):"START SHARING");
    glColor3f(1,1,1);
}
static int mouse(XPLMWindowID w,int x,int y,XPLMMouseStatus m,void *p) {
    (void)p;
    int l,t,r,b; XPLMGetWindowGeometry(w,&l,&t,&r,&b);
    if(m==xplm_MouseDown && x>=l+222 && x<=l+482 && y>=b+16 && y<=b+46) {
        if(port) next_link(); else sharing(1);
    }
    return 1;
}
static int right_mouse(XPLMWindowID w,int x,int y,XPLMMouseStatus m,void *p) {
    (void)w;(void)x;(void)y;(void)m;(void)p;return 1;
}
static void key(XPLMWindowID w,char k,XPLMKeyFlags flags,char v,void *p,int losing) {
    (void)w;(void)k;(void)flags;(void)v;(void)p;(void)losing;
}
static int wheel(XPLMWindowID w,int x,int y,int dir,int clicks,void *p){
    (void)w;(void)x;(void)y;(void)dir;(void)clicks;(void)p;return 0;
}
static XPLMCursorStatus cursor(XPLMWindowID w,int x,int y,void *p){
    (void)w;(void)x;(void)y;(void)p;return xplm_CursorDefault;
}
static void show_qr(void) {
    web_refresh();sync_links();
    if(!window){
        XPLMCreateWindow_t c={0};
        c.structSize=sizeof c;
        int l,t,r,b;
        XPLMGetScreenBoundsGlobal(&l,&t,&r,&b);
        c.left=l+36; c.top=t-60; c.right=c.left+WIDTH; c.bottom=c.top-HEIGHT;
        c.visible=1;
        c.drawWindowFunc=draw;
        c.handleMouseClickFunc=mouse;
        c.handleRightClickFunc=right_mouse;
        c.handleKeyFunc=key;
        c.handleCursorFunc=cursor;
        c.handleMouseWheelFunc=wheel;
        c.decorateAsFloatingWindow=xplm_WindowDecorationRoundRectangle;
        c.layer=xplm_WindowLayerFloatingWindows;
        window=XPLMCreateWindowEx(&c);
        if(!window){plugin_log("Window unavailable. Use the address in the menu.\n");return;}
        XPLMSetWindowTitle(window,"PocketPFD 737   /   Phone & tablet");
        XPLMSetWindowResizingLimits(window,WIDTH,HEIGHT,WIDTH,HEIGHT);
        XPLMSetWindowPositioningMode(window,xplm_WindowCenterOnMonitor,-1);
    }
    autoHide=web_clients()==0;hideAt=0;
    XPLMSetWindowIsVisible(window,1);
    XPLMBringWindowToFront(window);
}
static void handle_menu(void *ctx,void *item) {
    (void)ctx;
    int view=(int)(intptr_t)item-VIEW_BASE;
    if(view>=1&&view<=CAM_RETURN){if(port)camera_request(view);return;}
    switch((intptr_t)item) {
        case QR_OPEN: select_link(false);show_qr();break;
        case USB_OPEN:select_link(true);show_qr();break;
        case LIVE_TOGGLE:capture_outside(1);update_options();break;
        case RATE_CYCLE:{
            int current=capture_rate(-1);
            capture_rate(current==0?60:current==60?30:current==30?20:0);
            update_options();break;
        }
        case NEXT_IP: usbOnly=false;next_link();show_qr();break;
        case REFRESH:capture_reset();break;
        case AUTOMATIC:case FULL_PASS:case DARK_PASS:case LIT_PASS:
            capture_mode((int)(intptr_t)item-AUTOMATIC);break;
        case TOGGLE: sharing(!port);break;
    }
}
PLUGIN_API int XPluginStart(char *name,char *sig,char *desc) {
    strcpy(name,title);
    strcpy(sig,"net.pocketpfd.xp12.mobile737");
    strcpy(desc,"Zibo / LevelUp 737 original displays, EFB, FMC and MCP. Connect through Wi-Fi or USB in the plugin menu.");
    plugin_log("v" VERSION " loaded (Windows x64).\n");
    return 1;
}
PLUGIN_API int XPluginEnable(void) {
    if(enabled) return 1;
    camera_begin();
    capture_composite(XPLMFindPluginBySignature("org.solhost.folko.avitab")!=XPLM_NO_PLUGIN_ID);
    XPLMMenuID parent=XPLMFindPluginsMenu();
    rootItem=XPLMAppendMenuItem(parent,title,NULL,0);
    if(rootItem>=0) menu=XPLMCreateMenu(title,parent,rootItem,handle_menu,NULL);
    if(menu) {
        XPLMAppendMenuItem(menu,"Connect phone / tablet (QR)",(void*)QR_OPEN,0);
        XPLMAppendMenuItem(menu,"Connect by USB cable (QR)",(void*)USB_OPEN,0);
        addressItem=XPLMAppendMenuItem(menu,"Local address",(void*)QR_OPEN,0);
        XPLMAppendMenuItem(menu,"Next address / refresh",(void*)NEXT_IP,0);
        XPLMAppendMenuSeparator(menu);
        for(int j=1;j<=CAM_RETURN;j++)
            XPLMAppendMenuItem(menu,viewTitles[j],(void*)(intptr_t)(VIEW_BASE+j),0);
        XPLMAppendMenuSeparator(menu);
        liveItem=XPLMAppendMenuItem(menu,"Live outside: On",(void*)LIVE_TOGGLE,0);
        rateItem=XPLMAppendMenuItem(menu,"Capture: Auto",(void*)RATE_CYCLE,0);
        update_options();
        XPLMAppendMenuItem(menu,"Refresh cockpit capture",(void*)REFRESH,0);
        XPLMAppendMenuItem(menu,"Panel source: Auto",(void*)AUTOMATIC,0);
        XPLMAppendMenuItem(menu,"Panel source: Full (0)",(void*)FULL_PASS,0);
        XPLMAppendMenuItem(menu,"Panel source: Base (1)",(void*)DARK_PASS,0);
        XPLMAppendMenuItem(menu,"Panel source: Lit (2)",(void*)LIT_PASS,0);
        XPLMAppendMenuSeparator(menu);
        shareItem=XPLMAppendMenuItem(menu,"Stop sharing",(void*)TOGGLE,0);
    }
    usbOnly=false;sharing(1);
    XPLMRegisterFlightLoopCallback(loop,-1.0f,NULL); enabled=1;
    return 1;
}
PLUGIN_API void XPluginDisable(void) {
    if(!enabled)return;
    enabled=0;
    XPLMUnregisterFlightLoopCallback(loop,NULL);
    camera_end();
    if(window) {XPLMDestroyWindow(window);window=NULL;}
    capture_stop();capture_composite(false);web_stop();port=0;
    SecureZeroMemory(qr,sizeof qr);qrReady=false;
    if(menu){XPLMDestroyMenu(menu);menu=NULL;}
    if(rootItem>=0){XPLMRemoveMenuItem(XPLMFindPluginsMenu(),rootItem);rootItem=-1;}
}
PLUGIN_API void XPluginStop(void) { XPluginDisable(); }
PLUGIN_API void XPluginReceiveMessage(XPLMPluginID from,int msg,void *arg) {
    if(!enabled||from!=XPLM_PLUGIN_XPLANE) return;
    if(((msg==XPLM_MSG_PLANE_LOADED || msg==XPLM_MSG_PLANE_UNLOADED || msg==XPLM_MSG_LIVERY_LOADED)
        && (intptr_t)arg==0) || msg==XPLM_MSG_AIRPORT_LOADED)
        {camera_release();capture_reset();}
}
