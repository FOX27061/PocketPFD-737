#include "pocket.h"
#include <iphlpapi.h>
#include "network.inc"
#include <ipifcons.h>
#include <mstcpip.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "controls.h"
#include "page.inc" /* generated, no run-time files */

/* Bounded, single-threaded HTTP/SSE server. Never calls XPLM. */
static SRWLOCK lock=SRWLOCK_INIT;
static Status latest;
/* Single producer / single consumer. One readback may overlap compression.
   The drawing callback never waits and no unbounded frame queue is possible. */
static struct {volatile LONG state;Frame image;} slot[2];
static unsigned writing,reading;
static volatile LONG viewers[SCREEN_COUNT],demand,keyMask;
static Networks addresses;
static SOCKET listener=INVALID_SOCKET;
static HANDLE threadHandle;
static volatile LONG stopping,streams,refreshWanted;
static int port,lastError;

void web_report(const Status *s) {
    AcquireSRWLockExclusive(&lock);latest=*s;ReleaseSRWLockExclusive(&lock);
}
void web_status(Status *s) {
    AcquireSRWLockShared(&lock);*s=latest;ReleaseSRWLockShared(&lock);
}
int web_clients(void) {return (int)InterlockedCompareExchange(&streams,0,0);}
int web_wants(int side){return (int)InterlockedCompareExchange(&viewers[side],0,0);}
uint32_t web_demand(void){return (uint32_t)InterlockedCompareExchange(&demand,0,0);}
uint32_t web_controls(void){return (uint32_t)InterlockedCompareExchange(&keyMask,0,0);}
Frame *web_begin(int width,int height) {
    if(width<1||height<1||width>4096||height>4096)return NULL;
    if(InterlockedCompareExchange(&slot[writing].state,1,0)!=0)return NULL;
    Frame *f=&slot[writing].image;
    size_t bytes=(size_t)width*height*4;
    if(f->capacity<bytes){
        unsigned char *tmp=realloc(f->pixels,bytes);
        if(!tmp){InterlockedExchange(&slot[writing].state,0);return NULL;}
        f->pixels=tmp;f->capacity=bytes;
    }
    f->width=width;f->height=height;
    return f;
}
void web_end(bool publish) {
    InterlockedExchange(&slot[writing].state,publish?2:0);
    if(publish)writing^=1;
}
int web_last_error(void) {return lastError;}
void web_refresh(void){InterlockedExchange(&refreshWanted,1);}
void web_networks(Networks *n) {
    AcquireSRWLockShared(&lock); *n=addresses; ReleaseSRWLockShared(&lock);
}
static bool lan(uint32_t netip) {
    uint32_t a=ntohl(netip);
    return (a>>24)==127 || (a>>24)==10 || (a>>20)==0xAC1 || (a>>16)==0xC0A8 || (a>>16)==0xA9FE;
}
static void scan(void) {
    Networks n={0};
    ULONG bytes=16384;
    DWORD r=ERROR_BUFFER_OVERFLOW;
    IP_ADAPTER_ADDRESSES *base=NULL;
    int score[MAX_IP]={0};
    for(int t=0;t<3 && r==ERROR_BUFFER_OVERFLOW && bytes<=4*1024*1024;t++){
        free(base); base=calloc(1,bytes);
        if(!base) break;
        r=GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|
            GAA_FLAG_SKIP_DNS_SERVER|GAA_FLAG_INCLUDE_GATEWAYS,NULL,base,&bytes);
    }
    if(r==NO_ERROR && base) for(IP_ADAPTER_ADDRESSES *a=base;a;a=a->Next) {
        if(a->OperStatus!=IfOperStatusUp || a->IfType==IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for(IP_ADAPTER_UNICAST_ADDRESS *u=a->FirstUnicastAddress;u;u=u->Next) {
            if(!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family!=AF_INET) continue;
            IN_ADDR ip=((SOCKADDR_IN*)u->Address.lpSockaddr)->sin_addr;
            if(!lan(ip.s_addr) || ntohl(ip.s_addr)>>24==127) continue;
            char tmp[16]={0};
            if(!InetNtopA(AF_INET,&ip,tmp,sizeof tmp)) continue;
            unsigned kind=link_type(a->Description,a->FriendlyName);
            int priority=(a->FirstGatewayAddress?100:0)+(a->IfType==IF_TYPE_IEEE80211?30:
                       a->IfType==IF_TYPE_ETHERNET_CSMACD?20:0)+(a->Dhcpv4Enabled?8:0);
            if(ntohl(ip.s_addr)>>16==0xA9FE) priority-=80;
            int i=0;
            while(i<n.count && strcmp(tmp,n.ip[i])!=0) ++i;
            if(i<n.count) continue;
            for(i=0;i<n.count && score[i]>=priority;i++) {}
            if(i==MAX_IP) continue;
            if(n.count<MAX_IP) ++n.count;
            for(int j=n.count-1;j>i;j--) {
                score[j]=score[j-1];n.kind[j]=n.kind[j-1];memcpy(n.ip[j],n.ip[j-1],16);
            }
            score[i]=priority;n.kind[i]=(unsigned char)kind;memcpy(n.ip[i],tmp,16);
        }
    }
    free(base);
    AcquireSRWLockExclusive(&lock); addresses=n; ReleaseSRWLockExclusive(&lock);
}

