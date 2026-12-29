/* All simulator APIs are called on the flight loop thread. The HTTP thread
   submits only indices from a fixed table. No path, duration, value, pointer
   or flight control data is ever taken from a browser. */
#include "pocket.h"
#include "controls.h"
#include <XPLMUtilities.h>
#include <XPLMDataAccess.h>
#include <bcrypt.h>
#include <stdio.h>
#include <string.h>

typedef struct {const char *id,*path;uint32_t mask;} Binding;
static const Binding actions[ACTIONS]={
#include "actions.inc"
};
typedef struct {const char *path;float threshold;} Lamp;
static const Lamp lights[LAMPS]={
#include "lamps.inc"
};
#include "tablet.inc"
static struct {
    unsigned epoch;
    uint64_t nextFind,nextRead,nextPress;
    XPLMCommandRef ref[ACTIONS];
    XPLMDataRef lamp[LAMPS];
    XPLMDataTypeID type[LAMPS];
} sim;
typedef struct {
    unsigned epoch;
    uint32_t known,lit;
    int bank,family,power;
    unsigned page;
    char map[ACTIONS+1];
} Indicators;
typedef struct {
    uint64_t seq,deadline;
    int action,result;
    unsigned epoch,page;
    bool running;
} Pending;
static SRWLOCK gate=SRWLOCK_INIT;
static Indicators published;
static Pending jobs[MAX_CLIENTS];
static uint64_t serial;
static char key[33];
static const char hex[]="0123456789abcdef";

/* The key is immutable from worker creation to join. It is exposed only in
   the simulator's on-demand QR code. Never include it in a log or webpage. */
