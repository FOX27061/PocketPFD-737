/* Worker thread: one lossless RGB PNG per requested screen. Each slow socket holds
   at most one partially written packet. Unsent intermediate frames are dropped. */
#include "vendor/libdeflate/libdeflate.h"

typedef struct {
    unsigned refs,seq,epoch;
    int size,prefix;
    char data[];
} Packet;
typedef struct {
    Packet *last;
    unsigned seq,epoch;
    uint64_t when;
    int n,width;
    unsigned char *lastRaw;
} Encoder;
static Encoder enc[SCREEN_COUNT];
static struct libdeflate_compressor *compressor;
static unsigned char *zbuf,*raw;
static size_t maxZip,rawCapacity;

static void unref(Packet *p){
    if(p&&!--p->refs)free(p);
}
static void be32(unsigned char *dst,uint32_t x){
    dst[0]=(unsigned char)(x>>24);dst[1]=(unsigned char)(x>>16);
    dst[2]=(unsigned char)(x>>8);dst[3]=(unsigned char)x;
}
static void png_crc(unsigned char *tag,size_t n){
    be32(tag+n,libdeflate_crc32(0,tag,n));
}
static int base64(char *out,const unsigned char *src,int size){
    static const char tbl[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char *p=out;
    while(size>=3){
        unsigned bits=((unsigned)src[0]<<16)|((unsigned)src[1]<<8)|src[2];
        *p++=tbl[bits>>18];*p++=tbl[(bits>>12)&63];*p++=tbl[(bits>>6)&63];*p++=tbl[bits&63];
        src+=3;size-=3;
    }
    if(size){
        unsigned bits=((unsigned)src[0]<<16)|(size==2?(unsigned)src[1]<<8:0);
        *p++=tbl[bits>>18];*p++=tbl[(bits>>12)&63];*p++=size==2?tbl[(bits>>6)&63]:'=';*p++='=';
    }
    return (int)(p-out);
}
static bool start_encoder(void){
    compressor=libdeflate_alloc_compressor(1);
    return compressor!=NULL;
}
static bool scratch(size_t size){
    if(size<=rawCapacity)return true;
    size_t zipped=libdeflate_zlib_compress_bound(compressor,size);
    unsigned char *r=malloc(size),*z=malloc(zipped+57);
    if(!r||!z){free(r);free(z);return false;}
    free(zbuf);free(raw);
    zbuf=z;raw=r;maxZip=zipped;rawCapacity=size;
    return true;
}
static void reset_encoder(int i){
    unref(enc[i].last);free(enc[i].lastRaw);
    memset(&enc[i],0,sizeof enc[i]);
}
static void stop_encoder(void){
    for(int i=0;i<SCREEN_COUNT;i++)reset_encoder(i);
    free(zbuf);free(raw);zbuf=NULL;raw=NULL;maxZip=rawCapacity=0;
    if(compressor)libdeflate_free_compressor(compressor);
    compressor=NULL;
    for(int i=0;i<2;i++){
        free(slot[i].image.pixels);memset(&slot[i].image,0,sizeof slot[i].image);
    }
}
static void compress_image(int i,const Frame *f){
    Encoder *e=&enc[i];
    Box b=f->rect[i];
    int width=b.r-b.x,height=b.t-b.y;
    if(b.x<0||b.y<0||b.r>f->width||b.t>f->height||
       width<=0||width>1800||height<=0||height>1220)return;
    int n=height*(width*3+1);
    if(!scratch((size_t)n))return;
    unsigned char *dst=raw;
    for(int y=0;y<height;y++){
        const unsigned char *s=f->pixels+4*((b.t-1-y)*f->width+b.x);
        *dst++=0; /* PNG filter 0. No changes to source colour values. */
        for(int x=0;x<width;x++){
            *dst++=s[0];*dst++=s[1];*dst++=s[2];s+=4;
        }
    }
    if(e->last&&e->epoch==f->epoch&&width==e->width&&n==e->n&&e->lastRaw&&!memcmp(e->lastRaw,raw,(size_t)n)){
        e->when=f->when;return;
    }
    size_t count=libdeflate_zlib_compress(compressor,raw,(size_t)n,zbuf+41,maxZip);
    if(!count)return;
    memcpy(zbuf,"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16);
    be32(zbuf+16,width);be32(zbuf+20,height);memcpy(zbuf+24,"\x08\x02\0\0\0",5);
    png_crc(zbuf+12,17);
    be32(zbuf+33,(uint32_t)count);memcpy(zbuf+37,"IDAT",4);png_crc(zbuf+37,count+4);
    memcpy(zbuf+45+count,"\0\0\0\0IEND\xae\x42\x60\x82",12);
    Packet *p=malloc(sizeof *p+4*((57+count+2)/3)+48);
    if(!p)return;
    p->refs=1;p->seq=++e->seq;p->epoch=f->epoch;
    int prefix=snprintf(p->data,32,"event: %s\n",displays[i].key);
    if(prefix<=0||prefix>26){free(p);return;}
    p->prefix=prefix;
    memcpy(p->data+prefix,"data: ",6);
    p->size=prefix+6+base64(p->data+prefix+6,zbuf,(int)(57+count));
    p->data[p->size++]='\n';p->data[p->size++]='\n';
    unref(e->last);
    e->last=p;e->when=f->when;e->epoch=f->epoch;
    if(e->n!=n){free(e->lastRaw);e->lastRaw=NULL;}
    e->n=n;e->width=width;
    if(!e->lastRaw)e->lastRaw=malloc((size_t)n);
    if(e->lastRaw)memcpy(e->lastRaw,raw,(size_t)n);
}
static void consume(const Status *s){
    const uint32_t active=web_demand();
    for(int i=0;i<SCREEN_COUNT;i++) {
        Encoder *e=enc+i;
        if(e->last && (s->epoch!=e->epoch || !(active&BIT(i))))reset_encoder(i);
    }
    if(InterlockedCompareExchange(&slot[reading].state,3,2)!=2)return;
    const Frame *f=&slot[reading].image;
    if(f->epoch==s->epoch)for(int i=0;i<SCREEN_COUNT;i++){
        if(f->mask&active&BIT(i))compress_image(i,f);
    }
    InterlockedExchange(&slot[reading].state,0);reading^=1;
}
