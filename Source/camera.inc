/* Keep the aircraft's own panel rendered with the SDK's 3-D camera.
   No changes to pilot position, art controls, aircraft files, or key bindings.
   Each view can be selected from the menu or assigned to a joystick button. */
#include <XPLMCamera.h>
#include <XPLMDataAccess.h>
#include <math.h>
enum { CAM_TAIL=1,CAM_LEFT,CAM_RIGHT,CAM_FRONT,CAM_ORBIT,CAM_RETURN };
enum { V_3D=1026,V_CHASE=1017,V_CIRCLE=1018 };
static const char *const viewNames[]={"","tail","left","right","front","orbit","return"};
static const char *const viewTitles[]={"","Live view: Chase","Live view: Left wing","Live view: Right wing",
    "Live view: Front","Live view: Orbit","Return to cockpit"};
static const char *const moveNames[]={"left","right","up","down","forward","backward","zoom_in","zoom_out"};
static struct {
    XPLMCommandRef commands[CAM_RETURN+1],inside,native[2],move[8];
    XPLMDataRef xyz[3],psi,view,vr;
    int pending,owned,automatic,observed,attempted,adjust;
    uint64_t start,deadline,seen,idle,moved,adapt;
    double azimuth,height,distance,zoom,circle;
    bool busy,holding[8];
} cam;
static double clamp_cam(double x,double low,double high){
    return x<low?low:x>high?high:x;
}
static void camera_done(void){
    cam.owned=cam.pending=cam.automatic=0;cam.idle=0;
}
static int position_camera(XPLMCameraPosition_t *out,int lost,void *ref){
    (void)ref;
    if(lost||!out||!cam.owned){camera_done();return 0;}
    /* X-Plane local coordinates: X east, Y up, Z south. Track the current
       aircraft position without rolling the horizon. Keep the camera close
       to the flight deck, particularly when looking over the tail, because
       X-Plane culls even the 3-D panel at a distance. */
    double h=XPLMGetDataf(cam.psi),angle=cam.azimuth;
    if(cam.automatic==V_CIRCLE)angle+=cam.circle-h;
    else if(cam.owned==CAM_ORBIT)angle+=fmod((GetTickCount64()-cam.start)*.008,360.0);
    double forward=cos(angle*.017453292519943295);
    double range=clamp_cam(33.0-6.5*forward+cam.distance-3.5*cam.adjust,22.5,40);
    double up=clamp_cam(cam.height+1.5*forward,1.5,16.0);
    double heading=fmod(h+angle+720.0,360.0);
    double r=heading*.017453292519943295;
    double zoom=clamp_cam(range/38.5*cam.zoom,.56,2.2);
    *out=(XPLMCameraPosition_t){
      .x=(float)(XPLMGetDatad(cam.xyz[0])-sin(r)*range),
      .y=(float)(XPLMGetDatad(cam.xyz[1])+up),
      .z=(float)(XPLMGetDatad(cam.xyz[2])+cos(r)*range),
      .pitch=(float)(-atan2(up,range)*57.29577951308232),
      .heading=(float)heading,.roll=0,.zoom=(float)zoom};
    return 1;
}
static void camera_release(void){
    bool owned=cam.owned!=0;
    camera_done();
    if(owned)XPLMDontControlCamera();
}
static void local_view(XPLMCommandRef view){
    if(!view)return;
    cam.busy=true;XPLMCommandOnce(view);cam.busy=false;
}
static bool camera_available(void){
    return cam.inside&&cam.xyz[0]&&cam.xyz[1]&&cam.xyz[2]&&cam.psi&&cam.view&&
           (!cam.vr||!XPLMGetDatai(cam.vr));
}
static void start_position(int preset,int automatic){
    cam.azimuth=preset==CAM_LEFT?76:preset==CAM_RIGHT?-76:preset==CAM_FRONT?148:preset==CAM_ORBIT?28:0;
    cam.distance=0;cam.zoom=1;cam.adjust=0;
    cam.height=preset==CAM_TAIL?6.8:preset==CAM_ORBIT?7.3:6;
    if(automatic==V_CIRCLE){
        XPLMCameraPosition_t current={0};XPLMReadCameraPosition(&current);
        cam.azimuth=0;cam.circle=current.heading;
        cam.height=clamp_cam(-current.pitch*.58,3,12);
    }
    cam.start=GetTickCount64();cam.adapt=cam.start+900;cam.idle=0;
    cam.automatic=automatic;
    if(cam.owned)cam.owned=preset;
    else{
        cam.pending=preset;cam.deadline=cam.start+2400;
        if(XPLMGetDatai(cam.view)!=V_3D)local_view(cam.inside);
    }
}
static void camera_request(int preset){
    if(preset<1||preset>CAM_RETURN)return;
    if(preset==CAM_RETURN){
        camera_release();local_view(cam.inside);return;
    }
    Status state;web_status(&state);
    if(state.family&&camera_available())start_position(preset,0);
}
static int camera_command(XPLMCommandRef c,XPLMCommandPhase phase,void *ref){
    (void)c;
    if(phase==xplm_CommandBegin)camera_request((int)(intptr_t)ref);
    return 0;
}
/* A normal cockpit selection always releases a live camera, including when
   X-Plane already considers the current view a 3-D cockpit view. */
static int return_command(XPLMCommandRef c,XPLMCommandPhase phase,void *ref){
    (void)c;(void)ref;
    if(!cam.busy&&phase==xplm_CommandBegin)camera_release();
    return 1;
}
/* Honor the stock view movement commands only while our camera owns the view.
   Return the same handling decision for all phases of each key/hat press. */