void control_start(void) {
    control_stop();
    unsigned char b[16];
    if(BCryptGenRandom(NULL,b,sizeof b,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0) {
        for(size_t i=0;i<sizeof b;i++) {
            key[i*2]=hex[b[i]>>4];key[i*2+1]=hex[b[i]&15];
        }
    }else plugin_log("Control pairing unavailable. LAN is view only.\n");
    SecureZeroMemory(b,sizeof b);
}
void control_stop(void) {
    SecureZeroMemory(key,sizeof key);
    memset(jobs,0,sizeof jobs);memset(&sim,0,sizeof sim);
    memset(&published,0,sizeof published);memset(&tablet,0,sizeof tablet);
}
const char *control_key(void) {return key;}
bool control_auth(const char *v,bool local) {
    if(!v)return false;
    if(local&&!strcmp(v,"local"))return true;
    if(!*key||strlen(v)!=sizeof key-1)return false;
    volatile unsigned char delta=0;
    for(size_t i=0;i<sizeof key-1;i++)delta|=(unsigned char)(v[i]^key[i]);
    return !delta;
}
static bool ready(const Status *s,unsigned epoch,uint64_t now) {
    return epoch && s->epoch==epoch && (s->family==ZIBO || s->family==LEVELUP) &&
        s->state==STREAMING && s->when && now<=s->when+1100;
}
bool control_info(unsigned epoch,char *buf,size_t size) {
    AcquireSRWLockShared(&gate);
    Indicators s=published;
    ReleaseSRWLockShared(&gate);
    if(!s.epoch||s.epoch!=epoch)return false;
    int n=snprintf(buf,size,"{\"epoch\":%u,\"known\":%u,\"lit\":%u,\"bank\":%d,\"map\":\"%s\",\"family\":%d,\"power\":%d,\"page\":%u}",
        s.epoch,s.known,s.lit,s.bank,s.map,s.family,s.power,s.page);
    return n>0&&(size_t)n<size;
}
int control_submit(int slot,const char *id,unsigned epoch,unsigned page) {
    if(!id || !*id || strlen(id)>=48)return 400;
    int i=0;
    while(i<ACTIONS && strcmp(actions[i].id,id))i++;
    if(i>=ACTIONS)return 400;
    uint64_t now=GetTickCount64();
    Status s;web_status(&s);
    if(!ready(&s,epoch,now)||!(actions[i].mask&web_controls()))return 409;
    int code=0,pending=0;
    AcquireSRWLockExclusive(&gate);
    for(int k=0;k<MAX_CLIENTS;k++)if(jobs[k].seq&&!jobs[k].result)pending++;
    if(pending>=8 || jobs[slot].seq)code=429;
    else if(published.epoch!=epoch)code=409;
    else if(i>=EFB_FIRST && (!page||page!=published.page))code=409;
    else if(i<EFB_FIRST && page)code=400;
    else if(published.map[i]!='1')code=404;
    else jobs[slot]=(Pending){++serial,now+650,i,0,epoch,page,false};
    ReleaseSRWLockExclusive(&gate);
    return code;
}
void control_drop(int slot) {
    AcquireSRWLockExclusive(&gate);
    jobs[slot]=(Pending){0};
    ReleaseSRWLockExclusive(&gate);
}
int control_result(int slot) {
    uint64_t now=GetTickCount64();
    AcquireSRWLockExclusive(&gate);
    Pending *p=jobs+slot;
    int result=p->result;
    if(!result && (!p->seq || (!p->running && now>=p->deadline)))result=408;
    if(result)*p=(Pending){0};
    ReleaseSRWLockExclusive(&gate);
    return result;
}
/* Resolve handles only while a controller is visible. Retry absent handles
   as aircraft plugins may finish initialization late. */
static void resolve(uint64_t now) {
    for(int i=0;i<ACTIONS;i++)if(!sim.ref[i])
        sim.ref[i]=XPLMFindCommand(actions[i].path);
    for(int i=0;i<LAMPS;i++)if(!sim.lamp[i]){
        sim.lamp[i]=XPLMFindDataRef(lights[i].path);
        if(sim.lamp[i])sim.type[i]=XPLMGetDataRefTypes(sim.lamp[i]);
    }
    tablet_resolve();
    sim.nextFind=now+3000;
}
static void indicators(uint64_t now,int family,uint32_t mask) {
    Indicators v={0};v.epoch=sim.epoch;v.bank=-1;v.family=family;v.power=-1;
    if(mask&EFB_BIT){
        tablet_read();v.power=tablet.current.power;v.page=tablet.page;
    }
    for(int i=0;i<ACTIONS;i++)
        v.map[i]=sim.ref[i]&&(i<EFB_FIRST||(v.page&&tablet_allowed(i)))?'1':'0';
    for(int i=0;i<LAMPS;i++){
        if(!sim.lamp[i])continue;
        float value;
        if(sim.type[i]&xplmType_Float)value=XPLMGetDataf(sim.lamp[i]);
        else if(sim.type[i]&xplmType_Int)value=(float)XPLMGetDatai(sim.lamp[i]);
        else if(sim.type[i]&xplmType_Double)value=(float)XPLMGetDatad(sim.lamp[i]);
        else continue;
        v.known|=BIT(i);
        if(i==BANK_INDEX){
            if(value>=0 && value<=4)v.bank=(int)(value+.5f);
        }else if(value>=lights[i].threshold)v.lit|=BIT(i);
    }
    AcquireSRWLockExclusive(&gate);published=v;ReleaseSRWLockExclusive(&gate);
    sim.nextRead=now+28;
}
void control_tick(void) {
    Status s;web_status(&s);
    if(s.epoch!=sim.epoch){
        memset(&sim,0,sizeof sim);memset(&tablet,0,sizeof tablet);sim.epoch=s.epoch;
        AcquireSRWLockExclusive(&gate);
        published=(Indicators){0};
        for(int i=0;i<MAX_CLIENTS;i++)if(jobs[i].seq&&!jobs[i].result)jobs[i].result=409;
        ReleaseSRWLockExclusive(&gate);
    }
    uint64_t now=GetTickCount64();
    uint32_t mask=web_controls();
    if(!mask||!ready(&s,s.epoch,now))return;
    if(now>=sim.nextFind)resolve(now);
    if(now>=sim.nextRead)indicators(now,s.family,mask);
    if(now<sim.nextPress)return;
    /* Oldest first, one detent or key per tick. Do not hold a lock over
       XPLMCommandOnce, which can synchronously call another plugin. */
    int index=-1;
    Pending work={0};
    AcquireSRWLockExclusive(&gate);
    for(int i=0;i<MAX_CLIENTS;i++){
        Pending *p=jobs+i;
        if(!p->seq||p->result||p->running)continue;
        if(now>=p->deadline){p->result=408;continue;}
        if(s.epoch!=p->epoch||!(mask&actions[p->action].mask)){p->result=409;continue;}
        if(index<0||p->seq<work.seq){index=i;work=*p;}
    }
    if(index>=0)jobs[index].running=true;
    ReleaseSRWLockExclusive(&gate);
    if(index<0)return;
    XPLMCommandRef ref=sim.ref[work.action];
    int result=404;
    if(work.action>=EFB_FIRST)tablet_read();
    if(work.action>=EFB_FIRST && (work.page!=tablet.page||!tablet_allowed(work.action)))result=409;
    else if(work.action>=EFB_FIRST && now<tablet.nextTap)result=429;
    else if(ref&&GetTickCount64()<work.deadline){
        XPLMCommandOnce(ref);
        if(work.action>=EFB_FIRST)tablet.nextTap=now+95;
        result=204;
        sim.nextPress=now+20;sim.nextRead=0;
    }else if(ref)result=408;
    AcquireSRWLockExclusive(&gate);
    if(jobs[index].seq==work.seq)jobs[index].result=result;
    ReleaseSRWLockExclusive(&gate);
}
