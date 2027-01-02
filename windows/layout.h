#pragma once
#include "calendar.h"
#include <cmath>

const int W=364, H=596, SMALL=240, ROWS=5;
enum Action { NOTHING, PIN, SMALLER, MENU, MINIMIZE, QUIT, HOME, ADD, EARLIER, LATER, GO_LIVE,
              IMPORT, BACKUP, RESET, HELP, LIGHT, PING, UNDO_EDIT, NEXT_EXAM, PRIOR_WEEK, FOLLOW_WEEK, EXAM_POLICY, UNLINK, RELOAD, LINK_INFO, TODAY, BUILTIN, LATER_EXAM=30, CHANGE_DAY=40, EDIT_ROW=50, MODE_AUTO=60, MODE_LESSONS, MODE_EXAMS, PLANNER, RESUME_PLAN };
struct Hit {
    int id,x,y,w,h;
    string hint;
    bool has(int a,int b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
};
struct UI {
    bool pin=true,mini=false,light=false,ping=false;
    const School* school=nullptr;
    bool daysOnly=false,offline=false,builtIn=false,personal=false;
    View view=View::Auto;
    int smoothTop=-1,pull=0,pressed=0;
    int day=-1,week=0,offset=0,hover=0,focus=0;
    vector<Hit> hits;
    vector<int> laterDays;
    int hit(int x,int y)const{
        for(auto& b:hits)if(b.has(x,y))return b.id;
        return 0;
    }
    Moment now={0,0};
    std::tm calendar={};
    int liveOffset(Live l)const{
        if(l.current>=0)return 0;
        if(l.next<0&&school&&view==View::Exams&&!school->exams.empty())
            return school->exams.rbegin()->first-dayNumber(calendar);
        return l.days;
    }
    int activeDay(Live l)const{return day>=0 ? day : ((now.day+liveOffset(l))%7+7)%7;}
};
struct Agenda {
    int day,first,maxFirst,target;
    vector<int> rows;
    Agenda(const Schedule& s,const UI& ui,Live l){
        day=ui.activeDay(l);int focus=0;
        target=ui.day<0?(ui.now.day+ui.liveOffset(l)):ui.week*7+day;
        for(int i=0;i<(int)s.size();i++)if(s[i].day==day&&(!ui.school||s[i].when==target)){
            if(i==(l.current>=0?l.current:l.next))focus=(int)rows.size();
            rows.push_back(i);
        }
        maxFirst=std::max(0,(int)rows.size()-ROWS);
        first=std::min(maxFirst,ui.day<0?focus:std::max(ui.offset,0));
    }
};
int mix(int a,int b,int percent){
    int c=0;
    for(int i=0;i<24;i+=8)c|=((((a>>i)&255)*(100-percent)+((b>>i)&255)*percent)/100)<<i;
    return c;
}
string shortDay(int i){return string(weekdays[i]).substr(0,3);}
std::tm shifted(std::tm when,int n){
    when.tm_mday+=n; when.tm_hour=12;when.tm_isdst=-1;std::mktime(&when);return when;
}
string shortDate(std::tm date){return to_string(date.tm_mday)+" "+months[date.tm_mon];}
string upper(string name){for(char& c:name)if(c>='a'&&c<='z')c-=32;return name;}
string subject(string raw){
    if(raw=="Uzb.Language")return "Uzbek Language";
    if(raw=="Rus.Language")return "Russian Language";
    if(raw=="Phys.Edu")return "Physical Education";
    return raw;
}
enum Glyph {BOOK,FLASK,LEAF,FORMULA,LANG,SPORT,GLOBE,BUILDING,STAR};
Glyph iconFor(string name){
    auto k=upper(name);
    auto has=[&](string v){return k.find(v)!=string::npos;};
    if(has("CHEM"))return FLASK;
    if(has("BIOL"))return LEAF;
    if(has("MATH")||has("ALGEBRA"))return FORMULA;
    if(k=="UZBEK"||k=="RUSSIAN"||has("LANGUAGE")||has("ENGLISH"))return LANG;
    if(k=="PE"||has("PHYS.EDU")||has("PHYSICAL EDU"))return SPORT;
    if(has("HISTORY")||has("LAW"))return BUILDING;
    if(has("ZAKOVAT")||has("SPIRIT"))return STAR;
    if(k=="GP"||has("GEO"))return GLOBE;
    return BOOK;
}
template<class C>void glyph(C& c,Glyph type,float x,float y,int ink){
    auto path=[&](std::initializer_list<float> pts){
        auto k=pts.begin();float a=*k++,b=*k++;
        while(k!=pts.end()){float u=*k++,v=*k++;c.line(x+a,y+b,x+u,y+v,ink,1.55f);a=u;b=v;}
    };
    switch(type){
    case FLASK:
        path({-4,-8,4,-8});path({-2,-8,-2,-2,-7,6,-6,7,6,7,7,6,2,-2,2,-8});path({-4,2,4,2});
        c.dot(x+1,y-4,0.9f,ink);break;
    case LEAF:
        c.curve(x-5,y+5,x-11,y-6,x+3,y-4,x+7,y-8,ink,1.6f);
        c.curve(x+7,y-8,x+8,y+3,x+3,y+9,x-5,y+5,ink,1.6f);
        path({-7,8,3,-3});break;
    case FORMULA:
        path({-7,-4,-1,-4});path({-4,-7,-4,-1});path({2,-4,8,-4});
        path({-6,2,-2,6});path({-2,2,-6,6});path({2,3,8,3});path({2,6,8,6});break;
    case LANG:
        path({-7,-6,7,-6,7,4,0,4,-5,8,-5,4,-7,4,-7,-6});
        for(int i=-3;i<=3;i+=3)c.dot(x+i,y-1,0.92f,ink);break;
    case SPORT:case GLOBE:
        c.arc(x,y,7.5,0,360,ink,1.5f);path({-7,0,7,0});
        c.curve(x,y-7,x-4,y-4,x-4,y+4,x,y+7,ink,1.25f);
        c.curve(x,y-7,x+4,y-4,x+4,y+4,x,y+7,ink,1.25f);break;
    case BUILDING:
        path({-8,-3,0,-8,8,-3,-8,-3});for(int i=-5;i<=5;i+=5)path({float(i),0,float(i),5});path({-8,7,8,7});break;
    case STAR:path({0,-8,2,-2,8,0,2,2,0,8,-2,2,-8,0,-2,-2,0,-8});break;
    default:path({0,7,-7,5,-7,-7,0,-5,7,-7,7,5,0,7,0,-5});break;
    }
}
// Toolbar and mode selector stay visible in both window sizes.
template<class C>struct Panel{
    C& c;int top=0;
    void clear(int col){c.clear(col);}
    void box(float x,float y,float w,float h,float r,int col){c.box(x,y+top,w,h,r,col);}
    void gradient(float x,float y,float w,float h,float r,int a,int b){c.gradient(x,y+top,w,h,r,a,b);}
    void line(float x,float y,float u,float v,int col,float width){c.line(x,y+top,u,v+top,col,width);}
    void curve(float x,float y,float a,float b,float u,float v,float e,float f,int col,float width){c.curve(x,y+top,a,b+top,u,v+top,e,f+top,col,width);}
    void arc(float x,float y,float r,float a,float b,int col,float width){c.arc(x,y+top,r,a,b,col,width);}
    void dot(float x,float y,float r,int col){c.dot(x,y+top,r,col);}
    void text(const string& s,float x,float y,float w,float h,float sz,int col,bool bold,int align=0){c.text(s,x,y+top,w,h,sz,col,bold,align);}
};
template<class C>void paint(C& canvas,UI& ui,const Schedule& s){
    Panel<C> c{canvas};
    ui.hits.clear();ui.laterDays.clear();Live l=locate(s,ui.now);Agenda a(s,ui,l);
    const int ht=ui.mini?SMALL:H;
    int bg=ui.light?0xF6FAF7:0x0D1913,fg=ui.light?0x10261B:0xEFF9F4,dim=ui.light?0x486655:0xABC6B7;
    int raised=ui.light?0xE6F2EB:0x1C3227,edge=ui.light?0xCFDFD5:0x284435,accent=ui.light?0x047857:0x86E6BD;
    int dark=0x0D3024,sub=0x265846;
    auto hit=[&](int id,int x,int y,int w,int h,string hint){ui.hits.push_back({id,x,y+c.top,w,h,hint});return ui.hover==id||ui.focus==id;};
    auto button=[&](int id,int x,string hint,bool on=false){
        bool hot=hit(id,x-14,9,28,30,hint);
        if(hot||on)c.box(x-13,10,26,28,8,hot?(id==QUIT?0xC2354A:mix(raised,dim,20)):raised);
        return hot?(id==QUIT?0xFFFFFF:fg):(on?accent:dim);
    };
    c.clear(edge);c.box(1,1,W-2,ht-2,18,bg);
    // The two offset bars form the hands of a clock in the app mark.
    c.box(16,12,24,24,8,0x8CE4BC);c.line(23,28,23,22,dark,3.4f);c.line(28,28,28,19,dark,3.4f);c.line(33,28,33,24,dark,3.4f);
    c.text("Timetable 2.2",46,9,96,30,14,fg,true);
    c.text(hh(ui.now.minute),143,10,53,30,14,dim,true);
    int z=button(PIN,214,ui.pin?"Unpin from top (P)":"Keep on top (P)",ui.pin);
    c.line(209,17,219,17,z,1.5);c.line(211,17,211,22,z,1.4);c.line(217,17,217,22,z,1.4);
    c.line(211,22,208,25,z,1.5);c.line(217,22,220,25,z,1.5);c.line(208,25,220,25,z,1.5);c.line(214,25,214,31,z,1.5);
    z=button(SMALLER,245,ui.mini?"Show full timetable (C)":"Compact mode (C)");
    int d=ui.mini?1:-1;
    c.line(239,24-2*d,245,24+3*d,z,1.8);c.line(245,24+3*d,251,24-2*d,z,1.8);
    z=button(MENU,276,"Options and backups");for(int j=-5;j<=5;j+=5)c.dot(276+j,24,1.45f,z);
    z=button(MINIMIZE,307,"Minimize");c.line(302,25,312,25,z,1.6);
    z=button(QUIT,338,"Close");c.line(333,19,343,29,z,1.6);c.line(333,29,343,19,z,1.6);
    c.box(14,47,247,35,11,raised);
    const char* labels[]={"Auto","Lessons","Exams"};
    const char* hints[]={"Use your exam calendar automatically (1)","Show the regular lesson schedule (2)","Show exams only (3)"};
    for(int i=0;i<3;i++){
        int x=17+81*i;
        bool on=(ui.school?int(ui.view):1)==i;
        bool hover=hit(MODE_AUTO+i,x,49,79,31,hints[i]);
        int ink=i==2?(ui.light?0xAC4318:0xFFBE9E):accent;
        if(on||hover)c.box(x,50,79,29,8,on?ink:mix(raised,dim,16));
        c.text(labels[i],x,50,79,29,13,on?(ui.light?0xffffff:0x0D241B):hover?fg:dim,true,1);
    }
    bool pHot=hit(PLANNER,267,47,83,35,"Return to the full Timetable app (Ctrl+Enter)");
    if(pHot)c.box(268,47,82,35,10,raised);
    c.text("Full app",273,49,58,31,13,accent,true);
    c.line(332,68,340,60,accent,1.6f);c.line(333,60,340,60,accent,1.6f);c.line(340,60,340,67,accent,1.6f);
    c.top=44;
    bool now=l.current>=0;
    int hero=now?l.current:l.next;
    bool exam=hero>=0&&s[hero].exam;
    int base=monday(dayNumber(ui.calendar)),dateNum=base+a.target;
    bool examView=ui.school&&ui.school->examOnly(dateNum,ui.daysOnly,ui.view);
    string holiday=ui.school?ui.school->holiday(dateNum):"";
    bool noLink=ui.school&&ui.offline&&s.empty();
    bool hot=hit(GO_LIVE,14,48,336,133,"Follow the live timetable");
    int sky=hot?0xCCF9E2:0xBFF4D9,blue=hot?0x9CEACE:0x73D6B3;
    const bool examCard=exam||(hero<0&&ui.view==View::Exams);
    if(examCard){sky=hot?0xFFF2D5:0xFFE8C8;blue=hot?0xFFCCAE:0xFFBE9E;dark=0x3B221F;sub=0x724138;}
    c.gradient(14,48,336,133,17,sky,blue);
    for(int j=0;j<6;j++)c.curve(173+j*11,49,220+j*11,78,180+j*11,115,348,128+j*3,examCard?0xFFDBC0:0xB2EDD4,0.9f);
    if(hero>=0){
        const Lesson& h=s[hero];
        string tag=now?"IN CLASS":(l.days==0?"UP NEXT":(l.days==1?"TOMORROW":upper(weekdays[h.day])));
        if(l.days>=7&&!now)tag=upper(shortDate(shifted(ui.calendar,l.days)));
        if(exam)tag=now?"EXAM IN PROGRESS":"EXAM  /  "+tag;
        if(ui.offline)tag="SAVED VIEW  /  OFFLINE";
        c.dot(35,70,4,exam?0xBE552E:0x047857);c.text(tag,44,59,175,22,11,sub,true);
        string title=subject(h.name);
        c.text(title,29,81,207,35,title.size()>15?19:(title.size()>11?22:25),dark,true);
        string when=times(h);if(!h.room.empty())when+="  ·  "+h.room;
        c.text(when,30,113,201,21,13,sub,false);
        int left=now?h.end-ui.now.minute:l.until;
        int full=now?h.end-h.start:((left<=60)?60:(left<=1440?1440:10080));
        float p=now?float(full-left)/full:float(left)/full;
        c.arc(290,95,34,0,360,exam?0xFFE6D5:0xCBF4E1,5);
        c.arc(290,95,34,-90,std::clamp(p*360,1.f,360.f),exam?0xB64D29:0x056B4C,5);
        string value=left>=1440?to_string(left/1440)+"d "+to_string(left%1440/60)+"h":
                     (left>=60?to_string(left/60)+"h "+to_string(left%60)+"m":to_string(left));
        if(left>=14400)value=to_string(left/1440)+"d";
        else if(left>=1440&&left%1440/60==0)value=to_string(left/1440)+"d";
        else if(left>=60&&left<1440&&left%60==0)value=to_string(left/60)+"h";
        string unit=left>=60?(now?"LEFT":"TO GO"):(now?"MIN LEFT":"MIN TO GO");
        c.text(value,257,73,66,28,left<60?22:(value.size()>5?13:15),dark,true,1);
        c.text(unit,258,99,64,16,9,sub,true,1);
        c.line(32,142,332,142,exam?0xE8AC8B:0x85CBAC,1);
        if(now&&l.next>=0){
            const auto& after=s[l.next];
            c.text("Next",30,146,40,28,12,sub,true);
            c.text(subject(after.name),69,146,l.days?164:207,28,13,dark,true);
            c.text((l.days?shortDay(after.day)+" ":"")+hh(after.start),235,146,99,28,13,dark,true,2);
        }else if(exam){
            string note=h.setName;if(!h.paper.empty())note=h.paper+"  ·  "+note;
            if(h.clash)note="Time clash  ·  "+note;
            c.text(note,30,146,300,28,13,sub,true);
        }else if(!now){
            auto it=std::find_if(s.begin()+l.next+1,s.end(),[&](const Lesson& nxt){return nxt.day==h.day&&nxt.when==h.when;});
            if(it!=s.end()){
                c.text("Then",30,146,40,28,12,sub,true);c.text(subject(it->name),69,146,204,28,13,dark,true);
                c.text(hh(it->start),265,146,69,28,13,dark,true,2);
            }else c.text("Last lesson of the day",30,146,297,28,13,sub,true);
        }else c.text("No later events scheduled",30,146,297,28,13,sub,true);
    }else if(ui.school&&ui.view==View::Exams&&!noLink){
        bool any=!ui.school->exams.empty();
        c.text("EXAMS",30,62,290,20,11,sub,true);
        c.text(any?"No upcoming exams":"No dated exams",29,83,307,37,23,dark,true);
        c.text(any?"Your earlier exam dates are still saved.":"Add dates in the full planner.",30,122,307,32,13,sub,false);
    }else{
        c.text(noLink?"Link unavailable":"No classes scheduled",29,64,304,43,23,dark,true);
        c.text(noLink?"Press Ctrl+O to select your file.":(ui.school?"Select Full app to add a class.":"Choose a weekday and add a lesson."),30,107,303,42,14,sub,false);
    }
    if(ui.mini)return;
    int weekStart=ui.liveOffset(l)-a.day;
    if(ui.day>=0)weekStart=ui.week*7-ui.now.day;
    auto date=shifted(ui.calendar,weekStart+a.day);
    string headline=string(weekdays[a.day])+", "+shortDate(date);
    c.text(headline,16,193,189,32,16,fg,true);
    hot=hit(HOME,207,194,61,30,"Follow the live timetable (T)");
    if(hot)c.box(207,194,61,30,9,raised);
    c.text("Live",215,194,49,30,13,accent,true,1);
    if(ui.day<0)c.dot(218,209,3,ui.light?0x098465:0x79E1BF);
    if(ui.school){
        for(int i=0;i<=1;i++){
            int x=292+39*i,sign=i?1:-1;
            hot=hit(i?FOLLOW_WEEK:PRIOR_WEEK,x-17,194,34,30,i?"Next week (Page Down)":"Previous week (Page Up)");
            c.box(x-17,194,34,30,9,hot?mix(raised,dim,22):raised);
            c.line(x-sign*2,204,x+sign*3,209,accent,1.7);c.line(x+sign*3,209,x-sign*2,214,accent,1.7);
        }
    }else{
    hot=hit(ADD,273,194,77,30,"Add a weekly lesson (N)");c.box(273,194,77,30,9,hot?mix(raised,dim,22):raised);
    c.line(288,209,298,209,accent,1.6);c.line(293,204,293,214,accent,1.6);c.text("Add",304,194,41,30,13,accent,true);
    }
    for(int i=0;i<7;i++){
        int x=14+i*48;auto dd=shifted(ui.calendar,weekStart+i);bool picked=a.day==i;
        hot=hit(CHANGE_DAY+i,x,232,47,47,string(weekdays[i])+" timetable");
        if(picked||hot)c.box(x+1,232,45,47,11,picked?(ui.light?0xCFF1DF:0x1D4A37):raised);
        c.text(shortDay(i),x,234,47,17,11,picked?accent:dim,false,1);
        c.text(to_string(dd.tm_mday),x,250,47,24,15,picked?accent:fg,true,1);
        bool hasExam=ui.school&&ui.view!=View::Lessons&&ui.school->exams.count(base+ui.now.day+weekStart+i);
        if(hasExam)c.dot(x+23.5,275,2.35,ui.light?0xAE441D:0xFFB786);
        else if(weekStart+i==0)c.dot(x+23.5,275,1.8,accent);
    }
    c.line(17,289,347,289,edge,1);
    const int colors[]={0xA9BDFF,0xB59BFF,0x6ADAB7,0xFFBB81,0x77C6FB,0xFF9DAB,0x75D5E2,0xF3CE73,0xFF9DD1};
    const int topPixel=ui.smoothTop<0?a.first*43:std::min(ui.smoothTop,a.maxFirst*43);
    if(ui.smoothTop>=0)canvas.beginRows(296+c.top,43*ROWS);
    for(int i=0;i<ROWS+(topPixel%43!=0)&&i+topPixel/43<(int)a.rows.size();i++){
        int index=a.rows[i+topPixel/43],y=296+i*43-topPixel%43+ui.pull+(int)std::lround(i*std::abs(ui.pull)*.1);const auto& item=s[index];
        bool live=index==l.current&&weekStart+a.day==0,soon=index==l.next&&!now&&weekStart+a.day==l.days;auto type=iconFor(item.name);
        int col=ui.light?mix(colors[type],0x10281D,45):colors[type];if(item.exam)col=ui.light?0xAE441D:0xFFB786;
        if(item.tint>=0)col=ui.light?mix(item.tint,0x0E291A,25):mix(item.tint,0xFFFFFF,46);
        hot=ui.smoothTop<0&&hit(EDIT_ROW+i,14,y,336,42,subject(item.name)+(item.room.empty()?"":" · "+item.room)+(ui.school?" | View details":" | Click to edit"));
        if(hot||live||soon)c.box(14,y,336,41,10,hot?mix(raised,dim,11):raised);
        c.box(21,y+5,31,31,9,mix(bg,col,16));glyph(c,type,36.5f,y+20.5f,col);
        string name=subject(item.name);
        string meta=item.exam?(item.paper.empty()?"Exam":item.paper):"";
        if(!item.room.empty())meta+=(meta.empty()?"":" · ")+item.room;
        if(item.clash)meta="Time clash  "+meta;
        c.text(name,60,y+1,161,meta.empty()?39:21,name.size()>16?13:14,fg,true);
        if(!meta.empty())c.text(meta,60,y+21,162,17,11,item.clash?col:dim,false);
        if(live||soon)c.dot(230,y+20,3,live?(ui.light?0x0B7958:0x70E8BE):accent);
        c.text(times(item),237,y,105,41,12,(live||soon)?fg:dim,live||soon,2);
    }
    if(ui.smoothTop>=0)canvas.endRows();
    if(a.rows.empty()){
        glyph(c,BOOK,182,359,accent);
        c.text(examView?"No exams today":(!holiday.empty()?holiday:"No lessons"),14,377,336,30,17,fg,true,1);
        c.text(ui.school?(examView?(ui.view==View::Exams?"Select Lessons to see your classes.":"Exam week  ·  No regular lessons"):"Nothing scheduled for this date."):"Use + Add to schedule a class.",14,406,336,26,13,dim,false,1);
    }
    if(ui.school&&examView&&!a.rows.empty()&&a.rows.size()<4){
        int top=299+int(a.rows.size())*43,limit=(514-top-28)/38;
        auto it=ui.school->exams.upper_bound(dateNum);
        if(limit>0&&it!=ui.school->exams.end()){
            c.line(20,top+3,343,top+3,edge,1);
            c.text("Upcoming exam dates",20,top+6,300,22,12,dim,true);
            for(int j=0;j<limit&&it!=ui.school->exams.end();++j,++it){
                const auto& exams=it->second;
                auto due=std::min_element(exams.begin(),exams.end(),[](const Lesson& a,const Lesson& b){return a.start<b.start;});
                if(due==exams.end())continue;
                int y=top+30+j*38;
                auto actual=shifted(ui.calendar,it->first-dayNumber(ui.calendar));
                ui.laterDays.push_back(it->first);
                hot=hit(LATER_EXAM+j,15,y,332,36,"Show exams on "+shortDate(actual));
                if(hot)c.box(15,y,332,36,8,raised);
                c.text(shortDate(actual),20,y,65,35,12,ui.light?0xA44416:0xFFBC91,true);
                c.text(subject(due->name),92,y,156,35,13,fg,true);
                c.text(exams.size()>1?to_string(exams.size())+" exams":hh(due->start),248,y,91,35,12,dim,false,2);
            }
        }
    }
    c.line(17,516,347,516,edge,1);
    int n=(int)a.rows.size();
    string counter=n>ROWS?to_string(a.first+1)+"–"+to_string(a.first+ROWS)+" of "+to_string(n):to_string(n);
    if(!ui.school){
        hot=hit(IMPORT,155,518,124,30,"Link a Timetable backup or portable HTML file (Ctrl+O)");
        c.text("Link timetable",155,518,124,29,12,hot?fg:accent,true,1);
    }
    if(ui.school){
        string badge=ui.offline?"Link unavailable":(examView?(ui.daysOnly?"Exam day":"Exam week"):(ui.school->alternate?(ui.school->weekType(dateNum)?"Week B":"Week A"):(ui.builtIn?"Template":"Linked")));
        if(!ui.offline&&ui.view==View::Exams)badge="Exams";
        if(!ui.offline&&ui.view==View::Lessons&&!ui.school->alternate)badge="Lessons";
        if(!ui.offline&&ui.view==View::Auto&&!examView&&ui.personal&&!ui.school->alternate)badge="My planner";
        if(!ui.offline&&!ui.school->periodNotices.empty())badge="Check times";
        c.text(badge+"  ·  "+counter,16,518,175,29,12,ui.offline||examView||!ui.school->periodNotices.empty()?(ui.light?0xA44416:0xFFBC91):dim,true);
        if(hit(LINK_INFO,14,518,160,30,"Timetable link details"))c.line(18,544,103,544,accent,1);
        bool last=!ui.school->exams.empty()&&ui.school->nextExam(dayNumber(ui.calendar),ui.now.minute)==BADDATE;
        hot=hit(NEXT_EXAM,182,518,94,30,last?"Show the last exam date (E)":"Jump to next exam (E)");
        c.text(last?"Last exam":"Next exam",182,518,94,29,12,hot?fg:accent,true,1);
    }else c.text(counter+(n==1?" lesson":" lessons"),16,518,138,29,12,dim,false);
    if(n>ROWS){
        for(int i=0;i<2;i++){
            int x=298+i*35,q=i?1:-1;bool on=i?a.first<a.maxFirst:a.first>0;
            hot=on&&hit(i?LATER:EARLIER,x-16,519,32,28,i?"Later lessons":"Earlier lessons");
            if(hot)c.box(x-14,520,28,26,7,raised);
            int color=on?accent:mix(bg,dim,37);
            c.line(x-5,533-q*2,x,533+q*2,color,1.6);c.line(x,533+q*2,x+5,533-q*2,color,1.6);
        }
    }
}
