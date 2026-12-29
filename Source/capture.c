/*
 * Read pixels only inside X-Plane's cockpit rendering callbacks.
 * No screen capture, file playback, instrument synthesis or texture-ID search.
 */
#include "pocket.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <XPLMDisplay.h>
#include <XPLMPlanes.h>
#include <XPLMDataAccess.h>
#include <GL/gl.h>
#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_PIXEL_PACK_BUFFER 0x88EB
#define GL_PIXEL_PACK_BUFFER_BINDING 0x88ED
#define GL_SAMPLES 0x80A9
#endif
typedef void (APIENTRY *BindFunc)(GLenum,GLuint);
typedef struct {
    XPLMDataRef pass,reverse,viewport,bridge,external,view;
    uint64_t sampleAt;
    unsigned sampleBase;
    Status status;
    uint64_t due[3],refresh,probe,started,lastSeen,lastCheck,lastLit;
    unsigned printed;
    int registered,requested,selected;
} Capture;
static Capture cap;
static unsigned generation;
static int choice,rate;
static bool keepLive=true,composite;
static uint64_t micros(void) {
    static LONGLONG frequency;
    LARGE_INTEGER value;
    if(!frequency){QueryPerformanceFrequency(&value);frequency=value.QuadPart;}
    QueryPerformanceCounter(&value);
    return (uint64_t)(value.QuadPart/frequency)*1000000+
           (uint64_t)(value.QuadPart%frequency)*1000000/(uint64_t)frequency;
}
/* A ceiling, never a target for synthetic or repeated frames. Exact QPC
   deadlines avoid losing every second sim callback at e.g. 30 or 60 Hz. */
static unsigned target(int pixels) {
    return rate ? (unsigned)rate : pixels>9000000?20:pixels>3000000?30:pixels>1500000?45:60;
}
int capture_rate(int next) {
    if(next>=0){
        rate=next==30||next==60||next==20?next:0;
        memset(cap.due,0,sizeof cap.due);
    }
    return rate;
}
/* Keep normal rendering untouched. When a native outside view does not
   provide live gauges the camera module can supply a supported live view. */
bool capture_outside(int toggle) {
    if(toggle){
        keepLive=!keepLive;cap.status.autoPanel=keepLive;
        web_report(&cap.status);
    }
    return keepLive;
}
static void view_tick(void) {
    unsigned outside=(cap.external&&XPLMGetDatai(cap.external))?1u:0u;
    unsigned automatic=camera_automatic();
    unsigned camera=(unsigned)camera_active();
    if(outside!=cap.status.external||automatic!=cap.status.force||cap.status.camera!=camera){
        cap.status.external=outside;cap.status.force=automatic;cap.status.camera=camera;
        web_report(&cap.status);
    }
}
const Display displays[SCREEN_COUNT]={
#include "screens.inc"
};

