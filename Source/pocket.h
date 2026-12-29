#ifndef POCKET_H
#define POCKET_H
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0602
#endif
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "count.h"
#define VERSION "4.2.0"
#define DEFAULT_PORT 7371
#define LAST_PORT 7379
#define MAX_IP 16
#define MAX_CLIENTS 20
#define MAX_STREAMS 8
#define BIT(i) (UINT32_C(1)<<(i))
#define FRAME_TIMEOUT 1900
enum { NO_PLANE=0,ZIBO=1,LEVELUP=2 };
enum { WAIT_PLANE,WAIT_SCREEN,WAIT_PANEL,STREAMING,NO_CALLBACK,NO_CONTEXT };
typedef struct {int x,y,r,t;} Box;
typedef struct {const char *key; Box zibo,levelup;} Display;
extern const Display displays[SCREEN_COUNT];
typedef struct {
    unsigned epoch;
    uint64_t when;
    uint32_t mask;
    int width,height;
    Box rect[SCREEN_COUNT];
    size_t capacity;
    unsigned char *pixels;
} Frame;
typedef struct {
    int family,state,pass,viewport,mode;
    unsigned epoch;
    uint64_t when;
    unsigned samples,fps10,limit,external,force,autoPanel;
    unsigned readUs,callbacks,camera,gpu;
} Status;
enum { LINK_LAN=0,LINK_ANDROID=1,LINK_APPLE=2,LINK_USB=3 };
typedef struct {
    int count,index;
    char ip[MAX_IP][16];
    unsigned char kind[MAX_IP];
} Networks;

void plugin_log(const char *format,...);
int camera_active(void);
unsigned camera_automatic(void);
void capture_composite(bool on);
void capture_reset(void);
void capture_tick(void);
void capture_stop(void);
void capture_mode(int mode);
int capture_rate(int next);
bool capture_outside(int toggle);
int web_start(void);
void web_stop(void);
void web_status(Status *out);
void web_report(const Status *value);
int web_clients(void);
int web_wants(int side);
uint32_t web_demand(void);
Frame *web_begin(int width,int height);
void web_end(bool publish);
void web_networks(Networks *out);
int web_last_error(void);
void web_refresh(void);
uint32_t web_controls(void);
void control_start(void);
void control_stop(void);
void control_tick(void);
const char *control_key(void);
bool control_auth(const char *key,bool local);
bool control_info(unsigned epoch,char *buf,size_t n);
int control_submit(int slot,const char *id,unsigned epoch,unsigned page);
int control_result(int slot);
void control_drop(int slot);
#endif
