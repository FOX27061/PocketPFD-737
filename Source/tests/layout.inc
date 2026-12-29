/* Draw the installer into an in-memory DIB. This test variant never installs. */
static int snapshot(HWND w){
    RECT r;
    GetClientRect(w,&r);
    BITMAPINFO info={0};
    BITMAPINFOHEADER *i=&info.bmiHeader;
    i->biSize=sizeof *i;i->biWidth=r.right;i->biHeight=r.bottom;
    i->biBitCount=32;i->biPlanes=1;i->biCompression=BI_RGB;
    HDC screen=GetDC(NULL),mem=CreateCompatibleDC(screen);
    void *pixels;
    HBITMAP map=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&pixels,NULL,0);
    if(!map)return 1;
    HGDIOBJ prev=SelectObject(mem,map);
    SetWindowTextW(edit,L"D:\\模拟飞行\\X-Plane 12");
    HWND controls[]={edit,choose,cancel,go};
    for(int step=0;step<2;step++){
        if(step){installed=true;SetWindowTextW(go,L"完成");}
        SendMessageW(w,WM_PRINTCLIENT,(WPARAM)mem,PRF_CLIENT);
        for(int j=step?3:0;j<4;j++){
            HWND ctrl=controls[j];
            int state=SaveDC(mem);
            RECT cr;
            GetWindowRect(ctrl,&cr);
            MapWindowPoints(NULL,w,(POINT*)&cr,2);
            SetViewportOrgEx(mem,cr.left,cr.top,NULL);
            SendMessageW(ctrl,WM_PRINT,(WPARAM)mem,PRF_CLIENT|PRF_ERASEBKGND|PRF_NONCLIENT);
            RestoreDC(mem,state);
        }
        GdiFlush();
        FILE *f=_wfopen(step?L"complete.bmp":L"welcome.bmp",L"wb");
        if(!f)return 2;
        BITMAPFILEHEADER header={0};header.bfType=0x4d42;header.bfOffBits=sizeof header+sizeof *i;
        header.bfSize=header.bfOffBits+4*r.right*r.bottom;
        fwrite(&header,sizeof header,1,f);fwrite(i,sizeof *i,1,f);fwrite(pixels,4,r.right*r.bottom,f);
        fclose(f);
    }
    SelectObject(mem,prev);DeleteObject(map);DeleteDC(mem);ReleaseDC(NULL,screen);
    return 0;
}