/* Only the identified 737 mods share this particular 4 x 4 tile layout. */
static int aircraft(void) {
    char file[512]={0},path[2048]={0};
    XPLMGetNthAircraftModel(0,file,path);
    for (char *p=path;*p;p++) {
        if(*p=='\\')*p='/';
        *p=(char)tolower((unsigned char)*p);
    }
    const char *base=strrchr(path,'/');
    base=base?base+1:path;
    if(!*base)base=file;
    const char *variants[]={"737_60ng.acf","737_70ng.acf","737_80ng.acf","737_90ng.acf","737_9eng.acf"};
    for(size_t i=0;i<sizeof variants/sizeof variants[0];i++)
        if(!_stricmp(base,variants[i]))return LEVELUP;
    if(!_stricmp(base,"b738_4k.acf"))return ZIBO;
    if(!_stricmp(base,"b738.acf") || !_stricmp(base,"b738_2k.acf")){
        if(strstr(path,"/boeing 737-800/"))return NO_PLANE;
        if(strstr(path,"zibo") || strstr(path,"737-800x") || strstr(path,"738x") ||
           XPLMFindDataRef("laminar/B738/autopilot/mcp_hdg_dial"))return ZIBO;
        /* Renamed installation. Additional guard: the default 737 has a
           2048x1024 atlas, which never passes our square viewport test. */
        return ZIBO;
    }
    return NO_PLANE;
}
static void report(int state) {
    cap.status.state=state;
    web_report(&cap.status);
}
static bool proc_ok(PROC p) {return (uintptr_t)p>3 && (uintptr_t)p!=UINTPTR_MAX;}
/* Isolate all pack parameters, including a PBO left bound by a caller. */
typedef struct {
    int fbo,read,pack,oldBuffer;
    BindFunc bindFbo,bindPbo;
    bool changed;
} Reader;
static bool open_reader(Reader *r) {
    if(!wglGetCurrentContext())return false;
    memset(r,0,sizeof *r);
    PROC p=wglGetProcAddress("glBindFramebuffer");
    int bridge=cap.bridge?XPLMGetDatai(cap.bridge):0;
    if(proc_ok(p)){
        r->bindFbo=(BindFunc)(void*)p;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&r->fbo);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&r->read);
        if(bridge && r->fbo!=bridge)return false;
        if(!r->fbo)return false; /* Never the desktop's default framebuffer. */
        int samples=0;
        glGetIntegerv(GL_SAMPLES,&samples);
        if(samples>1)return false;
    } else if(bridge || GetObjectType(wglGetCurrentDC())!=OBJ_MEMDC) {
        /* Windows software GL bitmap DC is useful for isolated regression tests. */
        return false;
    }
    p=wglGetProcAddress("glBindBuffer");
    if(proc_ok(p)){
        r->bindPbo=(BindFunc)(void*)p;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&r->pack);
        if(r->pack)r->bindPbo(GL_PIXEL_PACK_BUFFER,0);
    }
    if(r->fbo!=r->read)r->bindFbo(GL_READ_FRAMEBUFFER,(GLuint)r->fbo);
    glGetIntegerv(GL_READ_BUFFER,&r->oldBuffer);
    if(r->fbo && r->oldBuffer!=GL_COLOR_ATTACHMENT0) {
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        r->changed=true;
    }
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);
    glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    return true;
}
static void close_reader(const Reader *r) {
    glPopClientAttrib();
    if(r->changed)glReadBuffer((GLenum)r->oldBuffer);
    if(r->fbo!=r->read)r->bindFbo(GL_READ_FRAMEBUFFER,(GLuint)r->read);
    if(r->pack)r->bindPbo(GL_PIXEL_PACK_BUFFER,(GLuint)r->pack);
}
#include "readback.inc"
/* The GL bridge stores the panel in bottom-left coordinates regardless of
   the projection's is_reverse_y flag. Only the final RGB encoder reverses rows.
   A single readback per tick covers the union of all requested displays.
   Gaps in the bounding rectangle never reach the network. */
