/* Isolated ABI test fixture. Never put this DLL in a simulator installation. */
#include "../pocket.h"
#include <string.h>
#include <stdio.h>
#include <XPLMPlugin.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>
#include <XPLMMenus.h>
#include <XPLMDisplay.h>
#include <XPLMGraphics.h>
#include <XPLMPlanes.h>
#include <XPLMDataAccess.h>
#include <GL/gl.h>
#define TEST __declspec(dllexport)
typedef struct {char path[180],string[160];int type,active;double v;} Value;
static Value values[420];
static int count,menuCount,wrongThread,reg,drawn;
static DWORD thread;
static XPLMFlightLoop_f loop;
static XPLMMenuHandler_f menu;
static XPLMCreateWindow_t win;
static char aircraft[512]="Aircraft/B737-800X/b738.acf";
static char labels[4096];
static char address[256];
static void check(void){if(thread && GetCurrentThreadId()!=thread)++wrongThread;}
TEST int x_thread(void) {thread=GetCurrentThreadId();return wrongThread;}
static char last[192],missing[192];
static int pushes,writes,respond,hasAvitab;
TEST void x_avitab(int enabled){hasAvitab=enabled;}
XPLMPluginID XPLMFindPluginBySignature(const char *sig){
    check();return hasAvitab&&!strcmp(sig,"org.solhost.folko.avitab")?42:XPLM_NO_PLUGIN_ID;
}
TEST int x_writes(void){return writes;}
TEST void x_auto(int enabled){respond=enabled;}
TEST float x_read(const char *s){
    check();for(int i=0;i<count;i++)if(!strcmp(values[i].path,s))return (float)values[i].v;return -9;
}
TEST const char *x_command(void){return last;}
TEST int x_count(void){return pushes;}
TEST void x_missing(const char *name){snprintf(missing,sizeof missing,"%s",name);}
XPLMCommandRef XPLMFindCommand(const char *name){
    check();
    if(!name||!strcmp(name,missing))return NULL;
    return (XPLMCommandRef)name;
}
void XPLMCommandOnce(XPLMCommandRef path){
    check();pushes++;snprintf(last,sizeof last,"%s",(const char*)path);
    if(!strcmp(last,"sim/view/3d_cockpit_cmnd_look")){
        for(int i=0;i<count;i++){
            if(!strcmp(values[i].path,"sim/graphics/view/view_type"))values[i].v=1026;
            if(!strcmp(values[i].path,"sim/graphics/view/view_is_external"))values[i].v=0;
        }
    }
    if(respond && strstr(last,"/autopilot/") && strstr(last,"_toggle")){
        char key[192];snprintf(key,sizeof key,"%s",last);
        strcpy(strstr(key,"_toggle"),"_pos");
        for(int i=0;i<count;i++)if(!strcmp(key,values[i].path))values[i].v=1-values[i].v;
    }
}
TEST int x_callbacks(void){return reg;}
TEST void x_model(const char *s){snprintf(aircraft,sizeof aircraft,"%s",s);}
TEST int x_value(const char *s,int type,double n,const char *text) {
    int i=0;
    while(i<count && strcmp(values[i].path,s))++i;
    if(i>=420)return 0;
    if(i==count) ++count;
    Value *v=values+i;
    snprintf(v->path,sizeof v->path,"%s",s);
    v->type=type>0?type:v->type;
    v->active=type>0;
    v->v=n;
    snprintf(v->string,sizeof v->string,"%s",text?text:"");
    return 1;
}
TEST int x_tick(void) {
    check();if(!loop)return 0;
    return loop(.016f,.016f,1,NULL)!=0;
}
TEST void x_menu(int number){if(menu)menu(NULL,(void*)(intptr_t)number);}
TEST const char *x_address(void){return address;}
TEST const char *x_lines(void){return labels;}
TEST int x_draw(void *dest,int face){
    if(!win.drawWindowFunc || !dest)return -1;
    HDC dc=CreateCompatibleDC(NULL);
    BITMAPINFO bitmap={0};
    bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth=512;bitmap.bmiHeader.biHeight=280;
    bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biCompression=BI_RGB;
    void *mem;
    HBITMAP h=CreateDIBSection(dc,&bitmap,DIB_RGB_COLORS,&mem,NULL,0);
    HGDIOBJ old=SelectObject(dc,h);
    PIXELFORMATDESCRIPTOR f={0};
    f.nSize=sizeof f;f.nVersion=1;f.dwFlags=PFD_DRAW_TO_BITMAP|PFD_SUPPORT_OPENGL|PFD_SUPPORT_GDI;
    f.iPixelType=PFD_TYPE_RGBA;f.cColorBits=32;f.cDepthBits=16;f.iLayerType=PFD_MAIN_PLANE;
    int fmt=ChoosePixelFormat(dc,&f),ret=-2;
    if(fmt && SetPixelFormat(dc,fmt,&f)) {
        HGLRC gl=wglCreateContext(dc);
        if(gl && wglMakeCurrent(dc,gl)){
            glViewport(0,0,512,280);
            glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,512,0,280,-1,1);
            glMatrixMode(GL_MODELVIEW);glLoadIdentity();
            if(face) {
                glFrontFace(face==1?GL_CW:GL_CCW);
                glEnable(GL_CULL_FACE);
            }
            labels[0]=0;win.drawWindowFunc(&win,NULL);
            glFinish();
            glReadPixels(0,0,512,280,GL_RGB,GL_UNSIGNED_BYTE,dest);
            ret=glGetError()==GL_NO_ERROR?1:-3;
            if(!!glIsEnabled(GL_CULL_FACE)!=!!face)ret=-4;
            wglMakeCurrent(NULL,NULL);
        }
        if(gl)wglDeleteContext(gl);
    }
    SelectObject(dc,old);DeleteObject(h);DeleteDC(dc);
    return ret;
}
XPLMDataRef XPLMFindDataRef(const char *s) {check();for(int i=0;i<count;i++)if(!strcmp(values[i].path,s))return values+i;return NULL;}
XPLMDataTypeID XPLMGetDataRefTypes(XPLMDataRef h) {check();return ((Value*)h)->type;}
int XPLMIsDataRefGood(XPLMDataRef h){check();return h && ((Value*)h)->active;}
float XPLMGetDataf(XPLMDataRef h){check();return ((Value*)h)->active?(float)((Value*)h)->v:0;}
int XPLMCanWriteDataRef(XPLMDataRef h){check();return ((Value*)h)->active&&!strcmp(((Value*)h)->path,"sim/private/controls/panel/always_render");}
void XPLMSetDataf(XPLMDataRef h,float v){
    check();if(!XPLMCanWriteDataRef(h))wrongThread++;else{((Value*)h)->v=v;writes++;}
}
int XPLMGetDatavf(XPLMDataRef h,float *a,int start,int max){
    check();Value *v=(Value*)h;
    if(!a)return 16;
    int i=0;while(i<max&&i+start<16){a[i]=((unsigned)v->v>>(i+start))&1;i++;}
    return i;
}
int XPLMGetDatai(XPLMDataRef h){check();return ((Value*)h)->active?(int)((Value*)h)->v:0;}
double XPLMGetDatad(XPLMDataRef h){check();return ((Value*)h)->active?((Value*)h)->v:0;}
int XPLMGetDatab(XPLMDataRef h,void *p,int start,int max) {
    check(); Value *v=h;
    int n=(int)strlen(v->string)+1-start;
    if(!p)return n;
    n=n>max?max:n;
    if(n<=0)return 0;
    memcpy(p,v->string+start,n);
    return n;
}
void XPLMGetNthAircraftModel(int i,char *f,char *p){check();(void)i;strcpy(f,"test.acf");strcpy(p,aircraft);}
void XPLMGetVersions(int *v,int *s,XPLMHostApplicationID *a){check();*v=12400;*s=430;*a=1;}
void XPLMDebugString(const char *s){check();printf("%s",s);fflush(stdout);}
void XPLMRegisterFlightLoopCallback(XPLMFlightLoop_f p,float t,void *c){check();(void)t;(void)c;loop=p;++reg;}
void XPLMUnregisterFlightLoopCallback(XPLMFlightLoop_f p,void *c){check();(void)c;if(p==loop){loop=NULL;--reg;}}
XPLMMenuID XPLMFindPluginsMenu(void){check();return (XPLMMenuID)5;}
int XPLMAppendMenuItem(XPLMMenuID m,const char *s,void *p,int i){check();(void)m;(void)s;(void)p;(void)i;return menuCount++;}
void XPLMAppendMenuSeparator(XPLMMenuID m){check();(void)m;}
void XPLMSetMenuItemName(XPLMMenuID m,int i,const char *s,int unused) {
    check();(void)m;(void)i;(void)unused;if(!strncmp(s,"http",4))snprintf(address,sizeof address,"%s",s);
}
XPLMMenuID XPLMCreateMenu(const char *s,XPLMMenuID p,int i,XPLMMenuHandler_f f,void *c){
    check();(void)s;(void)p;(void)i;(void)c;menu=f;return (XPLMMenuID)6;
}
void XPLMDestroyMenu(XPLMMenuID m){check();(void)m;menu=NULL;menuCount=0;}
void XPLMRemoveMenuItem(XPLMMenuID m,int i){check();(void)m;(void)i;}
XPLMWindowID XPLMCreateWindowEx(XPLMCreateWindow_t *p){check();if(p->structSize!=sizeof win)return NULL;win=*p;return &win;}
void XPLMGetWindowGeometry(XPLMWindowID w,int *l,int *t,int *r,int *b){check();(void)w;*l=0;*t=270;*r=505;*b=0;}
void XPLMGetScreenBoundsGlobal(int *l,int *t,int *r,int *b){check();*l=0;*t=1080;*r=1920;*b=0;}
void XPLMSetWindowTitle(XPLMWindowID w,const char *s){check();(void)w;(void)s;}
void XPLMSetWindowResizingLimits(XPLMWindowID w,int a,int b,int c,int d){check();(void)w;(void)a;(void)b;(void)c;(void)d;}
void XPLMSetWindowPositioningMode(XPLMWindowID w,XPLMWindowPositioningMode p,int i){check();(void)w;(void)p;(void)i;}
void XPLMSetWindowIsVisible(XPLMWindowID w,int i){check();(void)w;(void)i;}
void XPLMBringWindowToFront(XPLMWindowID w){check();(void)w;}
void XPLMDestroyWindow(XPLMWindowID w){check();(void)w;memset(&win,0,sizeof win);}
void XPLMSetGraphicsState(int a,int b,int c,int d,int e,int f,int g){check();(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;}
void XPLMDrawString(float *rgb,int x,int y,const char *s,int *wrap,XPLMFontID font){
    check();(void)rgb;(void)x;(void)y;(void)wrap;(void)font;
    size_t end=strlen(labels);
    if(end<sizeof labels-1)snprintf(labels+end,sizeof labels-end,"%s\n",s);
    ++drawn;
}
#include "panel.inc"
#include "../network.inc"
#include <XPLMCamera.h>
static XPLMCameraControl_f mockCamera;
int XPLMIsCameraBeingControlled(XPLMCameraControlDuration *p){
    check();if(p)*p=1;return mockCamera!=NULL;
}
void XPLMReadCameraPosition(XPLMCameraPosition_t *p){
    check();if(p)*p=(XPLMCameraPosition_t){.heading=80,.pitch=-6,.zoom=1};
}
TEST int x_camera(float *v){
    if(!mockCamera)return 0;
    XPLMCameraPosition_t pose={0};
    int got=mockCamera(&pose,0,NULL);
    if(v)memcpy(v,&pose,sizeof pose);
    return got;
}
void XPLMControlCamera(XPLMCameraControlDuration a,XPLMCameraControl_f f,void *p){
    check();(void)a;(void)p;mockCamera=f;
}
void XPLMDontControlCamera(void){
    check();if(mockCamera)mockCamera(NULL,1,NULL);mockCamera=NULL;
}
XPLMCommandRef XPLMCreateCommand(const char *name,const char *label){
    check();(void)name;(void)label;return (XPLMCommandRef)"mock";
}
void XPLMRegisterCommandHandler(XPLMCommandRef c,XPLMCommandCallback_f cb,int b,void *p){check();(void)c;(void)cb;(void)b;(void)p;}
void XPLMUnregisterCommandHandler(XPLMCommandRef c,XPLMCommandCallback_f cb,int b,void *p){check();(void)c;(void)cb;(void)b;(void)p;}
TEST int x_link(const wchar_t *driver,const wchar_t *label){return (int)link_type(driver,label);}
TEST int x_usb(int last,int tether){
    Networks n={0};n.count=4;
    strcpy(n.ip[0],"169.254.3.1");n.kind[0]=LINK_ANDROID;
    strcpy(n.ip[1],"192.168.1.2");n.kind[1]=LINK_LAN;
    strcpy(n.ip[2],"192.168.99.7");n.kind[2]=LINK_USB;
    strcpy(n.ip[3],"172.20.10.3");n.kind[3]=tether?LINK_APPLE:LINK_LAN;
    return usb_link(&n,last);
}
