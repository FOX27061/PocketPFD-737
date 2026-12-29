/* Bounded, context-owned ring of pixel pack buffers. X-Plane's render thread never
   waits for a GPU fence. We process a completed read on the next panel
   callback and fall back to the original path for older WGL bridges. */
#define STREAM_READ 0x88E1
#define PACK_SIZE 0x8764
#define MAP_READ 0x0001
#define GPU_DONE 0x9117
#define SIGNALED 0x911A
#define TIMEOUT 0x911B
#define SATISFIED 0x911C
typedef void (APIENTRY *GeneratePBO)(GLsizei,GLuint*);
typedef void (APIENTRY *FreePBO)(GLsizei,const GLuint*);
typedef void (APIENTRY *AllocatePBO)(GLenum,ptrdiff_t,const void*,GLenum);
typedef void (APIENTRY *SizePBO)(GLenum,GLenum,GLint*);
typedef void *(APIENTRY *MapPBO)(GLenum,ptrdiff_t,ptrdiff_t,GLbitfield);
typedef GLboolean (APIENTRY *UnmapPBO)(GLenum);
typedef void *(APIENTRY *MakeFence)(GLenum,GLbitfield);
typedef GLenum (APIENTRY *PollFence)(void*,GLbitfield,uint64_t);
typedef void (APIENTRY *FreeFence)(void*);
#define PBO_MAX 3
typedef struct { GLuint name;void *fence;GLint allocated;uint64_t when; } Buffer;
typedef struct {
    HGLRC owner;
    GeneratePBO generate;FreePBO release;AllocatePBO storage;SizePBO size;
    MapPBO map;UnmapPBO unmap;
    MakeFence sync;PollFence poll;FreeFence dispose;
    Buffer pending[PBO_MAX];int head,count;
    unsigned epoch;
    uint32_t mask;
    int x,y,width,height,pass;
    bool available;
} Readback;
static Readback gpu;
static void dispose_gpu(void){
    if(!gpu.owner||gpu.owner!=wglGetCurrentContext())return;
    for(int i=0;i<PBO_MAX;i++){
        Buffer *p=gpu.pending+i;
        if(p->fence)gpu.dispose(p->fence);
        if(p->name)gpu.release(1,&p->name);
    }
    memset(&gpu,0,sizeof gpu);
    cap.status.gpu=0;
}
static bool prepare_gpu(void){
    HGLRC here=wglGetCurrentContext();
    if(!here)return false;
    if(gpu.owner)return gpu.owner==here&&gpu.available;
    gpu.owner=here;
    #define LOAD(member,kind,name) do{PROC p=wglGetProcAddress(name);if(!proc_ok(p))return false;gpu.member=(kind)(void*)p;}while(0)
    LOAD(generate,GeneratePBO,"glGenBuffers");
    LOAD(release,FreePBO,"glDeleteBuffers");
    LOAD(storage,AllocatePBO,"glBufferData");
    LOAD(size,SizePBO,"glGetBufferParameteriv");
    LOAD(map,MapPBO,"glMapBufferRange");
    LOAD(unmap,UnmapPBO,"glUnmapBuffer");
    LOAD(sync,MakeFence,"glFenceSync");
    LOAD(poll,PollFence,"glClientWaitSync");
    LOAD(dispose,FreeFence,"glDeleteSync");
    #undef LOAD
    gpu.available=true;return true;
}
static bool read_pixels(const Reader *r,Box area,Frame *f,int pass){
    const int width=f->width,height=f->height,bytes=width*height*4;
    const uint64_t requestTime=f->when;
    /* A direct read can stall the entire render queue even for a tiny clock.
       Use the same non-blocking path for instruments of every size. */
    if(r->bindPbo&&r->fbo&&prepare_gpu()){
        int capacity=bytes>32*1024*1024?1:bytes>21*1024*1024?2:PBO_MAX;
        bool same=gpu.epoch==f->epoch&&gpu.mask==f->mask&&gpu.width==width&&
                  gpu.height==height&&gpu.x==area.x&&gpu.y==area.y&&gpu.pass==pass;
        if(gpu.count&&(!same||requestTime-gpu.pending[gpu.head].when>1250))dispose_gpu();
        if(!prepare_gpu())goto original;
        Buffer *latest=NULL;
        while(gpu.count){
            Buffer *p=gpu.pending+gpu.head;
            GLenum ready=gpu.poll(p->fence,1,0); /* flush commands, zero timeout */
            /* TIMEOUT is normal for a zero-time poll. A single busy frame must
               never permanently switch the simulator to synchronous reads. */
            if(ready==TIMEOUT)break;
            if(ready!=SIGNALED&&ready!=SATISFIED)goto fallback;
            gpu.dispose(p->fence);p->fence=NULL;
            latest=p;
            gpu.head=(gpu.head+1)%capacity;gpu.count--;
        }
        if(gpu.count>=capacity)return false;
        if(latest&&requestTime-latest->when>500)latest=NULL;
        if(latest){
            r->bindPbo(GL_PIXEL_PACK_BUFFER,latest->name);
            const void *p=gpu.map(GL_PIXEL_PACK_BUFFER,0,bytes,MAP_READ);
            if(!p)goto fallback;
            memcpy(f->pixels,p,(size_t)bytes);
            if(!gpu.unmap(GL_PIXEL_PACK_BUFFER))goto fallback;
            f->when=latest->when;
        }
        Buffer *next=gpu.pending+(gpu.head+gpu.count)%capacity;
        if(!next->name)gpu.generate(1,&next->name);
        if(!next->name)goto fallback;
        r->bindPbo(GL_PIXEL_PACK_BUFFER,next->name);
        if(next->allocated<bytes){
            gpu.storage(GL_PIXEL_PACK_BUFFER,bytes,NULL,STREAM_READ);
            gpu.size(GL_PIXEL_PACK_BUFFER,PACK_SIZE,&next->allocated);
            if(next->allocated<bytes)goto fallback;
        }
        glReadPixels(area.x,area.y,width,height,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        next->fence=gpu.sync(GPU_DONE,0);
        r->bindPbo(GL_PIXEL_PACK_BUFFER,0);
        if(!next->fence)goto fallback;
        gpu.epoch=f->epoch;gpu.mask=f->mask;gpu.width=width;gpu.height=height;
        gpu.x=area.x;gpu.y=area.y;gpu.pass=pass;next->when=requestTime;gpu.count++;
        cap.status.gpu=1;
        return latest!=NULL;
    }
    if(gpu.count)dispose_gpu();
    goto original;
fallback:
    r->bindPbo(GL_PIXEL_PACK_BUFFER,0);
    dispose_gpu();gpu.owner=wglGetCurrentContext();gpu.available=false;
    plugin_log("Using direct panel readback on this GL bridge.\n");
original:
    f->when=requestTime;
    cap.status.gpu=0;
    glReadPixels(area.x,area.y,width,height,GL_RGBA,GL_UNSIGNED_BYTE,f->pixels);
    return true;
}