#include "stream.inc"
enum State {REQUEST,REPLY,EVENTS,PENDING};
typedef struct {
    SOCKET fd;
    enum State state;
    unsigned lastSeq[SCREEN_COUNT],lastEpoch;
    uint32_t mask;
    bool legacy,controls,local;
    uint64_t lastIO,heartbeat,keyAt;
    char lastLights[554];
    char in[4096],out[1600];
    int used,sent,total,next;
    Packet *packet;
    const unsigned char *page;
    bool body;
} Client;
static Client clients[MAX_CLIENTS];
/* Subscriptions are modified only by the socket worker. One connection
   per device multiplexes any number of cockpit screens. */
static void subscribe(uint32_t mask,int delta){
    uint32_t live=0;
    for(int i=0;i<SCREEN_COUNT;i++){
        if(mask&BIT(i))InterlockedExchangeAdd(&viewers[i],delta);
        if(viewers[i]>0)live|=BIT(i);
    }
    InterlockedExchange(&demand,(LONG)live);
    InterlockedExchangeAdd(&streams,delta);
}
static uint32_t parse_list(const char *q){
    if(!q||strncmp(q,"list=",5))return 0;
    q+=5;
    uint32_t result=0;
    for(int count=0;count<SCREEN_COUNT;count++){
        const char *comma=strchr(q,',');
        size_t len=comma?(size_t)(comma-q):strlen(q);
        if(!len||len>12)return 0;
        int i=0;
        while(i<SCREEN_COUNT && (strlen(displays[i].key)!=len||memcmp(q,displays[i].key,len)))i++;
        if(i==SCREEN_COUNT || result&BIT(i))return 0;
        result|=BIT(i);
        if(!comma)return result;
        q=comma+1;
    }
    return 0;
}
static void update_keys(void) {
    uint32_t bits=0;
    for(int i=0;i<MAX_CLIENTS;i++)if(clients[i].fd!=INVALID_SOCKET && clients[i].controls)bits|=(clients[i].mask&EFB_BIT)?EFB_BIT:clients[i].mask;
    InterlockedExchange(&keyMask,(LONG)bits);
}
static void drop(Client *c) {
    if(c->fd==INVALID_SOCKET) return;
    if(c->state==EVENTS){
        subscribe(c->mask,-1);
        if(c->controls){c->controls=false;update_keys();}
    }else if(c->state==PENDING)control_drop((int)(c-clients));
    SecureZeroMemory(c->in,sizeof c->in);
    unref(c->packet);c->packet=NULL;
    closesocket(c->fd); c->fd=INVALID_SOCKET;
}
static void enqueue(Client *c,const char *fmt,...) {
    va_list ap; va_start(ap,fmt);
    int n=vsnprintf(c->out,sizeof c->out,fmt,ap);
    va_end(ap);
    if(n<0 || (size_t)n>=sizeof c->out) {drop(c);return;}
    c->sent=0; c->total=n;
}
#define COMMON "Cache-Control: no-store, no-transform\r\nPragma: no-cache\r\nConnection: close\r\n" \
    "X-Content-Type-Options: nosniff\r\nReferrer-Policy: same-origin\r\nX-Frame-Options: DENY\r\n" \
    "Cross-Origin-Resource-Policy: same-origin\r\n"
