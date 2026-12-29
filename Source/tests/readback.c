/* Offline scheduling test. A manually advanced fence makes long GPU delays
   reproducible without touching the display, the driver or the simulator. */
#include "../pocket.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GL/gl.h>
#define GL_PIXEL_PACK_BUFFER 0x88EB
#define REQUIRE(cond) do { if(!(cond)) {fprintf(stderr,"Check failed at line %d: %s\n",__LINE__,#cond);exit(1);} } while(0)
static struct {Status status;} cap;
static unsigned pending,live,ready,submitted,direct,active,alerts;
static unsigned char staging[4][4];
static void APIENTRY bind_mock(GLenum target,GLuint name){
    REQUIRE(target==GL_PIXEL_PACK_BUFFER&&name<4);
    active=name;
}
typedef struct { void (APIENTRY *bindPbo)(GLenum,GLuint);int fbo;} Reader;
static void APIENTRY gen_mock(GLsizei n,GLuint *out){
    REQUIRE(n==1&&live<3);*out=++live;
}
static void APIENTRY release_mock(GLsizei n,const GLuint *out){
    REQUIRE(n==1&&*out&&live);live--;
}
static void APIENTRY alloc_mock(GLenum target,ptrdiff_t len,const void *data,GLenum usage){
    REQUIRE(target==GL_PIXEL_PACK_BUFFER&&len==4&&data==NULL&&usage&&active);
}
static void APIENTRY size_mock(GLenum target,GLenum prop,GLint *len){
    REQUIRE(target==GL_PIXEL_PACK_BUFFER&&prop&&active);*len=4;
}
static void *APIENTRY map_mock(GLenum target,ptrdiff_t start,ptrdiff_t len,GLbitfield flag){
    REQUIRE(target==GL_PIXEL_PACK_BUFFER&&!start&&len==4&&flag==1&&active);
    REQUIRE(*staging[active]<=ready);return staging[active];
}
static GLboolean APIENTRY unmap_mock(GLenum target){
    REQUIRE(target==GL_PIXEL_PACK_BUFFER&&active);return GL_TRUE;
}
static void *APIENTRY fence_mock(GLenum target,GLbitfield flags){
    REQUIRE(target&&!flags&&submitted);pending++;return (void*)(uintptr_t)submitted;
}
static GLenum APIENTRY poll_mock(void *fence,GLbitfield flags,uint64_t wait){
    REQUIRE(flags==1&&!wait&&pending);return (uintptr_t)fence<=ready?0x911A:0x911B;
}
static void APIENTRY delete_mock(void *fence){
    REQUIRE(fence&&pending);pending--;
}
static PROC lookup(const char *fn){
    #define FN(n,f) if(!strcmp(n,fn))return (PROC)(void*)f;
    FN("glGenBuffers",gen_mock) FN("glDeleteBuffers",release_mock)
    FN("glBufferData",alloc_mock) FN("glGetBufferParameteriv",size_mock)
    FN("glMapBufferRange",map_mock) FN("glUnmapBuffer",unmap_mock)
    FN("glFenceSync",fence_mock) FN("glClientWaitSync",poll_mock) FN("glDeleteSync",delete_mock)
    return NULL;
}
static bool proc_ok(PROC p){return p!=NULL;}
static void read_mock(int x,int y,int w,int h,GLenum fmt,GLenum type,void *mem){
    REQUIRE(x==1&&y==2&&w==1&&h==1&&fmt==GL_RGBA&&type==GL_UNSIGNED_BYTE);
    if(mem){direct++;return;}
    REQUIRE(active);memset(staging[active],++submitted,4);
}
void plugin_log(const char *fmt,...){(void)fmt;alerts++;}
#define wglGetCurrentContext() ((HGLRC)(uintptr_t)42)
#define wglGetProcAddress lookup
#define glReadPixels read_mock
#include "../readback.inc"
static unsigned frame(uint64_t now,unsigned mask,uint64_t stamp){
    const Reader reader={bind_mock,1};
    unsigned char out[4]={0};
    Frame f={.epoch=1,.when=now,.width=1,.height=1,.pixels=out,.mask=mask};
    bool got=read_pixels(&reader,(Box){1,2,2,3},&f,2);
    REQUIRE(got==(stamp!=0)&&(!got||f.when==stamp));
    REQUIRE(cap.status.gpu==1&&!direct&&!alerts&&pending<=3&&active==0);
    return out[0];
}
int main(void){
    frame(10,1,0);frame(29,1,0);frame(49,1,0);
    frame(229,1,0);frame(389,1,0);
    REQUIRE(submitted==3&&pending==3);
    ready=2;REQUIRE(frame(402,1,29)==2);
    ready=4;REQUIRE(frame(423,1,402)==4);
    ready=5;frame(1010,1,0); /* do not publish a stale but complete frame */
    frame(1030,2,0); /* do not deliver old selection pixels */
    ready=7;REQUIRE(frame(1050,2,1030)==7);
    frame(2401,2,0); /* recover a stuck queue */
    ready=9;REQUIRE(frame(2440,2,2401)==9);
    dispose_gpu();REQUIRE(!live&&!pending);
    puts("GPU queue: zero waits, backlog, stale frame, selection changes and recovery passed.");
    return 0;
}