static Box scale_box(Box b,int w) {
    return (Box){b.x*w/2048,b.y*w/2048,(b.r*w+2047)/2048,(b.t*w+2047)/2048};
}
static int gauges(XPLMDrawingPhase phase,int before,void *ref) {
    (void)phase;(void)before;(void)ref;
    if(!cap.registered||!cap.status.family)return 1;
    cap.status.callbacks++;
    uint32_t want=web_demand();
    if(!want){dispose_gpu();return 1;}
    uint64_t now=GetTickCount64();
    int pass=cap.pass?XPLMGetDatai(cap.pass):0;
    if(pass<0||pass>2)return 1;
    uint64_t tick=micros();
    if(tick+900<cap.due[pass])return 1;
    if(choice>0 && pass!=choice-1)return 1;
    /* Zibo and LevelUp publish the complete avionics on the lit pass. The
       albedo may have static markings even when all six screens are dark.
       Prefer lit, allow full/base-only bridges to take over after a short probe. */
    if(!cap.started)cap.started=now;
    if(!choice && pass!=2){
        if((cap.lastLit && now-cap.lastLit<750) || now-cap.started<85)return 1;
        if(cap.selected>=0 && pass!=cap.selected && now-cap.lastSeen<750)return 1;
    }
    int vp[4]={0};
    if(!cap.viewport || XPLMGetDatavi(cap.viewport,vp,0,4)!=4)memset(vp,0,sizeof vp);
    int w=vp[2]-vp[0],h=vp[3]-vp[1];
    if(vp[0]||vp[1]||w!=h||(w!=2048&&w!=1024&&w!=4096)){
        /* Some bridges expose a window-sized viewport dataref during panel drawing. */
        if(!wglGetCurrentContext())return 1;
        glGetIntegerv(GL_VIEWPORT,vp);w=vp[2];h=vp[3];
    }
    unsigned bit=1u<<pass;
    if(!(cap.printed&bit)){
        cap.printed|=bit;
        plugin_log("Panel pass %d, viewport %dx%d at %d,%d, Y reverse %d, bridge %d.\n",
            pass,w,h,vp[0],vp[1],cap.reverse?XPLMGetDatai(cap.reverse):0,cap.bridge?XPLMGetDatai(cap.bridge):0);
    }
    if(vp[0]||vp[1]||w!=h||(w!=2048 && w!=1024 && w!=4096)){
        cap.due[pass]=tick+240000;
        return 1;
    }
    Box area={w,h,0,0};
    Box boxes[SCREEN_COUNT];
    for(int i=0;i<SCREEN_COUNT;i++)if(want&BIT(i)){
        const Display *d=&displays[i];
        Box b=scale_box(cap.status.family==LEVELUP?d->levelup:d->zibo,w);
        if(b.x<0||b.y<0||b.r>w||b.t>h||b.x>=b.r||b.y>=b.t)return 1;
        if(b.x<area.x)area.x=b.x;
        if(b.y<area.y)area.y=b.y;
        if(b.r>area.r)area.r=b.r;
        if(b.t>area.t)area.t=b.t;
        boxes[i]=b;
    }
    int width=area.r-area.x,height=area.t-area.y;
    Frame *f=web_begin(width,height);
    if(!f)return 1;
    Reader reader;
    if(!open_reader(&reader)){
        web_end(false);
        if(!(cap.printed&8)){cap.printed|=8;plugin_log("No readable single-sample panel framebuffer on this pass.\n");}
        cap.due[pass]=tick+350000;
        if(now-cap.status.when>FRAME_TIMEOUT)report(NO_CONTEXT);
        return 1;
    }
    unsigned limit=target(width*height);
    uint64_t gap=1000000/limit,previous=cap.due[pass];
    /* Stay on the same cadence across jitter. Never catch up a backlog. */
    cap.due[pass]=previous && tick<previous+gap?previous+gap:tick+gap;
    cap.status.limit=limit;
    f->epoch=cap.status.epoch;f->when=now;f->mask=want;
    for(int i=0;i<SCREEN_COUNT;i++)if(want&BIT(i)){
        Box b=boxes[i];
        f->rect[i]=(Box){b.x-area.x,b.y-area.y,b.r-area.x,b.t-area.y};
    }
    unsigned previous_gpu=cap.status.gpu;
    bool fresh=read_pixels(&reader,area,f,pass);
    close_reader(&reader);
    if(pass==2)cap.lastLit=now;
    if(!fresh){
        web_end(false);
        if(pass!=2&&cap.selected<0)cap.selected=pass;
        return 1;
    }
    uint64_t elapsed=micros()-tick;
    if(!cap.sampleAt||previous_gpu!=cap.status.gpu||tick-cap.sampleAt>3000000)cap.status.readUs=(unsigned)elapsed;
    else cap.status.readUs=(unsigned)((cap.status.readUs*7+elapsed)/8);
    cap.status.samples++;
    if(!cap.sampleAt||tick-cap.sampleAt>3000000){
        cap.sampleAt=tick;cap.sampleBase=cap.status.samples;cap.status.fps10=0;
    }else if(tick-cap.sampleAt>=1000000){
        cap.status.fps10=(unsigned)((uint64_t)(cap.status.samples-cap.sampleBase)*10000000/(tick-cap.sampleAt));
        cap.sampleAt=tick;cap.sampleBase=cap.status.samples;
    }
    if(cap.selected!=pass){
        cap.selected=pass;
        plugin_log("Selected panel pass %d, streaming original panel pixels, %dpx atlas.\n",pass,w);
    }
    cap.lastSeen=now;
    cap.status.when=f->when;cap.status.pass=pass;cap.status.viewport=w;
    report(STREAMING);web_end(true);
    return 1;
}
/* In XP12 the post-gauge callbacks on this path unwind in reverse order.
   When AviTab is present, register before its per-aircraft panel is created.
   Retain the slot across aircraft changes. While idle, gauges() returns
   before SDK or GL work. Without AviTab we subscribe only on demand. */
