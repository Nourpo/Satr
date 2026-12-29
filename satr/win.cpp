// Copyright (C) 2026 Nourpo
// SPDX-License-Identifier: GPL-3.0-only

#define UNICODE
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <climits>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// Generic Windows host. The Blood program owns application state, UI layout,
// hit testing, actions, file policy and media processing.
namespace {
using string16 = std::wstring;
using bytes = const unsigned char*;
constexpr wchar_t class_name[] = L"SatrBloodHost";
struct Event {
    int action, x, y;
    std::vector<string16> files;
};
struct Canvas {
    HWND window = nullptr;
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    void *pixels = nullptr;
    int width = 0, height = 0;
    double scale = 1;
    int x = -1, y = -1, last_x = -1, last_y = -1;
    int leftEnd = 0, rightStart = 720, pressedControl = 0;
    bool hand = false, tracking = false, pressed = false, closing = false;
    bool ole = false;
    ULONG_PTR gdiplus = 0;
    string16 title, cached_path;
    ULONGLONG cached_size = 0;
    FILETIME cached_time{};
    std::unique_ptr<Gdiplus::Bitmap> poster, photo;
    std::map<std::pair<int,int>,HFONT> fonts;
    std::map<int,HICON> icons;
    std::deque<Event> pending;
    std::vector<string16> files;
} c;

int px(int v) { return int(std::lround(v * c.scale)); }
int logical(int v) { return int(std::floor(v / c.scale)); }
COLORREF colorref(int rgb) { return RGB((rgb>>16)&255, (rgb>>8)&255, rgb&255); }
Gdiplus::Color color(int rgb) { return Gdiplus::Color(0xff000000u | (unsigned(rgb) & 0xffffffu)); }

string16 wide(bytes data, size_t n) {
    if (!data || n == 0 || n > INT_MAX) return {};
    auto s = reinterpret_cast<const char*>(data);
    int len = MultiByteToWideChar(CP_UTF8, 0, s, int(n), nullptr, 0);
    if (!len) return {};
    string16 out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, int(n), out.data(), len);
    return out;
}

int send_path(const string16 &text, unsigned char *buf, size_t cap) {
    if (!buf || !cap || text.empty() || text.size()>INT_MAX) return 0;
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
        int(text.size()), nullptr, 0, nullptr, nullptr);
    if (n<=0 || size_t(n)>cap) return 0;
    int used = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
        int(text.size()), reinterpret_cast<char*>(buf), n, nullptr, nullptr);
    if (size_t(used)<cap) buf[used]=0;
    return used;
}

HICON get_icon(int size) {
    auto &icon = c.icons[size];
    if (!icon) icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(101), IMAGE_ICON, size, size, LR_DEFAULTCOLOR));
    return icon;
}

void enqueue(int action, int x, int y) {
    c.last_x=x; c.last_y=y;
    if (action==2 && !c.pending.empty() && c.pending.back().action==2) {
        c.pending.back().x=x; c.pending.back().y=y;
    } else c.pending.push_back({action,x,y,{}});
}

void present(HDC dest, const RECT& r) {
    if (c.dc && c.bitmap)
        BitBlt(dest,r.left,r.top,r.right-r.left,r.bottom-r.top,c.dc,r.left,r.top,SRCCOPY);
}

// Two window controls at the left of the RTL header. Keep them operational
// while the Blood event loop is waiting on a child process.
int caption_control(int x,int y) {
    if (y<12 || y>=56 || x<14 || x>=98) return 0;
    return x<56 ? 1 : 2;
}

LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    switch (m) {
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(b),GET_Y_LPARAM(b)};
        ScreenToClient(w,&p);
        int x=logical(p.x), y=logical(p.y);
        if (p.x<0 || p.y<0 || p.x>=c.width || p.y>=c.height) return HTNOWHERE;
        if (y>=68 || caption_control(x,y)) return HTCLIENT;
        if (y>=10 && y<58 && ((x>=114 && x<c.leftEnd) || (x>=c.rightStart && x<700)))
            return HTCLIENT;
        return HTCAPTION;
    }
    case WM_NCLBUTTONDBLCLK:
        if (a==HTCAPTION) return 0;
        break;
    case WM_NCRBUTTONUP:
        if (a==HTCAPTION) {
            HMENU menu=GetSystemMenu(w,FALSE);
            if (menu) {
                int choice=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD,
                    GET_X_LPARAM(b),GET_Y_LPARAM(b),0,w,nullptr);
                if (choice) PostMessageW(w,WM_SYSCOMMAND,choice,0);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dest=BeginPaint(w,&ps);
        present(dest,ps.rcPaint);
        EndPaint(w,&ps);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(b)==HTCLIENT) {
            SetCursor(LoadCursorW(nullptr,c.hand ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE: {
        if (!c.tracking) {
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};
            c.tracking=TrackMouseEvent(&t)!=FALSE;
        }
        int x=logical(GET_X_LPARAM(b)), y=logical(GET_Y_LPARAM(b));
        if (x!=c.last_x || y!=c.last_y) enqueue(2,x,y);
        return 0;
    }
    case WM_MOUSELEAVE: c.tracking=false; enqueue(2,-1,-1); return 0;
    case WM_LBUTTONDOWN:
        c.pressedControl=caption_control(logical(GET_X_LPARAM(b)),logical(GET_Y_LPARAM(b)));
        SetFocus(w); SetCapture(w); c.pressed=true; return 0;
    case WM_LBUTTONUP:
        if (c.pressed) {
            int down=c.pressedControl;
            c.pressed=false;
            if (GetCapture()==w) ReleaseCapture();
            int x=GET_X_LPARAM(b), y=GET_Y_LPARAM(b);
            int up=caption_control(logical(x),logical(y));
            if (down || up) {
                if (down==up && up==1) PostMessageW(w,WM_CLOSE,0,0);
                if (down==up && up==2) ShowWindow(w,SW_MINIMIZE);
                return 0;
            }
            if (x>=0 && y>=0 && x<c.width && y<c.height) enqueue(1,logical(x),logical(y));
        }
        return 0;
    case WM_CAPTURECHANGED: c.pressed=false; return 0;
    case WM_KEYDOWN: {
        int action=0;
        switch(a) {
        case VK_ESCAPE: action=5; break;
        case VK_RETURN: action=6; break;
        case VK_LEFT: action=7; break;
        case VK_RIGHT: action=8; break;
        case VK_TAB: action=9; break;
        }
        if (action) {
            if ((action!=5 && action!=6) || !(b & (1L<<30)))
                enqueue(action,c.last_x,c.last_y);
            return 0;
        }
        break;
    }
    case WM_DROPFILES: {
        HDROP drop=reinterpret_cast<HDROP>(a);
        UINT total=DragQueryFileW(drop,0xffffffffu,nullptr,0);
        POINT p{};
        DragQueryPoint(drop,&p);
        Event event{4,logical(p.x),logical(p.y),{}};
        for (UINT i=0; i<std::min(total,256u); ++i) {
            UINT n=DragQueryFileW(drop,i,nullptr,0);
            if (!n) continue;
            string16 name(n+1,L'\0');
            UINT used=DragQueryFileW(drop,i,name.data(),n+1);
            if (used) { name.resize(used); event.files.push_back(std::move(name)); }
        }
        DragFinish(drop);
        if (!event.files.empty()) c.pending.push_back(std::move(event));
        return 0;
    }
    case WM_CLOSE:
        if (!c.closing) { c.closing=true; enqueue(3,c.last_x,c.last_y); }
        return 0;
    case WM_DESTROY: c.window=nullptr; return 0;
    }
    return DefWindowProcW(w,m,a,b);
}

void round_path(Gdiplus::GraphicsPath& p,float x,float y,float w,float h,float r) {
    float d=std::min({2*r,w,h});
    if (d<=1) p.AddRectangle(Gdiplus::RectF(x,y,w,h));
    else {
        p.AddArc(x,y,d,d,180.f,90.f); p.AddArc(x+w-d,y,d,d,270.f,90.f);
        p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f); p.AddArc(x,y+h-d,d,d,90.f,90.f);
        p.CloseFigure();
    }
}

