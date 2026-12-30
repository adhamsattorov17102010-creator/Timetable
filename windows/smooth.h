// A wheel step covers 43 logical pixels. High resolution wheels contribute fractions.
struct WidgetWheel{
    ULONGLONG last=0,changed=0;
    double visible=0,target=0;
    bool moving=false;
    void stop(){
        if(moving){KillTimer(window,4);moving=false;ui.smoothTop=-1;redraw();}
    }
    void input(int delta){
        Agenda a(plan,ui,locate(plan,ui.now));
        if(!a.maxFirst||!delta)return;
        changed=GetTickCount64();
        if(!moving){last=changed;target=visible=a.first*43.;}
        double dest=std::clamp(target-43.*delta/WHEEL_DELTA,0.,43.*a.maxFirst);
        if(dest==target)return;
        target=dest;
        if(!moving){
            moving=true;ui.focus=ui.hover=0;ui.smoothTop=(int)visible;browse(a.day,a.first);
            BOOL allow=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&allow,0);
            if(!allow||!SetTimer(window,4,15,nullptr)){
                browse(a.day,(int)std::lround(target/43));stop();
            }
        }
    }
    void tick(){
        if(!moving)return;
        ULONGLONG now=GetTickCount64();
        double dt=std::max(1.,double(now-last));last=now;
        if(now-changed>85)target=43.*std::round(target/43.);
        visible+=(target-visible)*(1.-std::exp(-dt/40.));
        ui.smoothTop=(int)std::round(visible);
        ui.offset=(int)std::round(visible/43.);
        if(std::abs(target-visible)<0.55&&target==43.*ui.offset)stop();
        else{
            RECT r={0,px(339),px(W),px(556)};
            InvalidateRect(window,&r,FALSE);
        }
    }
} wheel;