void capture_composite(bool on){
    if(on&&!composite){
        composite=XPLMRegisterDrawCallback(gauges,xplm_Phase_Gauges,0,NULL)!=0;
        if(composite)plugin_log("Armed post-gauge capture for the AviTab overlay.\n");
    }else if(!on&&composite){
        XPLMUnregisterDrawCallback(gauges,xplm_Phase_Gauges,0,NULL);
        composite=false;
    }
}
static void detach(void) {
    dispose_gpu();
    if(cap.registered&&!composite)XPLMUnregisterDrawCallback(gauges,xplm_Phase_Gauges,0,NULL);
    cap.registered=0;
}
void capture_stop(void) {
    detach();
    memset(&cap,0,sizeof cap);
    cap.selected=-1;cap.status.pass=-1;cap.status.epoch=++generation;
    cap.status.mode=choice;cap.status.autoPanel=keepLive;
    report(WAIT_PLANE);
}
void capture_reset(void) {
    capture_stop();
    cap.requested=1;
}
void capture_mode(int mode) {
    choice=(mode>=0&&mode<=3)?mode:0;
    capture_reset();
}
void capture_tick(void) {
    uint64_t now=GetTickCount64();
    if(cap.requested || now>=cap.refresh){
        int family=aircraft();
        if(family!=cap.status.family || cap.requested){
            detach();
            cap.status.epoch=++generation;cap.status.family=family;cap.status.when=0;
            cap.requested=0;cap.selected=-1;cap.printed=0;cap.probe=0;
            cap.external=XPLMFindDataRef("sim/graphics/view/view_is_external");
            cap.view=XPLMFindDataRef("sim/graphics/view/view_type");
            cap.pass=XPLMFindDataRef("sim/graphics/view/panel_render_type");
            cap.reverse=XPLMFindDataRef("sim/graphics/view/is_reverse_y");
            cap.viewport=XPLMFindDataRef("sim/graphics/view/viewport");
            cap.bridge=XPLMFindDataRef("sim/graphics/view/current_gl_fbo");
            plugin_log("Source: %s.\n",family==ZIBO?"Zibo 737":family==LEVELUP?"LevelUp 737":"waiting for a supported 737");
            report(family?WAIT_SCREEN:WAIT_PLANE);
        }
        cap.refresh=now+3000;
    }
    if(!cap.status.family)return;
    int viewers=web_clients();
    view_tick();
    if(!viewers){
        if(cap.registered && now-cap.lastCheck>800){
            detach();cap.sampleAt=0;cap.status.fps10=0;cap.status.readUs=0;cap.status.when=0;cap.status.epoch=++generation;report(WAIT_SCREEN);
        }
        return;
    }
    cap.lastCheck=now;
    if(!cap.registered&&now>=cap.probe){
        cap.started=0;cap.selected=-1;cap.lastLit=0;cap.lastSeen=0;
        cap.registered=composite||XPLMRegisterDrawCallback(gauges,xplm_Phase_Gauges,0,NULL);
        report(cap.registered?WAIT_PANEL:NO_CALLBACK);
        cap.probe=now+2000;
    }
    if(cap.registered && cap.status.state==STREAMING && now-cap.status.when>FRAME_TIMEOUT)report(WAIT_PANEL);
}