std::unique_ptr<Gdiplus::Bitmap> copy_image(Gdiplus::Bitmap &source) {
    if (source.GetLastStatus()!=Gdiplus::Ok) return {};
    auto width=source.GetWidth(), height=source.GetHeight();
    if (!width || !height || uint64_t(width)*height>64000000u) return {};
    auto bitmap=std::make_unique<Gdiplus::Bitmap>(int(width),int(height),PixelFormat32bppPARGB);
    Gdiplus::Graphics g(bitmap.get());
    if (g.DrawImage(&source,0,0,int(width),int(height))!=Gdiplus::Ok) return {};
    return bitmap;
}

std::unique_ptr<Gdiplus::Bitmap> load_poster() {
    auto instance=GetModuleHandleW(nullptr);
    HRSRC resource=FindResourceW(instance,MAKEINTRESOURCEW(102),RT_RCDATA);
    if (!resource) return {};
    DWORD n=SizeofResource(instance,resource);
    auto data=LockResource(LoadResource(instance,resource));
    if (!data || !n) return {};
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE,n);
    if (!block) return {};
    auto ptr=GlobalLock(block);
    if (!ptr) { GlobalFree(block); return {}; }
    std::memcpy(ptr,data,n);
    GlobalUnlock(block);
    IStream *stream=nullptr;
    if (FAILED(CreateStreamOnHGlobal(block,TRUE,&stream))) {
        GlobalFree(block); return {};
    }
    std::unique_ptr<Gdiplus::Bitmap> result;
    {
        Gdiplus::Bitmap source(stream,FALSE);
        result=copy_image(source);
    }
    stream->Release();
    return result;
}

Gdiplus::Bitmap* image_for(const string16& path) {
    if (path.empty()) {
        if (!c.poster) c.poster=load_poster();
        return c.poster.get();
    }
    WIN32_FILE_ATTRIBUTE_DATA meta{};
    if (!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&meta)) return nullptr;
    ULONGLONG size=(ULONGLONG(meta.nFileSizeHigh)<<32) | meta.nFileSizeLow;
    if (!c.photo || c.cached_path!=path || c.cached_size!=size ||
        CompareFileTime(&meta.ftLastWriteTime,&c.cached_time)!=0) {
        // GDI+ keeps the original file open until its source object is destroyed.
        // Store decoded pixels only so the producer can freely replace the file.
        Gdiplus::Bitmap source(path.c_str(),FALSE);
        c.photo=copy_image(source);
        c.cached_path=path; c.cached_time=meta.ftLastWriteTime; c.cached_size=size;
    }
    return c.photo.get();
}
} // namespace

