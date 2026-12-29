/* Pure driver identification. Never enumerate phones, change network
   settings, enable tethering or grant a connected adapter more access. */
#include <wchar.h>
static bool has_word(const wchar_t *text,const wchar_t *key){
    if(!text||!key||!*key)return false;
    size_t n=wcslen(key);
    for(;*text;text++)if(!_wcsnicmp(text,key,n))return true;
    return false;
}
static inline unsigned link_type(const wchar_t *driver,const wchar_t *label){
    #define NAMED(w) (has_word(driver,L##w)||has_word(label,L##w))
    if(NAMED("Apple Mobile Device")||NAMED("iPhone")||NAMED("iPad"))return LINK_APPLE;
    if(NAMED("RNDIS")||NAMED("Remote NDIS")||NAMED("RemoteNDIS")||NAMED("USB tether")||
       NAMED("Android USB")||NAMED("USB 网络共享")||NAMED("远程 NDIS"))return LINK_ANDROID;
    if(NAMED("USB")||NAMED("CDC NCM")||NAMED("CDC-NCM")||NAMED("UsbNcm"))return LINK_USB;
    #undef NAMED
    return LINK_LAN;
}
static inline int usb_link(const Networks *n,int after){
    if(n->count<=0)return -1;
    /* Prefer actual tethering drivers to a USB Ethernet dongle. */
    int fallback=-1;
    for(int j=1;j<=n->count;j++){
        int i=(after+j)%n->count;
        if(!n->kind[i]||!strncmp(n->ip[i],"169.254.",8))continue;
        if(after>=0||n->kind[i]!=LINK_USB)return i;
        if(fallback<0)fallback=i;
    }
    return fallback;
}