#define POLICY "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data:; connect-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n"
static void small(Client *c,const char *status,const char *msg) {
    c->state=REPLY;
    enqueue(c,"HTTP/1.1 %s\r\n" COMMON "Content-Type: text/plain; charset=utf-8\r\nContent-Length: %u\r\n\r\n%s",status,(unsigned)strlen(msg),msg);
}
typedef struct { const char *action,*epoch,*page; } Input;
static bool valid_headers(Client *c,char *h,bool feed,Input *post) {
    struct sockaddr_in local={0}; int n=sizeof local;
    if(getsockname(c->fd,(SOCKADDR*)&local,&n)!=0) return false;
    char host[40]={0},ip[16]={0},alt[40]={0};
    if(!InetNtopA(AF_INET,&local.sin_addr,ip,sizeof ip)) return false;
    snprintf(host,sizeof host,"%s:%d",ip,port);
    if(ntohl(local.sin_addr.s_addr)>>24==127) snprintf(alt,sizeof alt,"localhost:%d",port);
    const char *authority=NULL,*origin=NULL,*key=NULL;
    bool length=false;
    while(*h) {
        char *end=strstr(h,"\r\n"); if(!end) return false;
        if(end==h) break;
        *end=0;
        char *v=strchr(h,':'); if(!v||v==h)return false;
        *v++=0;
        for(const char *k=h;*k;k++)if((unsigned char)*k<=32||*k==127)return false;
        while(*v==' '||*v=='\t')++v;
        char *tail=end;
        while(tail>v && (tail[-1]==' '||tail[-1]=='\t')) *--tail=0;
        if(!_stricmp(h,"Host")) {
            if(authority || (_stricmp(v,host) && (!alt[0] || _stricmp(v,alt))))return false;
            authority=v;
        }else if((post||feed) && !_stricmp(h,"Origin")){
            if(origin||_strnicmp(v,"http://",7))return false;
            origin=v+7;
        }else if((post||feed) && !_stricmp(h,"Sec-Fetch-Site")){
            if(_stricmp(v,"same-origin") && (post || _stricmp(v,"none")))return false;
        }else if(!_stricmp(h,"Transfer-Encoding"))return false;
        else if(!_stricmp(h,"Content-Length")){
            if(length||strcmp(v,"0"))return false;
            length=true;
        }else if(post && !_stricmp(h,"X-Pocket-Key")){
            if(key)return false;
            key=v;
        }else if(post && !_stricmp(h,"X-Pocket-Action")){
            if(post->action)return false;
            post->action=v;
        }else if(post && !_stricmp(h,"X-Pocket-Page")){
            if(post->page)return false;
            post->page=v;
        }else if(post && !_stricmp(h,"X-Pocket-Epoch")){
            if(post->epoch)return false;
            post->epoch=v;
        }
        h=end+2;
    }
    if(!authority || (origin&&_stricmp(origin,authority)))return false;
    return !post || (origin && control_auth(key,c->local));
}
static void answer(Client *c,int result){
    switch(result){
        case 204:small(c,"204 No Content","");break;
        case 404:small(c,"404 Not Found","Control unavailable");break;
        case 408:small(c,"408 Request Timeout","Expired");break;
        case 409:small(c,"409 Conflict","Panel not active");break;
        case 429:small(c,"429 Too Many Requests","Busy");break;
        default:small(c,"400 Bad Request","Invalid key");break;
    }
}
static void parse(Client *c) {
    char *p=c->in,*end=strstr(p,"\r\n");
    bool post=!strncmp(p,"POST ",5);
    if(!end || (!post&&strncmp(p,"GET ",4))){small(c,"405 Method Not Allowed","Method not allowed");return;}
    *end=0;p+=post?5:4;
    char *space=strchr(p,' ');
    if(!space || (strcmp(space," HTTP/1.1") && strcmp(space," HTTP/1.0"))) {small(c,"400 Bad Request","HTTP/1.x expected");return;}
    *space=0;
    char *q=strchr(p,'?'); if(q){*q=0;q++;}
    bool multi=!strcmp(p,"/feed");
    bool feed=multi || !strcmp(p,"/capt") || !strcmp(p,"/fo") || !strcmp(p,"/status");
    bool press=!strcmp(p,"/press"),auth=!strcmp(p,"/unlock");
    if(post!=(press||auth) || (post&&q)){small(c,"405 Method Not Allowed","Method not allowed");return;}
    Input input={0};
    if(!valid_headers(c,end+2,feed,post?&input:NULL)) {small(c,"403 Forbidden","Use the local address or pair by QR");return;}
    if(post){
        if(auth){answer(c,input.action||input.epoch||input.page?400:204);return;}
        const char *e=input.epoch;
        if(!e||!*e||strlen(e)>10 || strspn(e,"0123456789")!=strlen(e)){answer(c,400);return;}
        uint64_t epoch=strtoull(e,NULL,10);
        if(!epoch||epoch>UINT32_MAX){answer(c,400);return;}
        uint64_t page=0;
        if(input.page){
            if(!*input.page||strlen(input.page)>10||strspn(input.page,"0123456789")!=strlen(input.page)){
                answer(c,400);return;
            }
            page=strtoull(input.page,NULL,10);
            if(!page||page>UINT32_MAX){answer(c,400);return;}
        }
        int result=control_submit((int)(c-clients),input.action,(unsigned)epoch,(unsigned)page);
        if(result)answer(c,result);
        else c->state=PENDING;
        SecureZeroMemory(c->in,sizeof c->in);
        return;
    }
    if(!strcmp(p,"/") || !strcmp(p,"/index.html")) {
        c->state=REPLY;
        c->page=WEB_PAGE;
        enqueue(c,"HTTP/1.1 200 OK\r\n" COMMON POLICY "Content-Type: text/html; charset=utf-8\r\nContent-Length: %u\r\n\r\n",(unsigned)sizeof WEB_PAGE);
    } else if(multi || !strcmp(p,"/capt") || !strcmp(p,"/fo")){
        if(web_clients()>=MAX_STREAMS){small(c,"503 Service Unavailable","Too many displays");return;}
        if(multi&&q){
            char *extra=strchr(q,'&');
            if(extra&&!strcmp(extra,"&controls=1")){
                *extra=0;
                if(strcmp(q,"list=cdu")&&strcmp(q,"list=cdufo")&&strcmp(q,"list=mcp")&&!(parse_list(q)&EFB_BIT)){
                    small(c,"400 Bad Request","Invalid control panel");return;
                }
                c->controls=true;
            }
        }
        c->mask=multi?parse_list(q):BIT(!strcmp(p,"/fo")?1:0);
        if(!c->mask){small(c,"400 Bad Request","Invalid display selection");return;}
        c->legacy=!multi;c->state=EVENTS;
        subscribe(c->mask,1);
        if(c->controls)update_keys();
        enqueue(c,"HTTP/1.1 200 OK\r\n" COMMON "Content-Type: text/event-stream; charset=utf-8\r\nX-Accel-Buffering: no\r\n\r\nretry: 1000\n\n");
    } else if(!strcmp(p,"/status")){
        Status s;web_status(&s);
        char info[480];
        uint64_t now=GetTickCount64();
        int n=snprintf(info,sizeof info,"{\"version\":\"" VERSION "\",\"source\":\"panel\",\"family\":%d,\"state\":%d,\"pass\":%d,\"mode\":%d,\"panel\":%d,\"ageMs\":%lld,\"capt\":%d,\"fo\":%d,\"clients\":%d,\"requested\":%u,\"displays\":%d,\"external\":%u,\"continuous\":%u,\"autoPanel\":%u,\"samples\":%u,\"fps10\":%u,\"limit\":%u,\"readUs\":%u,\"callbacks\":%u,\"camera\":%u,\"async\":%u}",
            s.family,s.state,s.pass,s.mode,s.viewport,s.when?(long long)(now-s.when):-1LL,web_wants(0),web_wants(1),web_clients(),web_demand(),SCREEN_COUNT,s.external,s.force,s.autoPanel,s.samples,s.fps10,s.limit,s.readUs,s.callbacks,s.camera,s.gpu);
        c->state=REPLY;
        enqueue(c,"HTTP/1.1 200 OK\r\n" COMMON "Content-Type: application/json\r\nContent-Length: %d\r\n\r\n%s",n,info);
    } else if(!strcmp(p,"/favicon.ico")) small(c,"204 No Content","");
    else small(c,"404 Not Found","Not found");
}
static void accept_one(void) {
    struct sockaddr_in peer={0},local={0};
    int sz=sizeof peer;
    SOCKET s=accept(listener,(SOCKADDR*)&peer,&sz);
    if(s==INVALID_SOCKET) return;
    u_long nonblock=1;
    if(!lan(peer.sin_addr.s_addr) || getsockname(s,(SOCKADDR*)&local,&sz) || !lan(local.sin_addr.s_addr) ||
       ioctlsocket(s,FIONBIO,&nonblock)) {closesocket(s);return;}
    int i=0;
    while(i<MAX_CLIENTS && clients[i].fd!=INVALID_SOCKET) ++i;
    if(i==MAX_CLIENTS) {closesocket(s);return;}
    int flag=1,bufSize=98304;
    setsockopt(s,IPPROTO_TCP,TCP_NODELAY,(const char*)&flag,sizeof flag);
    setsockopt(s,SOL_SOCKET,SO_SNDBUF,(const char*)&bufSize,sizeof bufSize);
    struct tcp_keepalive ka={1,10000,2000}; DWORD ignored=0;
    WSAIoctl(s,SIO_KEEPALIVE_VALS,&ka,sizeof ka,NULL,0,&ignored,NULL,NULL);
    Client *c=&clients[i];
    memset(c,0,sizeof *c); c->fd=s; c->lastIO=GetTickCount64();
    c->local=peer.sin_addr.s_addr==htonl(INADDR_LOOPBACK) && local.sin_addr.s_addr==htonl(INADDR_LOOPBACK);
}
static void service(Client *c,fd_set *readable,fd_set *writable,uint64_t now) {
    if(FD_ISSET(c->fd,readable)) {
        if(c->state!=REQUEST) {drop(c);return;}
        int n=recv(c->fd,c->in+c->used,(int)sizeof c->in-1-c->used,0);
        if(n<=0) {if(n==0 || WSAGetLastError()!=WSAEWOULDBLOCK) drop(c);return;}
        if(memchr(c->in+c->used,0,n)) {drop(c);return;}
        c->used+=n; c->in[c->used]=0;
        char *boundary=strstr(c->in,"\r\n\r\n");
        if(boundary) {
            c->lastIO=now;
            if(boundary[4])small(c,"400 Bad Request","Body not allowed");
            else parse(c);
        }
        else if(c->used==(int)sizeof c->in-1) small(c,"431 Request Header Fields Too Large","Headers too large");
    }
    if(c->fd==INVALID_SOCKET) return;
    if(c->sent<c->total && FD_ISSET(c->fd,writable)) {
        const char *ptr=c->packet?c->packet->data:c->body?(const char*)c->page:c->out;
        int count=send(c->fd,ptr+c->sent,c->total-c->sent,0);
        if(count<=0) {if(count==0 || WSAGetLastError()!=WSAEWOULDBLOCK) drop(c);return;}
        c->sent+=count; c->lastIO=now;
        if(c->sent==c->total && c->state==REPLY) {
            if(c->page&&!c->body){c->body=true;c->sent=0;c->total=(int)sizeof WEB_PAGE;}
            else {drop(c);return;}
        }
    }
    if((c->state==REQUEST || c->sent<c->total) && now-c->lastIO>4500) drop(c);
}
static unsigned __stdcall worker(void *ignored) {
    (void)ignored;
    for(int i=0;i<MAX_CLIENTS;i++) clients[i].fd=INVALID_SOCKET;
    uint64_t nextScan=0;
    Status status;
    while(!InterlockedCompareExchange(&stopping,0,0)) {
        uint64_t now=GetTickCount64();
        if(now>=nextScan || InterlockedExchange(&refreshWanted,0)) {scan();nextScan=now+20000;now=GetTickCount64();}
        web_status(&status);consume(&status);
        now=GetTickCount64();
        fd_set rd,wr;
        FD_ZERO(&rd);FD_ZERO(&wr);FD_SET(listener,&rd);
        for(int i=0;i<MAX_CLIENTS;i++) {
            Client *c=&clients[i];
            if(c->fd==INVALID_SOCKET) continue;
            if(c->state==PENDING){
                int result=control_result(i);
                if(result)answer(c,result);
            }
            if(c->state==EVENTS && c->sent==c->total) {
                unref(c->packet);c->packet=NULL;
                if(c->lastEpoch!=status.epoch){
                    if(c->lastEpoch && !c->legacy)
                        enqueue(c,"event: reset\ndata: %u\n\n",status.epoch);
                    c->lastEpoch=status.epoch;
                    c->keyAt=0;c->lastLights[0]=0;
                    memset(c->lastSeq,0,sizeof c->lastSeq);
                }
                int selected=-1;
                bool live=true;
                for(int j=0;j<SCREEN_COUNT && c->sent==c->total;j++) {
                    int k=(c->next+j)%SCREEN_COUNT;
                    if(!(c->mask&BIT(k)))continue;
                    Encoder *e=enc+k;
                    if(!e->last || e->epoch!=status.epoch || e->when+FRAME_TIMEOUT<now){
                        live=false;continue;
                    }
                    if(selected<0&&c->lastSeq[k]!=e->seq)selected=k;
                }
                if(live && c->controls && c->sent==c->total && now>=c->keyAt){
                    char lights[sizeof c->lastLights];
                    if(control_info(status.epoch,lights,sizeof lights)&&strcmp(lights,c->lastLights)){
                        strcpy(c->lastLights,lights);
                        enqueue(c,"event: lamps\ndata: %s\n\n",lights);
                    }
                    c->keyAt=now+25;
                }
                if(c->sent!=c->total){ /* reset/indicators precede new frames */ }
                else if(live&&selected>=0){
                    Encoder *e=enc+selected;
                    c->packet=e->last;c->packet->refs++;
                    c->sent=c->legacy?e->last->prefix:0;
                    c->total=e->last->size;c->lastSeq[selected]=e->seq;
                    c->next=(selected+1)%SCREEN_COUNT;c->heartbeat=now;
                }else if(now-c->heartbeat>=650){
                    if(live)enqueue(c,"event: pulse\ndata: live\n\n");
                    else {
                        c->lastLights[0]=0;
                        memset(c->lastSeq,0,sizeof c->lastSeq);
                        if((status.external||status.camera) && (!status.when||status.when+FRAME_TIMEOUT<now))
                            enqueue(c,"event: held\ndata: %u\n\n",status.autoPanel);
                        else enqueue(c,"event: wait\ndata: %d\n\n",status.state==STREAMING?WAIT_PANEL:status.state);
                    }
                    c->heartbeat=now;
                }
            }
            if(c->fd==INVALID_SOCKET) continue;
            FD_SET(c->fd,&rd);
            if(c->sent<c->total) FD_SET(c->fd,&wr);
        }
        struct timeval tv={0,web_clients()>0 ? 2400 : 65000};
        int n=select(0,&rd,&wr,NULL,&tv);
        if(n==SOCKET_ERROR) {Sleep(50);continue;}
        now=GetTickCount64();
        for(int i=0;i<MAX_CLIENTS;i++)
            if(clients[i].fd!=INVALID_SOCKET) service(&clients[i],&rd,&wr,now);
        if(FD_ISSET(listener,&rd)) accept_one();
    }
    for(int i=0;i<MAX_CLIENTS;i++) drop(&clients[i]);
    return 0;
}
int web_start(void) {
    if(threadHandle) return port;
    WSADATA d;
    lastError=WSAStartup(MAKEWORD(2,2),&d);
    if(lastError) return 0;
    InterlockedExchange(&stopping,0); InterlockedExchange(&streams,0);
    InterlockedExchange(&refreshWanted,0);
    InterlockedExchange(&demand,0);writing=reading=0;
    for(int j=0;j<2;j++)InterlockedExchange(&slot[j].state,0);
    for(int i=0;i<SCREEN_COUNT;i++)InterlockedExchange(&viewers[i],0);
    memset(&addresses,0,sizeof addresses);
    InterlockedExchange(&keyMask,0);
    if(!start_encoder()){stop_encoder();lastError=WSAENOBUFS;WSACleanup();return 0;}
    for(port=DEFAULT_PORT;port<=LAST_PORT;port++) {
        struct sockaddr_in a={0};
        a.sin_family=AF_INET;
        a.sin_port=htons((unsigned short)port);
        a.sin_addr.s_addr=htonl(INADDR_ANY);
        listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(listener==INVALID_SOCKET){lastError=WSAGetLastError();break;}
        int yes=1;
        u_long on=1;
        if(!setsockopt(listener,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(const char*)&yes,sizeof yes)
          && !bind(listener,(SOCKADDR*)&a,sizeof a) && !listen(listener,MAX_CLIENTS) && !ioctlsocket(listener,FIONBIO,&on)) {
            control_start();
            threadHandle=(HANDLE)_beginthreadex(NULL,0,worker,NULL,0,NULL);
            if(threadHandle){lastError=0;return port;}
            control_stop();
            lastError=WSAENOBUFS;
        } else lastError=WSAGetLastError();
        closesocket(listener);listener=INVALID_SOCKET;
    }
    stop_encoder();WSACleanup();port=0;
    return 0;
}
void web_stop(void) {
    if(!threadHandle) return;
    InterlockedExchange(&stopping,1);
    WaitForSingleObject(threadHandle,INFINITE);
    CloseHandle(threadHandle);threadHandle=NULL;
    control_stop();
    closesocket(listener); listener=INVALID_SOCKET;
    stop_encoder();WSACleanup();port=0;
}