extern "C" {
void sat_close() {
    if (c.window) DestroyWindow(c.window);
    if (c.dc && c.previous) SelectObject(c.dc,c.previous);
    if (c.bitmap) DeleteObject(c.bitmap);
    if (c.dc) DeleteDC(c.dc);
    for (auto &font:c.fonts) if (font.second) DeleteObject(font.second);
    UnregisterClassW(class_name,GetModuleHandleW(nullptr));
    for (auto &icon:c.icons) if (icon.second) DestroyIcon(icon.second);
    c.poster.reset(); c.photo.reset();
    if (c.gdiplus) Gdiplus::GdiplusShutdown(c.gdiplus);
    if (c.ole) OleUninitialize();
    c=Canvas{};
}

int sat_open(int w,int h,bytes title,size_t n) {
    if (c.window || w<1 || h<1 || w>16384 || h>16384) return 0;
    SetProcessDPIAware();
    c.ole=SUCCEEDED(OleInitialize(nullptr));
    Gdiplus::GdiplusStartupInput options;
    if (Gdiplus::GdiplusStartup(&c.gdiplus,&options,nullptr)!=Gdiplus::Ok) {
        sat_close(); return 0;
    }
    c.title=wide(title,n);
    auto instance=GetModuleHandleW(nullptr);
    WNDCLASSEXW cls{};
    cls.cbSize=sizeof(cls); cls.hInstance=instance; cls.lpfnWndProc=procedure;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hIcon=get_icon(GetSystemMetrics(SM_CXICON));
    cls.hIconSm=get_icon(GetSystemMetrics(SM_CXSMICON));
    cls.lpszClassName=class_name;
    if (!RegisterClassExW(&cls)) { sat_close(); return 0; }

    constexpr DWORD style=WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX;
    constexpr DWORD exstyle=WS_EX_APPWINDOW|WS_EX_ACCEPTFILES;
    RECT work{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)) {
        work.right=GetSystemMetrics(SM_CXSCREEN); work.bottom=GetSystemMetrics(SM_CYSCREEN);
    }
    int space_x=work.right-work.left, space_y=work.bottom-work.top;
    HDC desktop=GetDC(nullptr);
    double dpi=GetDeviceCaps(desktop,LOGPIXELSX)/96.0;
    c.scale=std::min({dpi,double(space_x-24)/w,double(space_y-24)/h});
    c.width=std::max(px(w),1); c.height=std::max(px(h),1);
    c.dc=CreateCompatibleDC(desktop);
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=c.width; info.bmiHeader.biHeight=-c.height;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    c.bitmap=CreateDIBSection(desktop,&info,DIB_RGB_COLORS,&c.pixels,nullptr,0);
    ReleaseDC(nullptr,desktop);
    if (!c.dc || !c.bitmap || c.scale<=0) { sat_close(); return 0; }
    c.previous=SelectObject(c.dc,c.bitmap);
    SetBkMode(c.dc,TRANSPARENT);
    RECT bounds{0,0,c.width,c.height};
    SetDCBrushColor(c.dc,colorref(0x14171B));
    FillRect(c.dc,&bounds,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    int outer_w=c.width, outer_h=c.height;
    c.window=CreateWindowExW(exstyle,class_name,c.title.c_str(),style,
        work.left+(space_x-outer_w)/2,work.top+(space_y-outer_h)/2,
        outer_w,outer_h,nullptr,nullptr,instance,nullptr);
    if (!c.window) { sat_close(); return 0; }
    BOOL dark=TRUE;
    if (FAILED(DwmSetWindowAttribute(c.window,20,&dark,sizeof(dark))))
        DwmSetWindowAttribute(c.window,19,&dark,sizeof(dark));
    const DWORD rounded=2, noBorder=0xfffffffe;
    if (FAILED(DwmSetWindowAttribute(c.window,33,&rounded,sizeof(rounded)))) {
        auto mask=CreateRoundRectRgn(0,0,c.width+1,c.height+1,px(22),px(22));
        if (mask && !SetWindowRgn(c.window,mask,FALSE)) DeleteObject(mask);
    }
    DwmSetWindowAttribute(c.window,34,&noBorder,sizeof(noBorder));
    DragAcceptFiles(c.window,TRUE);
    ShowWindow(c.window,SW_SHOWNORMAL);
    UpdateWindow(c.window);
    return 1;
}

int sat_poll(int wait_ms) {
    const ULONGLONG until=GetTickCount64()+std::max(0,wait_ms);
    for (;;) {
        MSG msg{};
        while (c.pending.empty() && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if (msg.message==WM_QUIT) return 3;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        if (!c.pending.empty()) {
            auto event=std::move(c.pending.front()); c.pending.pop_front();
            c.x=event.x; c.y=event.y;
            if (event.action==3) c.closing=false;
            if (event.action==4) c.files=std::move(event.files);
            return event.action;
        }
        if (!c.window) return 3;
        ULONGLONG now=GetTickCount64();
        if (wait_ms>=0 && now>=until) return 0;
        DWORD timeout=wait_ms<0 ? INFINITE : DWORD(until-now);
        if (MsgWaitForMultipleObjectsEx(0,nullptr,timeout,QS_ALLINPUT,MWMO_INPUTAVAILABLE)!=WAIT_OBJECT_0)
            return 0;
    }
}
int sat_x() { return c.x; }
int sat_y() { return c.y; }
void sat_header(int leftEnd,int rightStart) {
    c.leftEnd=leftEnd; c.rightStart=rightStart;
}
int sat_cursor(int hand) {
    c.hand=(hand!=0);
    if (c.tracking) SetCursor(LoadCursorW(nullptr,c.hand ? IDC_HAND : IDC_ARROW));
    return c.hand ? 1 : 0;
}
void sat_begin(int rgb) {
    if (!c.dc) return;
    SetDCBrushColor(c.dc,colorref(rgb));
    RECT area{0,0,c.width,c.height};
    FillRect(c.dc,&area,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
void sat_end() {
    if (!c.window) return;
    HDC dest=GetDC(c.window);
    RECT area{0,0,c.width,c.height};
    present(dest,area);
    ReleaseDC(c.window,dest);
}
void sat_box(int x,int y,int w,int h,int radius,int fill,int border) {
    if (!c.dc || w<=0 || h<=0) return;
    Gdiplus::Graphics g(c.dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath path;
    float stroke=std::max(1.f,float(c.scale));
    float offset=border<0 ? 0 : stroke/2;
    float width=px(x+w)-px(x)-offset*2, height=px(y+h)-px(y)-offset*2;
    if (width<=0 || height<=0) return;
    round_path(path,px(x)+offset,px(y)+offset,width,height,float(px(radius)));
    if (fill>=0) { Gdiplus::SolidBrush brush(color(fill)); g.FillPath(&brush,&path); }
    if (border>=0) { Gdiplus::Pen pen(color(border),stroke); g.DrawPath(&pen,&path); }
}
void sat_line(int x1,int y1,int x2,int y2,int thickness,int rgb) {
    if (!c.dc || thickness<=0 || rgb<0) return;
    Gdiplus::Graphics g(c.dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Pen pen(color(rgb),std::max(1.f,float(thickness*c.scale)));
    pen.SetLineCap(Gdiplus::LineCapRound,Gdiplus::LineCapRound,Gdiplus::DashCapRound);
    g.DrawLine(&pen,px(x1),px(y1),px(x2),px(y2));
}
void sat_text(int x,int y,int w,int h,int size,int weight,int rgb,int align,bytes text,size_t n) {
    if (!c.dc || !n || w<=0 || h<=0 || size<=0) return;
    string16 s=wide(text,n);
    int height=std::max(px(size),1);
    if (weight==0) weight=400;
    if (weight==1) weight=700;
    weight=std::clamp(weight,100,900);
    auto &font=c.fonts[{height,weight}];
    if (!font) font=CreateFontW(-height,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_NATURAL_QUALITY,DEFAULT_PITCH|FF_SWISS,
        weight>=550 && weight<700 ? L"Segoe UI Semibold" : L"Segoe UI");
    HGDIOBJ old=SelectObject(c.dc,font);
    SetTextColor(c.dc,colorref(rgb));
    RECT rect{px(x),px(y),px(x+w),px(y+h)};
    UINT flags=DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS;
    if (align==1 || align==2) flags|=DT_RTLREADING;
    if (align==1 || align==4) flags|=DT_CENTER;
    if (align==2 || align==3) flags|=DT_RIGHT;
    DrawTextW(c.dc,s.data(),int(s.size()),&rect,flags);
    SelectObject(c.dc,old);
}
void sat_image(int x,int y,int w,int h,int radius,bytes path,size_t n) {
    if (!c.dc || w<=0 || h<=0) return;
    auto image=image_for(wide(path,n));
    if (!image) return;
    unsigned iw=image->GetWidth(), ih=image->GetHeight();
    double fit=std::min(double(px(w))/iw,double(px(h))/ih);
    int tw=int(std::lround(iw*fit)), th=int(std::lround(ih*fit));
    int left=px(x)+(px(w)-tw)/2, top=px(y)+(px(h)-th)/2;
    Gdiplus::Graphics g(c.dc);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::GraphicsPath clipping;
    round_path(clipping,float(left),float(top),float(tw),float(th),float(px(radius)));
    g.SetClip(&clipping);
    Gdiplus::ImageAttributes opts;
    opts.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
    g.DrawImage(image,Gdiplus::Rect(left,top,tw,th),0,0,int(iw),int(ih),Gdiplus::UnitPixel,&opts);
}
void sat_icon(int x,int y,int size) {
    if (!c.dc || size<=0) return;
    int width=std::max(px(size),1);
    auto icon=get_icon(width);
    if (icon) DrawIconEx(c.dc,px(x),px(y),icon,width,width,0,nullptr,DI_NORMAL);
}

int sat_pick(int kind,unsigned char *buf,size_t cap) {
    if (!buf || !cap || kind<0 || kind>2) return 0;
    static constexpr wchar_t film[]=L"ملفات الفيديو\0*.mp4;*.mkv;*.mov;*.avi;*.webm;*.wmv;*.m4v;*.mpeg;*.mpg;*.ts;*.m2ts;*.flv;*.3gp;*.mts;*.vob;*.ogv\0\0";
    static constexpr wchar_t sub[]=L"ملفات الترجمة\0*.srt;*.vtt;*.ass;*.ssa\0\0";
    static constexpr wchar_t output[]=L"MP4\0*.mp4\0\0";
    std::vector<wchar_t> filename(32768,0);
    OPENFILENAMEW f{};
    f.lStructSize=sizeof(f); f.hwndOwner=c.window;
    f.lpstrFilter=kind==0 ? film : kind==1 ? sub : output;
    f.lpstrTitle=kind==0 ? L"اختر الفيلم" : kind==1 ? L"اختر ملف الترجمة" : L"حفظ النسخة المترجمة";
    f.lpstrFile=filename.data(); f.nMaxFile=DWORD(filename.size());
    f.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_HIDEREADONLY|OFN_PATHMUSTEXIST;
    BOOL ok;
    if (kind==2) {
        f.lpstrDefExt=L"mp4";
        f.Flags|=OFN_NOTESTFILECREATE;
        lstrcpyW(filename.data(),L"فيلم مترجم.mp4");
        ok=GetSaveFileNameW(&f);
    } else {
        f.Flags|=OFN_FILEMUSTEXIST;
        ok=GetOpenFileNameW(&f);
    }
    return ok ? send_path(filename.data(),buf,cap) : 0;
}
int sat_drop(int index,unsigned char *buf,size_t cap) {
    if (index<0 || size_t(index)>=c.files.size()) return 0;
    return send_path(c.files[index],buf,cap);
}
int sat_menu(int x,int y,bytes items,size_t n) {
    if (!c.window || !n) return 0;
    const auto source=wide(items,n);
    HMENU menu=CreatePopupMenu();
    if (!menu) return 0;
    UINT id=0;
    for (size_t start=0;start<source.size();) {
        auto end=source.find(L'\n',start);
        auto label=source.substr(start,end-start);
        if (!label.empty() && label.back()==L'\r') label.pop_back();
        for (size_t pos=0;(pos=label.find(L'&',pos))!=string16::npos;pos+=2)
            label.insert(pos,L"&");
        AppendMenuW(menu,MF_STRING,++id,label.c_str());
        if (end==string16::npos) break;
        start=end+1;
    }
    POINT p{px(x),px(y)};
    ClientToScreen(c.window,&p);
    int result=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON|
        TPM_RIGHTALIGN|TPM_TOPALIGN|TPM_LAYOUTRTL,p.x,p.y,0,c.window,nullptr);
    DestroyMenu(menu);
    return result;
}
void sat_msg(bytes text,size_t n) {
    MessageBoxW(c.window,wide(text,n).c_str(),c.title.c_str(),MB_OK|MB_ICONINFORMATION|MB_RTLREADING|MB_RIGHT);
}
int sat_ask(bytes text,size_t n) {
    return MessageBoxW(c.window,wide(text,n).c_str(),c.title.c_str(),
        MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2|MB_RTLREADING|MB_RIGHT)==IDYES;
}
int sat_capture(bytes path,size_t n) {
    if (!c.dc || !n) return 0;
    GdiFlush();
    static const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    Gdiplus::Bitmap frame(c.width,c.height,4*c.width,PixelFormat32bppRGB,static_cast<BYTE*>(c.pixels));
    return frame.Save(wide(path,n).c_str(),&png,nullptr)==Gdiplus::Ok;
}
} // extern "C"

namespace {
struct NumberDialog {
    int value, low, high, digits;
    string16 title;
    HFONT font=nullptr;
    HWND edit=nullptr;

    string16 format(int number) const {
        int64_t a=number;
        string16 s=std::to_wstring(a<0 ? -a : a);
        if (digits) {
            if (s.size()<=size_t(digits)) s.insert(0,digits+1-s.size(),L'0');
            s.insert(s.size()-digits,L".");
        }
        return number<0 ? L"-"+s : s;
    }

    bool parse() {
        wchar_t buf[48]{};
        GetWindowTextW(edit,buf,48);
        int64_t scaled=0;
        bool minus=false, sign=false, dot=false, any=false;
        int decimals=0;
        for (wchar_t ch:buf) {
            if (!ch) break;
            if (ch==L' ' || ch==L'\t' || ch==0x200e || ch==0x200f || ch==0x061c) continue;
            if (ch==L'+' || ch==L'-' || ch==0x2212) {
                if (sign || dot || any) return false;
                sign=true; minus=ch!=L'+'; continue;
            }
            if (ch==L'.' || ch==L',' || ch==0x066b || ch==0x060c) {
                if (!digits || dot) return false;
                dot=true; continue;
            }
            if (ch>=0x0660 && ch<=0x0669) ch=wchar_t(L'0'+ch-0x0660);
            if (ch>=0x06f0 && ch<=0x06f9) ch=wchar_t(L'0'+ch-0x06f0);
            if (ch<L'0' || ch>L'9' || (dot && ++decimals>digits)) return false;
            scaled=10*scaled+(ch-L'0');
            if (scaled>2147483648LL) return false;
            any=true;
        }
        if (!any) return false;
        while (decimals++<digits) scaled*=10;
        if (minus) scaled=-scaled;
        if (scaled<low || scaled>high) return false;
        value=int(scaled);
        return true;
    }
};

INT_PTR CALLBACK number_proc(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
    auto d=reinterpret_cast<NumberDialog*>(GetWindowLongPtrW(dialog,DWLP_USER));
    if (msg==WM_INITDIALOG) {
        d=reinterpret_cast<NumberDialog*>(lp);
        SetWindowLongPtrW(dialog,DWLP_USER,lp);
        SetWindowTextW(dialog,d->title.c_str());
        BOOL dark=TRUE;
        DwmSetWindowAttribute(dialog,20,&dark,sizeof(dark));
        RECT frame{0,0,px(338),px(158)}, owner{};
        GetWindowRect(c.window,&owner);
        AdjustWindowRectEx(&frame,DWORD(GetWindowLongPtrW(dialog,GWL_STYLE)),FALSE,
            DWORD(GetWindowLongPtrW(dialog,GWL_EXSTYLE)));
        int width=frame.right-frame.left, height=frame.bottom-frame.top;
        SetWindowPos(dialog,nullptr,(owner.left+owner.right-width)/2,
            (owner.top+owner.bottom-height)/2,width,height,SWP_NOZORDER);
        auto control=[&](const wchar_t *type,const string16& caption,DWORD style,
                         int id,int x,int y,int w,int h) {
            HWND widget=CreateWindowExW(0,type,caption.c_str(),WS_CHILD|WS_VISIBLE|style,
                px(x),px(y),px(w),px(h),dialog,reinterpret_cast<HMENU>(INT_PTR(id)),
                GetModuleHandleW(nullptr),nullptr);
            SendMessageW(widget,WM_SETFONT,reinterpret_cast<WPARAM>(d->font),TRUE);
            return widget;
        };
        d->edit=control(L"EDIT",d->format(d->value),WS_TABSTOP|WS_BORDER|ES_CENTER|ES_AUTOHSCROLL,101,20,20,298,31);
        SendMessageW(d->edit,EM_SETLIMITTEXT,46,0);
        auto range=L"من \u200e"+d->format(d->low)+L"\u200e إلى \u200e"+d->format(d->high)+L"\u200e";
        control(L"STATIC",range,SS_CENTER|SS_CENTERIMAGE,102,20,56,298,26);
        control(L"BUTTON",L"موافق",BS_DEFPUSHBUTTON|WS_TABSTOP,IDOK,170,103,148,36);
        control(L"BUTTON",L"إلغاء",BS_PUSHBUTTON|WS_TABSTOP,IDCANCEL,20,103,140,36);
        SendMessageW(dialog,DM_SETDEFID,IDOK,0);
        SendMessageW(d->edit,EM_SETSEL,0,-1);
        SetFocus(d->edit);
        return FALSE;
    }
    if (msg==WM_CTLCOLORDLG || msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT) {
        HDC dc=reinterpret_cast<HDC>(wp);
        auto bg=msg==WM_CTLCOLOREDIT ? RGB(48,55,64) : RGB(27,31,37);
        SetBkColor(dc,bg); SetDCBrushColor(dc,bg);
        SetTextColor(dc,msg==WM_CTLCOLORSTATIC ? RGB(190,201,212) : RGB(255,255,255));
        return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
    if (msg==WM_COMMAND && LOWORD(wp)==IDOK && d) {
        if (d->parse()) EndDialog(dialog,IDOK);
        else {
            MessageBeep(MB_ICONWARNING);
            SetFocus(d->edit);
            SendMessageW(d->edit,EM_SETSEL,0,-1);
        }
        return TRUE;
    }
    if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
        EndDialog(dialog,IDCANCEL); return TRUE;
    }
    return FALSE;
}
} // namespace

extern "C" int sat_number(int initial,int minval,int maxval,int precision,bytes title,size_t n) {
    if (!c.window || minval>maxval || precision<0 || precision>9) return initial;
    NumberDialog d{initial,minval,maxval,precision,wide(title,n)};
    d.font=CreateFontW(-px(16),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_NATURAL_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    struct alignas(DWORD) {
        DLGTEMPLATE base;
        WORD menu,window_class,caption;
    } layout{};
    layout.base.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME;
    layout.base.cx=186; layout.base.cy=92;
    INT_PTR result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.base,
        c.window,number_proc,reinterpret_cast<LPARAM>(&d));
    if (d.font) DeleteObject(d.font);
    return result==IDOK ? d.value : initial;
}

extern "C" int sat_color(int initial_rgb) {
    static COLORREF custom[16]{};
    CHOOSECOLORW pick{};
    pick.lStructSize=sizeof(pick); pick.hwndOwner=c.window;
    pick.rgbResult=colorref(initial_rgb); pick.lpCustColors=custom;
    pick.Flags=CC_RGBINIT|CC_FULLOPEN|CC_ANYCOLOR;
    if (!ChooseColorW(&pick)) return initial_rgb;
    return (int(GetRValue(pick.rgbResult))<<16) | (int(GetGValue(pick.rgbResult))<<8)
        | int(GetBValue(pick.rgbResult));
}

namespace {
INT_PTR CALLBACK zoom_proc(HWND dialog,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG: {
        SetWindowLongPtrW(dialog,DWLP_USER,lp);
        MONITORINFO info{};
        info.cbSize=sizeof(info);
        if (!GetMonitorInfoW(MonitorFromWindow(c.window,MONITOR_DEFAULTTONEAREST),&info)) {
            EndDialog(dialog,IDCANCEL); return TRUE;
        }
        const RECT& r=info.rcMonitor;
        SetWindowPos(dialog,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,0);
        SetFocus(dialog);
        return FALSE;
    }
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(dialog,&ps);
        RECT r{};
        GetClientRect(dialog,&r);
        FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        auto image=reinterpret_cast<Gdiplus::Bitmap*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (image) {
            double fit=std::min(double(r.right)/image->GetWidth(),double(r.bottom)/image->GetHeight());
            int w=int(std::lround(image->GetWidth()*fit)), h=int(std::lround(image->GetHeight()*fit));
            Gdiplus::Graphics g(dc);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            g.DrawImage(image,int((r.right-w)/2),int((r.bottom-h)/2),w,h);
        }
        EndPaint(dialog,&ps);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp)!=IDCANCEL && LOWORD(wp)!=IDOK) return FALSE;
        break;
    case WM_KEYDOWN:
        if (wp!=VK_ESCAPE && wp!=VK_SPACE) return FALSE;
        break;
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_CLOSE: break;
    default: return FALSE;
    }
    EndDialog(dialog,IDOK);
    return TRUE;
}
} // namespace

extern "C" void sat_zoom(bytes path,size_t n) {
    if (!c.window) return;
    auto image=image_for(wide(path,n));
    if (!image) return;
    struct alignas(DWORD) {
        DLGTEMPLATE base;
        WORD menu,window_class,caption;
    } layout{};
    layout.base.style=WS_POPUP;
    DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.base,c.window,
        zoom_proc,reinterpret_cast<LPARAM>(image));
}
