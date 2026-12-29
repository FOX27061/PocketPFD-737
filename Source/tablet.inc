/* Evaluated only on X-Plane's main thread. A mirrored tablet cannot choose
   arbitrary commands. Every key must be currently enabled in the cockpit. */
enum TabletKey {TP_POWER,TP_PAD,TP_MENU,TP_LINE,TP_PERF,TP_LEFT,TP_RIGHT,TP_BACK,TP_HOME,TP_SPEC,TP_INFO,TP_AVI};
static const struct {unsigned char group,index;} touchKeys[ACTIONS-EFB_FIRST]={
#include "tabkeys.inc"
};
enum {T_MENU,T_LINE,T_PERF,T_NAV,T_NAV2,T_INFO,T_PAD,T_ARROWS,T_LEFT,T_RIGHT,
      T_POWER,T_BOOT,T_PAGE,T_MENU_PAGE,T_APP,T_POWERED,T_APP_HOME,T_COUNT};
static const char *const tabletNames[T_COUNT]={
    "tab_manip/menu","tab_manip/line","tab_manip/perf","tab_manip/nav","tab_manip/nav2","tab_manip/info",
    "tab/numpad_act","tab/arrows_enable","tab/arrows_left","tab/arrows_right","tab/power",
    "tab/boot_active","tab/page","tab/menu_page",
    "avitab/panel_enabled","avitab/panel_powered","avitab/is_in_menu"
};
typedef struct {
    uint32_t active[T_COUNT];
    int power;
} TouchState;
typedef struct {
    XPLMDataRef refs[T_COUNT];
    XPLMDataTypeID types[T_COUNT];
    TouchState current;
    unsigned page;
    uint64_t nextTap;
} Tablet;
static Tablet tablet;
static unsigned pageSerial;
static void tablet_resolve(void){
    for(int i=0;i<T_COUNT;i++)if(!tablet.refs[i]){
        char path[80];snprintf(path,sizeof path,"%s%s",i>=T_APP?"":"laminar/B738/",tabletNames[i]);
        tablet.refs[i]=XPLMFindDataRef(path);
        if(tablet.refs[i])tablet.types[i]=XPLMGetDataRefTypes(tablet.refs[i]);
    }
}
static void tablet_read(void){
    TouchState s={0};s.power=-1;
    for(int i=0;i<T_COUNT;i++){
        XPLMDataRef ref=tablet.refs[i];if(!ref)continue;
        XPLMDataTypeID type=tablet.types[i];
        if(i<=T_PERF){
            int length=i==T_MENU?8:i==T_LINE?10:16;
            if(type&xplmType_FloatArray){
                float data[16]={0};
                int n=XPLMGetDatavf(ref,data,0,length);
                for(int j=0;j<n&&j<length;j++)if(data[j]>.5f)s.active[i]|=BIT(j);
            }else if(type&xplmType_IntArray){
                int data[16]={0};
                int n=XPLMGetDatavi(ref,data,0,length);
                for(int j=0;j<n&&j<length;j++)if(data[j]>0)s.active[i]|=BIT(j);
            }
        }else{
            float value;
            if(type&xplmType_Float)value=XPLMGetDataf(ref);
            else if(type&xplmType_Int)value=(float)XPLMGetDatai(ref);
            else if(type&xplmType_Double)value=(float)XPLMGetDatad(ref);
            else continue;
            s.active[i]=(i==T_PAGE||i==T_MENU_PAGE)?(value>=0 && value<500000?(unsigned)(value*1000.0f+.5f):0):value>.5f;
            if(i==T_POWER)s.power=(int)s.active[i];
        }
    }
    if(!tablet.page||memcmp(&s,&tablet.current,sizeof s)!=0){
        tablet.current=s;
        if(!++pageSerial)++pageSerial;
        tablet.page=pageSerial;
    }
}
static bool tablet_allowed(int i){
    if(i<EFB_FIRST||i>=ACTIONS||!tablet.page)return false;
    unsigned kind=touchKeys[i-EFB_FIRST].group;
    unsigned n=touchKeys[i-EFB_FIRST].index;
    const uint32_t *a=tablet.current.active;
    if(kind==TP_POWER)return tablet.current.power==0&&!a[T_BOOT]; /* start a dark EFB only */
    if(tablet.current.power!=1||a[T_BOOT])return false;
    if(a[T_PAD])return kind==TP_PAD;
    /* AviTab is a separate embedded app. Never let a touch pass through to
       the underlying EFB icons, even if no app commands are registered. */
    if(a[T_APP]&&a[T_MENU_PAGE]==11000){
        if(kind==TP_BACK||kind==TP_HOME)return a[T_NAV]!=0;
        return kind==TP_AVI && tablet.refs[T_APP_HOME] && a[T_POWERED] && !a[T_APP_HOME];
    }
    switch(kind){
        case TP_MENU:return (a[T_MENU]&BIT(n))!=0;
        case TP_LINE:return (a[T_LINE]&BIT(n))!=0;
        case TP_PERF:return (a[T_PERF]&BIT(n))!=0;
        case TP_LEFT:return a[T_ARROWS]&&a[T_LEFT];
        case TP_RIGHT:return a[T_ARROWS]&&a[T_RIGHT];
        case TP_BACK:case TP_HOME:return a[T_NAV]!=0;
        case TP_SPEC:return a[T_NAV2]!=0;
        case TP_INFO:return a[T_INFO]!=0;
        default:return false;
    }
}
