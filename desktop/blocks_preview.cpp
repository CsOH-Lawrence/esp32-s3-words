// SPDX-License-Identifier: MIT
// Windows preview uses the same C++ rules as the ESP32 app. It never opens a serial port.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "blocks_engine.hpp"
#include <cstdio>
#include <cstring>
#include <string>

namespace {
blocks::Engine game;
int best = 0, held = -1;
bool started = false;
DWORD last = 0, accumulated = 0, nextRepeat = 0;
constexpr unsigned Colors[] = {0x14222d, 0x43d9e9, 0xffd365, 0xbb8dff, 0x71de9a, 0xff788c, 0x649dff, 0xffad62};
COLORREF rgb(unsigned value) { return RGB(value >> 16, (value >> 8) & 255, value & 255); }
void box(HDC dc, int x, int y, int w, int h, unsigned color, int radius = 0) {
    HBRUSH brush = CreateSolidBrush(rgb(color)); HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    if (radius) RoundRect(dc, x, y, x+w, y+h, radius, radius); else Rectangle(dc, x, y, x+w, y+h);
    SelectObject(dc, oldPen); SelectObject(dc, oldBrush); DeleteObject(brush);
}
void text(HDC dc, const char *s, int x, int y, int width = 0, unsigned color = 0xe9f4fa, int size = 16, bool center = false) {
    HFONT font = CreateFontA(-size, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
    HGDIOBJ old = SelectObject(dc, font); SetTextColor(dc, rgb(color)); SetBkMode(dc, TRANSPARENT);
    RECT r{x, y, x+(width ? width : 250), y+size+10};
    DrawTextA(dc, s, -1, &r, DT_SINGLELINE | (center ? DT_CENTER : DT_LEFT));
    SelectObject(dc, old); DeleteObject(font);
}
struct Button { int x,y,w,h; const char *caption; };
constexpr Button buttons[] = {
    {224,291,110,55,"<"}, {346,291,110,55,">"},
    {224,357,110,55,"ROTATE"}, {346,357,110,55,"DROP"},
    {224,423,110,38,"PLAY"}, {346,423,110,38,"NEW"}, {410,10,48,38,"EXIT"}
};
void restart() { game.reset(GetTickCount()); started = false; accumulated = 0; last = GetTickCount(); }
void action(int a) {
    switch(a) {
    case 0: game.move(-1); break; case 1: game.move(1); break;
    case 2: game.rotate(); break; case 3: game.drop(); accumulated = 0; break;
    case 4: if (game.over()) restart(); started = true; game.setPaused(!game.paused()); accumulated = 0; break;
    case 5: restart(); break;
    }
    best = std::max(best, game.score());
}
void paint(HDC dc) {
    box(dc,0,0,480,480,0x0b1822);
    text(dc,"BLOCKS",24,18,0,0x71de9a,22);
    auto mask = blocks::Engine::shape(game.type(), game.rotation()); int ghost = game.ghostY();
    for(int y=0;y<20;++y) for(int x=0;x<10;++x) {
        int c = game.board()[y][x]; bool ghostCell = false;
        if(!game.over()) {
            int cx=x-game.x(), cy=y-ghost;
            ghostCell=cx>=0 && cx<4 && cy>=0 && cy<4 && (mask & (1u<<(cy*4+cx)));
            cy=y-game.y();
            if(cx>=0 && cx<4 && cy>=0 && cy<4 && (mask & (1u<<(cy*4+cx)))) c=game.type()+1;
        }
        int px=24+x*18, py=64+y*18; box(dc,px,py,16,16,Colors[c],6);
        if(!c && ghostCell) {
            HPEN pen=CreatePen(PS_SOLID,1,rgb(0x658493)); HGDIOBJ oldP=SelectObject(dc,pen);
            HGDIOBJ oldB=SelectObject(dc,GetStockObject(NULL_BRUSH)); RoundRect(dc,px,py,px+16,py+16,6,6);
            SelectObject(dc,oldP); SelectObject(dc,oldB); DeleteObject(pen);
        }
    }
    text(dc,"SCORE",228,64,0,0x839baa); char s[96];
    std::snprintf(s,sizeof(s),"%d",game.score()); text(dc,s,228,84,0,0xe9f4fa,27);
    std::snprintf(s,sizeof(s),"LV %d  /  LINES %d",game.level(),game.lines()); text(dc,s,228,121,0,0x839baa);
    std::snprintf(s,sizeof(s),"BEST %d",best); text(dc,s,228,140,0,0x839baa);
    text(dc,"NEXT",228,163,0,0x839baa);
    auto next=blocks::Engine::shape(game.next(),0);
    for(int y=0;y<4;++y) for(int x=0;x<4;++x)
        box(dc,228+x*18,185+y*18,16,16,Colors[(next & (1u<<(y*4+x))) ? game.next()+1 : 0],6);
    text(dc,"HOLD TO MOVE",228,263,0,0x839baa,14);
    for(int i=0;i<7;++i) {
        const auto &b=buttons[i]; box(dc,b.x,b.y,b.w,b.h,0x203d50,22);
        const char *caption=b.caption;
        if(i==4) caption=game.over()?"RETRY":(game.paused()?"PLAY":"PAUSE");
        text(dc,caption,b.x,b.y+(b.h-20)/2,b.w,0xe9f4fa,i==6?12:18,true);
    }
    if(game.over() || game.paused()) {
        box(dc,34,222,154,52,0x0b1822,10);
        text(dc,game.over()?"GAME OVER":(started?"PAUSED":"TAP PLAY"),34,236,154,0xe9f4fa,18,true);
    }
}
LRESULT CALLBACK windowProc(HWND window,UINT message,WPARAM w,LPARAM l) {
    switch(message) {
    case WM_CREATE: restart(); SetTimer(window,1,40,nullptr); return 0;
    case WM_TIMER: {
        DWORD now=GetTickCount(), elapsed=now-last; last=now;
        if(held>=0 && static_cast<LONG>(now-nextRepeat)>=0) { action(held); nextRepeat=now+90; }
        if(game.active()) { accumulated += std::min(elapsed,DWORD{200});
            if(accumulated>=static_cast<DWORD>(game.interval())) { accumulated=0; game.step(); best=std::max(best,game.score()); }
        }
        InvalidateRect(window,nullptr,FALSE); return 0;
    }
    case WM_LBUTTONDOWN: {
        int x=LOWORD(l),y=HIWORD(l);
        for(int i=0;i<7;++i) { const auto &b=buttons[i];
            if(x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h) {
                if(i==6) { DestroyWindow(window); return 0; }
                action(i); if(i<2) { held=i; nextRepeat=GetTickCount()+350; SetCapture(window); } break;
            }
        }
        InvalidateRect(window,nullptr,FALSE); return 0;
    }
    case WM_LBUTTONUP: held=-1; ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: held=-1; return 0;
    case WM_ACTIVATE: if(LOWORD(w)==WA_INACTIVE) { game.setPaused(true); held=-1; } return 0;
    case WM_KEYDOWN:
        if ((w == VK_SPACE || w == 'P' || w == VK_RETURN || w == 'R') && (l & (LPARAM{1} << 30))) return 0;
        switch(w) {
        case VK_LEFT: action(0); break; case VK_RIGHT: action(1); break; case VK_UP: action(2); break;
        case VK_DOWN: game.step(true); break; case VK_SPACE: action(3); break;
        case 'P': case VK_RETURN: action(4); break; case 'R': action(5); break;
        case VK_ESCAPE: DestroyWindow(window); return 0;
        }
        InvalidateRect(window,nullptr,FALSE); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc=BeginPaint(window,&ps),memory=CreateCompatibleDC(dc);
        HBITMAP bmp=CreateCompatibleBitmap(dc,480,480); HGDIOBJ old=SelectObject(memory,bmp);
        paint(memory); BitBlt(dc,0,0,480,480,memory,0,0,SRCCOPY);
        SelectObject(memory,old); DeleteObject(bmp); DeleteDC(memory); EndPaint(window,&ps); return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_DESTROY: KillTimer(window,1); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(window,message,w,l);
}
bool screenshot(const char *path) {
    game.reset(42); game.setPaused(false); started=true;
    for(int i=0;i<8;++i) { for(int j=0;j<(i%4);++j) game.rotate();
        for(int j=0;j<4;++j) game.move(i%2?1:-1); game.drop(); }
    best=game.score(); for(int i=0;i<5;++i) game.step();
    HDC dc=CreateCompatibleDC(nullptr); BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth=480; info.bmiHeader.biHeight=-480;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    void *pixels=nullptr; HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bitmap) { DeleteDC(dc); return false; }
    HGDIOBJ old=SelectObject(dc,bitmap); paint(dc); GdiFlush();
    BITMAPFILEHEADER header{}; header.bfType=0x4d42; header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);
    header.bfSize=header.bfOffBits+480*480*4;
    FILE *file=nullptr; fopen_s(&file,path,"wb");
    if(file) { fwrite(&header,sizeof(header),1,file); fwrite(&info.bmiHeader,sizeof(BITMAPINFOHEADER),1,file);
        fwrite(pixels,480*480*4,1,file); fclose(file); }
    SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc); return file!=nullptr;
}
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR args,int show) {
    SetProcessDPIAware();
    if(std::strstr(args,"--screenshot")) return screenshot("blocks-preview.bmp")?0:1;
    WNDCLASSA wc{}; wc.lpfnWndProc=windowProc; wc.hInstance=instance; wc.lpszClassName="BlocksTouchPreview";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW); RegisterClassA(&wc);
    RECT rect{0,0,480,480}; DWORD style=WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&rect,style,FALSE);
    HWND window=CreateWindowA(wc.lpszClassName,"Blocks - touch game preview (no device connection)",style,
        CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
    if(!window) return 1; ShowWindow(window,show); MSG message;
    while(GetMessage(&message,nullptr,0,0)>0) { TranslateMessage(&message); DispatchMessage(&message); }
    return 0;
}