static int move_command(XPLMCommandRef c,XPLMCommandPhase phase,void *ref){
    (void)c;int id=(int)(intptr_t)ref;
    if(phase==xplm_CommandBegin)cam.holding[id]=cam.owned!=0;
    if(!cam.holding[id])return 1;
    if(phase==xplm_CommandEnd){cam.holding[id]=false;return 0;}
    if(!cam.owned)return 0;
    uint64_t now=GetTickCount64();
    double dt=phase==xplm_CommandBegin?.05:clamp_cam((now-cam.moved)*.001,.004,.09);
    cam.moved=now;
    double move=dt*((id&1)?-1:1);
    switch(id/2){
        case 0:cam.azimuth=fmod(cam.azimuth+move*54,360.0);break;
        case 1:cam.height=clamp_cam(cam.height+move*9,2,15);break;
        case 2:cam.distance=clamp_cam(cam.distance-move*8,-7,3);break;
        case 3:cam.zoom=clamp_cam(cam.zoom+move*.65,.75,2.15);break;
    }
    return 0;
}
static void camera_begin(void){
    memset(&cam,0,sizeof cam);
    cam.xyz[0]=XPLMFindDataRef("sim/flightmodel/position/local_x");
    cam.xyz[1]=XPLMFindDataRef("sim/flightmodel/position/local_y");
    cam.xyz[2]=XPLMFindDataRef("sim/flightmodel/position/local_z");
    cam.view=XPLMFindDataRef("sim/graphics/view/view_type");
    cam.psi=XPLMFindDataRef("sim/flightmodel/position/psi");
    cam.vr=XPLMFindDataRef("sim/graphics/VR/enabled");
    cam.inside=XPLMFindCommand("sim/view/3d_cockpit_cmnd_look");
    cam.native[0]=XPLMFindCommand("sim/view/chase");cam.native[1]=XPLMFindCommand("sim/view/circle");
    if(cam.inside)XPLMRegisterCommandHandler(cam.inside,return_command,1,NULL);
    for(int i=1;i<=CAM_RETURN;i++){
        char path[64],label[84];
        snprintf(path,sizeof path,"pocketpfd/view/%s",viewNames[i]);
        snprintf(label,sizeof label,"PocketPFD 737 - %s",viewTitles[i]);
        cam.commands[i]=XPLMCreateCommand(path,label);
        if(cam.commands[i])XPLMRegisterCommandHandler(cam.commands[i],camera_command,1,(void*)(intptr_t)i);
    }
    for(int i=0;i<8;i++){
        char path[64];snprintf(path,sizeof path,"sim/general/%s",moveNames[i]);
        cam.move[i]=XPLMFindCommand(path);
        if(cam.move[i])XPLMRegisterCommandHandler(cam.move[i],move_command,1,(void*)(intptr_t)i);
    }
}
static void camera_end(void){
    camera_release();
    for(int i=1;i<=CAM_RETURN;i++)if(cam.commands[i])
        XPLMUnregisterCommandHandler(cam.commands[i],camera_command,1,(void*)(intptr_t)i);
    for(int i=0;i<8;i++)if(cam.move[i])
        XPLMUnregisterCommandHandler(cam.move[i],move_command,1,(void*)(intptr_t)i);
    if(cam.inside)XPLMUnregisterCommandHandler(cam.inside,return_command,1,NULL);
}
static void camera_tick(void){
    if(!cam.view)return;
    int view=XPLMGetDatai(cam.view);
    uint64_t now=GetTickCount64();
    if(view!=cam.observed){cam.observed=view;cam.seen=now;cam.attempted=0;}
    if(!cam.owned&&!cam.pending&&view!=V_CHASE&&view!=V_CIRCLE)return;
    if(!camera_available()){if(cam.owned||cam.pending)camera_release();return;}
    Status state;web_status(&state);
    if(!state.family){camera_release();return;}
    int viewers=web_clients();
    if(cam.owned){
        if(view!=V_3D){camera_release();return;}
        if(cam.automatic){
            if(viewers)cam.idle=0;else if(!cam.idle)cam.idle=now;
            if(!capture_outside(0)||(cam.idle&&now-cam.idle>=2800)){
                int source=cam.automatic;
                camera_release();local_view(cam.native[source==V_CIRCLE]);return;
            }
        }
        if(viewers&&now>=cam.adapt&&cam.adjust<2&&(!state.when||now-state.when>700)){
            cam.adjust++;cam.adapt=now+1000;
        }
        return;
    }
    if(!cam.pending){
        /* Act only in native Chase/Circle, when there is demand, no other
           plugin owns the native camera, and regular drawing has stopped.
           Tower, free-camera, VR and other third-party views are left alone. */
        if(!viewers||!capture_outside(0)||cam.attempted||now-cam.seen<450||
           (state.when&&now-state.when<440)||XPLMIsCameraBeingControlled(NULL))return;
        cam.attempted=1;
        start_position(view==V_CIRCLE?CAM_ORBIT:CAM_TAIL,view);
        return;
    }
    if(now>cam.deadline){camera_done();return;}
    if(view!=V_3D)return;
    cam.owned=cam.pending;cam.pending=0;cam.start=now;
    XPLMControlCamera(xplm_ControlCameraUntilViewChanges,position_camera,NULL);
    if(cam.owned)plugin_log("Live camera: %s%s.\n",viewNames[cam.owned],cam.automatic?" (automatic)":"");
}
int camera_active(void){return cam.owned;}
unsigned camera_automatic(void){return cam.automatic!=0;}
