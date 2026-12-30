#pragma once
#include <gdiplus.h>
#include <memory>
#include <map>
using std::wstring;
wstring wide(const string& s){
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    wstring w(n,0);if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),n);return w;
}
string utf(const wchar_t* s){
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,-1,nullptr,0,nullptr,nullptr);
    if(n<2)return {};
    string v(n,0);WideCharToMultiByte(CP_UTF8,0,s,-1,v.data(),n,nullptr,nullptr);
    v.pop_back();return v;
}
namespace draw {
using namespace Gdiplus;
inline Color rgb(int value){return Color(0xff000000u|unsigned(value));}
inline void rect(GraphicsPath& path,float x,float y,float w,float h,float r){
    float d=r*2;
    path.AddArc(x,y,d,d,180.f,90.f);path.AddArc(x+w-d,y,d,d,270.f,90.f);
    path.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);path.AddArc(x,y+h-d,d,d,90.f,90.f);path.CloseFigure();
}
// One buffer for the current widget size. All resources are released
// before GDI+ shuts down, including when the display changes.
struct Surface {
    HDC dc=nullptr;
    HBITMAP bmp=nullptr;
    HGDIOBJ previous=nullptr;
    int width=0,height=0;
    void reset(){
        if(previous)SelectObject(dc,previous);
        if(bmp)DeleteObject(bmp);
        if(dc)DeleteDC(dc);
        dc=nullptr;bmp=nullptr;previous=nullptr;width=height=0;
    }
    HDC target(HDC screen,int w,int h){
        if(dc&&width==w&&height==h)return dc;
        reset();
        dc=CreateCompatibleDC(screen);
        if(!dc)return screen;
        bmp=CreateCompatibleBitmap(screen,w,h);
        if(!bmp||!(previous=SelectObject(dc,bmp))){reset();return screen;}
        width=w;height=h;
        return dc;
    }
};
struct Fonts {
    FontFamily regular{L"Segoe UI"},medium{L"Segoe UI Semibold"};
    const bool hasMedium=medium.IsAvailable();
    std::map<std::pair<float,bool>,std::unique_ptr<Font>> fonts;
    Font* find(float size,bool bold){
        auto& f=fonts[{size,bold}];
        if(!f){
            const bool useMedium=bold&&hasMedium;
            f=std::make_unique<Font>(useMedium?&medium:&regular,size,
                bold&&!useMedium?FontStyleBold:FontStyleRegular,UnitPixel);
        }
        return f.get();
    }
};
struct Canvas{
    Graphics g;
    Fonts& fonts;
    StringFormat format{StringFormatFlagsNoWrap};
    Canvas(HDC dc,float scale,Fonts& cache):g(dc),fonts(cache){
        format.SetLineAlignment(StringAlignmentCenter);
        format.SetTrimming(StringTrimmingEllipsisCharacter);
        g.SetPageUnit(UnitPixel);g.ScaleTransform(scale,scale);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    }
    GraphicsState oldClip{};
    void beginRows(int top,int height){oldClip=g.Save();g.SetClip(Rect(0,top,W,height),CombineModeIntersect);}
    void endRows(){g.Restore(oldClip);}
    void clear(int c){g.Clear(rgb(c));}
    void box(float x,float y,float w,float h,float r,int c){
        SolidBrush b(rgb(c));GraphicsPath p;rect(p,x,y,w,h,r);g.FillPath(&b,&p);
    }
    void gradient(float x,float y,float w,float h,float r,int a,int b){
        LinearGradientBrush br(PointF(x,y),PointF(x+w,y+h),rgb(a),rgb(b));
        GraphicsPath path;rect(path,x,y,w,h,r);g.FillPath(&br,&path);
    }
    void line(float x,float y,float a,float b,int c,float w){
        Pen pen(rgb(c),w);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);g.DrawLine(&pen,x,y,a,b);
    }
    void curve(float x,float y,float a,float b,float u,float v,float r,float s,int c,float w){
        Pen pen(rgb(c),w);g.DrawBezier(&pen,x,y,a,b,u,v,r,s);
    }
    void dot(float x,float y,float r,int c){
        SolidBrush brush(rgb(c));g.FillEllipse(&brush,x-r,y-r,r*2,r*2);
    }
    void arc(float x,float y,float r,float angle,float sweep,int c,float w){
        Pen pen(rgb(c),w);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawArc(&pen,x-r,y-r,r*2,r*2,angle,sweep);
    }
    void text(const string& s,float x,float y,float w,float h,float size,int c,bool bold,int align=0){
        wstring label=wide(s);
        format.SetAlignment(static_cast<StringAlignment>(align));
        SolidBrush br(rgb(c));
        g.DrawString(label.c_str(),(int)label.size(),fonts.find(size,bold),RectF(x,y,w,h),&format,&br);
    }
};
}
