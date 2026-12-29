/* Isolated XPLM drawing host for a user-supplied panel. The optional WGL
   context draws into a hidden test framebuffer, never into X-Plane. */
typedef void (APIENTRY *Gen)(GLsizei,GLuint*);
typedef void (APIENTRY *Bind)(GLenum,GLuint);
typedef void (APIENTRY *Attach)(GLenum,GLenum,GLenum,GLuint,GLint);
typedef GLenum (APIENTRY *CheckF)(GLenum);
static XPLMDrawCallback_f panel;
static HGLRC glctx;
static HWND hidden;
static HDC device;
static HBITMAP bmp;
static HGDIOBJ previous;
static GLuint fbo,tex;
static Bind bindFbo;
static int dimension=2048,calls;
static void *bitmapMem;
static GLint testVP[4]={0,0,2048,2048};
static const char *names[]={"sim/graphics/view/panel_render_type","sim/graphics/view/is_reverse_y","sim/graphics/view/current_gl_fbo","sim/graphics/view/viewport"};
int XPLMGetDatavi(XPLMDataRef h,int *arr,int start,int max){
    check();(void)h;if(!arr)return 4;
    int i=0;
    while(i<max&&start+i<4){arr[i]=testVP[i+start];i++;}
    return i;
}
int XPLMRegisterDrawCallback(XPLMDrawCallback_f f,XPLMDrawingPhase stage,int before,void *cookie){
    check();if(panel||stage!=xplm_Phase_Gauges||before||cookie)return 0;
    panel=f;return 1;
}
int XPLMUnregisterDrawCallback(XPLMDrawCallback_f f,XPLMDrawingPhase stage,int before,void *cookie){
    check();if(f!=panel||stage!=xplm_Phase_Gauges||before||cookie)return 0;
    panel=NULL;return 1;
}
TEST int x_registered(void){return panel!=NULL;}
TEST int x_gl(int hw,int size){
    dimension=size;testVP[2]=testVP[3]=size;
    for(int i=0;i<4;i++)x_value(names[i],i==3?16:1,0,"");
    if(hw){
        hidden=CreateWindowExW(0,L"STATIC",L"PocketPFD mirror test",WS_POPUP,0,0,32,32,NULL,NULL,GetModuleHandleW(NULL),NULL);
        if(!hidden)return -6;
        device=GetDC(hidden);
    }else{
        device=CreateCompatibleDC(NULL);
        BITMAPINFO desc={0};
        desc.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        desc.bmiHeader.biWidth=size;desc.bmiHeader.biHeight=size;
        desc.bmiHeader.biBitCount=32;desc.bmiHeader.biPlanes=1;
        bmp=CreateDIBSection(device,&desc,DIB_RGB_COLORS,&bitmapMem,NULL,0);
        previous=SelectObject(device,bmp);
    }
    PIXELFORMATDESCRIPTOR fmt={0};
    fmt.nSize=sizeof(fmt);fmt.nVersion=1;
    fmt.dwFlags=PFD_SUPPORT_OPENGL|(hw?(PFD_DRAW_TO_WINDOW|PFD_DOUBLEBUFFER):(PFD_DRAW_TO_BITMAP|PFD_SUPPORT_GDI));
    fmt.iPixelType=PFD_TYPE_RGBA;fmt.cColorBits=32;fmt.cDepthBits=16;fmt.iLayerType=PFD_MAIN_PLANE;
    int n=ChoosePixelFormat(device,&fmt);
    if(!n||!SetPixelFormat(device,n,&fmt))return -1;
    glctx=wglCreateContext(device);
    if(!glctx||!wglMakeCurrent(device,glctx))return -2;
    printf("WGL: %s %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
    if(hw){
        Gen genFbo=(Gen)(void*)wglGetProcAddress("glGenFramebuffers");
        bindFbo=(Bind)(void*)wglGetProcAddress("glBindFramebuffer");
        Attach attach=(Attach)(void*)wglGetProcAddress("glFramebufferTexture2D");
        CheckF test=(CheckF)(void*)wglGetProcAddress("glCheckFramebufferStatus");
        if(!genFbo||!bindFbo||!attach||!test)return -3;
        genFbo(1,&fbo);bindFbo(0x8D40,fbo);
        glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        attach(0x8D40,0x8CE0,GL_TEXTURE_2D,tex,0);
        if(test(0x8D40)!=0x8CD5)return -4;
        x_value(names[2],1,fbo,"");
        bindFbo(0x8CA8,0);
    }
    glViewport(0,0,size,size);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,size,0,size,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glPixelStorei(GL_PACK_ROW_LENGTH,3);
    glPixelStorei(GL_PACK_SKIP_PIXELS,5);glPixelStorei(GL_PACK_SKIP_ROWS,4);
    return glGetError()?-5:1;
}
TEST int x_upload(const void *data,int reverse){
    if(!wglMakeCurrent(device,glctx))return -1;
    x_value(names[1],1,reverse,"");
    if(fbo){
        glBindTexture(GL_TEXTURE_2D,tex);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,dimension,dimension,GL_RGBA,GL_UNSIGNED_BYTE,data);
    }else{
        glRasterPos2i(0,0);
        glDrawPixels(dimension,dimension,GL_RGBA,GL_UNSIGNED_BYTE,data);
    }
    glFinish();
    return glGetError()?0:1;
}
TEST int x_gauge(int pass,int w,int h){
    if(!panel)return 0;
    if(!wglMakeCurrent(device,glctx))return -3;
    x_value(names[0],1,pass,"");
    testVP[2]=w;testVP[3]=h;glViewport(0,0,w,h);++calls;
    if(panel(xplm_Phase_Gauges,0,NULL)!=1)return -2;
    GLint pack=0;glGetIntegerv(GL_PACK_ROW_LENGTH,&pack);if(pack!=3)return -4;
    glGetIntegerv(GL_PACK_SKIP_PIXELS,&pack);if(pack!=5)return -5;
    glGetIntegerv(GL_PACK_SKIP_ROWS,&pack);if(pack!=4)return -6;
    if(fbo){
        glGetIntegerv(0x8CAA,&pack);if(pack!=0)return -7;
        glGetIntegerv(0x8CA6,&pack);if(pack!=(int)fbo)return -8;
    }
    glFlush();
    return glGetError()==GL_NO_ERROR?1:-1;
}
TEST int x_tile(const void *pixels,int side){
    if(!fbo)return 0;
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,side*512,512,512,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    return glGetError()==GL_NO_ERROR?1:-1;
}
TEST void x_close_gl(void){
    wglMakeCurrent(NULL,NULL);
    if(glctx)wglDeleteContext(glctx);
    if(hidden){ReleaseDC(hidden,device);DestroyWindow(hidden);}
    else if(device){SelectObject(device,previous);DeleteObject(bmp);DeleteDC(device);}
    glctx=NULL;hidden=NULL;device=NULL;fbo=tex=0;
}
