// Widget motion in logical pixels. A lesson row is 43 px. One timer runs only
// while the view is moving. Re-grabbing keeps the current position and velocity.
struct WidgetWheel{
    ULONGLONG last=0,sample=0;
    double visible=0,target=0,speed=0,edge=0,anchor=0;
    int origin=0;
    bool moving=false,held=false,sliding=false,caught=false;
    bool reduced(){
        BOOL enabled=TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);
        return !enabled||flagValue(get(get(profile,"prefs"),"tt2"),"reduceMotion");
    }
    double snaps(double p){return std::clamp(43.*std::round(p/43.),0.,edge);}
    void rest(){
        if(moving||ui.smoothTop>=0){
            KillTimer(window,4);moving=false;ui.smoothTop=-1;ui.pull=0;redraw();
        }
    }
    void stop(){rest();held=sliding=caught=false;speed=0;ui.pressed=0;}
    void show(){
        const double loc=std::clamp(visible,0.,edge);
        ui.smoothTop=(int)std::round(loc);ui.pull=(int)std::round(loc-visible);
        ui.offset=(int)std::round(loc/43.);
        RECT r={0,px(338),px(W),px(558)};
        InvalidateRect(window,&r,FALSE);
    }
    void initialize(){
        Agenda a(plan,ui,locate(plan,ui.now));
        edge=43.*a.maxFirst;
        if(!moving&&ui.smoothTop<0){target=visible=a.first*43.;speed=0;}
        if(a.maxFirst>0)browse(a.day,a.first);
        ui.focus=ui.hover=0;
    }
    void animate(){
        last=GetTickCount64();
        if(reduced()||!SetTimer(window,4,12,nullptr)){
            visible=target=snaps(target);speed=0;show();rest();return;
        }
        moving=true;show();
    }
    void input(int delta){
        if(held||!delta)return;
        initialize();
        const double change=-43.*delta/WHEEL_DELTA;
        const double dest=std::clamp(target+change,0.,edge);
        if(dest==target)speed=std::clamp(speed+11*change,-950.,950.);
        target=dest;animate();
    }
    bool grab(int id,int pos){
        if(ui.mini||pos<340||pos>=555)return false;
        if(!moving&&(id<EDIT_ROW||id>=EDIT_ROW+ROWS))return false;
        held=true;caught=moving;sliding=false;origin=pos;sample=GetTickCount64();
        if(caught){KillTimer(window,4);moving=false;}
        return true;
    }
    void move(int pos){
        if(!held||(!sliding&&std::abs(pos-origin)<5))return;
        if(!sliding){
            sliding=true;ui.pressed=0;initialize();
            const double loc=std::clamp(visible,0.,edge);
            anchor=loc+(visible-loc)/(.54*std::max(.1,1.-std::abs(visible-loc)/42.));
        }
        const double raw=anchor+origin-pos,loc=std::clamp(raw,0.,edge);
        const double next=reduced()?loc:loc+.54*(raw-loc)/(1+.54*std::abs(raw-loc)/42.);
        auto now=GetTickCount64();double dt=std::clamp(double(now-sample)/1000.,.004,.09);
        speed+=(std::clamp((next-visible)/dt,-2000.,2000.)-speed)*(1-std::exp(-dt*40));
        visible=next;sample=now;show();
    }
    bool release(){
        if(!held)return false;
        const bool consume=sliding||caught;
        if(consume){
            auto age=GetTickCount64()-sample;
            if(age>32)speed*=std::exp(-.028*(age-32));
            if(sliding||age>=100)target=snaps(visible<=0.||visible>=edge||reduced()?visible:visible+speed*.14);
            animate();
        }
        held=sliding=caught=false;
        return consume;
    }
    void tick(){
        if(!moving)return;
        const auto now=GetTickCount64();
        const double dt=std::clamp((now-last)*.001,.001,.075);
        last=now;
        if(std::abs(target-visible)<.65&&std::abs(speed)<14)target=snaps(target);
        const double drag=21.3,freq=15.4,decay=std::exp(-dt*drag);
        const double c=std::cos(freq*dt),s=std::sin(freq*dt)/freq;
        const double d=visible-target,v=speed;
        visible=target+decay*(d*c+(v+drag*d)*s);
        speed=decay*(v*c-(drag*v+(drag*drag+freq*freq)*d)*s);
        if((std::abs(visible-target)<.22&&std::abs(speed)<5&&target==snaps(target))||reduced()){
            visible=target=snaps(target);speed=0;show();rest();
        }else show();
    }
} wheel;
