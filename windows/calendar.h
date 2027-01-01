#pragma once
#include "plan.h"
#include <set>
#include <map>
#include <cmath>
using std::map;
using std::set;
// Gregorian days since 1970-01-01. No conversions through UTC or daylight-saving offsets.
int calendarDay(int y,int m,int d){
    y-=m<=2;int yy=y%400;
    return y/400*146097+yy*365+yy/4-yy/100+(153*(m+(m>2?-3:9))+2)/5+d-1-719468;
}
constexpr int BADDATE=-999999;
int parseDay(const string& s){
    if(s.size()!=10||s[4]!='-'||s[7]!='-')return BADDATE;
    int parts[3]={};int id=0;
    for(int i=0;i<10;i++){
        if(i==4||i==7){id++;continue;}
        if(!numeric(s[i]))return BADDATE;
        parts[id]=parts[id]*10+s[i]-'0';
    }
    int y=parts[0],m=parts[1],d=parts[2];
    if(y<1900||y>2600||m<1||m>12||d<1||d>31)return BADDATE;
    int n=calendarDay(y,m,d);
    return n>=calendarDay(y+(m==12),m%12+1,1)?BADDATE:n;
}
int weekday(int n){return ((n+3)%7+7)%7;}
int monday(int n){return n-weekday(n);}
int dayNumber(std::tm t){return calendarDay(t.tm_year+1900,t.tm_mon+1,t.tm_mday);}
string nonempty(const Json& obj,const string& key,string backup){
    string s=trim(field(obj,key));return s.empty()?backup:s;
}
int scheduleTint(const string& hex){
    if(hex.size()!=7||hex[0]!='#')return -1;
    int value=0;
    for(int i=1;i<7;i++){
        char c=hex[i];
        int digit=(c>='0'&&c<='9')?c-'0':(c>='a'&&c<='f')?c-'a'+10:(c>='A'&&c<='F')?c-'A'+10:-1;
        if(digit<0)return -1;
        value=value*16+digit;
    }
    return value;
}
enum class View { Auto, Lessons, Exams };
View readView(const string& v){
    if(v=="regular")return View::Lessons;
    if(v=="exam")return View::Exams;
    return View::Auto;
}
string viewName(View v){return v==View::Lessons?"regular":v==View::Exams?"exam":"auto";}
bool fullProfile(const Json& p){
    return get(p,"prefs").is_object()&&get(p,"templateA").is_object()&&get(p,"examState").is_object()&&
           get(p,"categories").is_array()&&get(p,"appMode").is_string()&&get(p,"version").is_number();
}
string details(const Json& data,const Json& subjects,const string& subjectName){
    string key=trim(subjectName);for(char& c:key)if(c>='A'&&c<='Z')c+='a'-'A';
    const auto& info=get(subjects,key);
    string t;
    auto line=[&](string label,const string& value){if(!value.empty()&&t.size()<2800)t+="\n"+label+value;};
    line("Teacher   ",field(info,"teacher"));
    if(field(data,"room").empty())line("Usual room   ",field(info,"room"));
    line("Notes   ",field(data,"notes"));
    line("Subject notes   ",field(info,"notes"));
    if(get(data,"checklist").is_array())for(const auto& x:get(data,"checklist"))
        line(flagValue(x,"done")?"[x]  ":"[ ]  ",field(x,"text"));
    if(t.size()>1850){
        size_t at=1850;while(at>0&&((unsigned char)t[at]&192)==128)--at;
        t=t.substr(0,at)+"\nOpen the full planner for more.";
    }
    return t;
}
struct Slot {Lesson item;int cell=0,defStart=0,defEnd=0;string base;};
struct WeekPeriod {int start,end;};
struct School{
    int examFirst=BADDATE,examLast=BADDATE;
    vector<Slot> tables[2][7];
    bool alternate=false,hasB=false;
    int anchor=BADDATE,examCount=0,undated=0,conflicts=0;
    vector<string> periodNotices;
    map<int,bool> switches;
    map<int,Schedule> exams;
    set<int> examMondays;
    map<int,Json> overrides;
    Json subjects;
    struct Holiday {int start,end;string name;Json study;};
    vector<Holiday> holidays;

    int weekType(int date)const{
        if(!alternate||!hasB)return 0;
        auto it=switches.find(monday(date));if(it!=switches.end())return it->second;
        if(anchor==BADDATE)return 0;
        int diff=(int)std::floor((monday(date)-anchor)/7.0+0.5);
        return (diff%2+2)%2;
    }
    bool examOnly(int date,bool daysOnly,View v=View::Auto)const{
        if(v!=View::Auto)return v==View::Exams;
        return (examFirst!=BADDATE&&date>=examFirst&&date<=examLast)||(daysOnly&&exams.count(date)>0);
    }
    string holiday(int date)const{
        for(auto&h:holidays)if(date>=h.start&&date<=h.end)return h.name;
        return "";
    }
    Schedule events(int date,int base,bool daysOnly,View view=View::Auto)const{
        Schedule events;
        auto it=exams.find(date);
        if(view!=View::Lessons&&it!=exams.end())events=it->second;
        if(!examOnly(date,daysOnly,view)&&holiday(date).empty()){
            auto ov=overrides.find(date);
            for(const auto& slot:tables[weekType(date)][weekday(date)]){
                auto item=slot.item;
                if(ov!=overrides.end()){
                    auto& info=get(ov->second,to_string(slot.cell));if(flagValue(info,"cancelled"))continue;
                    auto& v=get(info,"data");
                    if(v.is_object()){
                        item.name=trim(field(v,"customName",item.name));
                        item.room=trim(field(v,"room",item.room));
                        item.details=details(v,subjects,item.name);
                        if(get(v,"customColor").is_string())item.tint=scheduleTint(field(v,"customColor"));
                        if(get(v,"customStart").is_string())item.start=clockMinutes(nonempty(v,"customStart",hh(slot.defStart)));
                        if(get(v,"customEnd").is_string())item.end=clockMinutes(nonempty(v,"customEnd",hh(slot.defEnd)));
                    }
                }
                if(item.name.empty())continue;
                if(item.start<0||item.end<=item.start||item.end>=1440)continue;
                events.push_back(item);
            }
        }
        if(view!=View::Exams)for(const auto& h:holidays)if(h.start<=date&&date<=h.end){
            if(h.study.is_array())for(auto& slot:h.study){
                if(integer(slot,"day")!=weekday(date)+1)continue;
                int a=clockMinutes(field(slot,"start")),b=clockMinutes(field(slot,"end"));
                auto name=trim(field(slot,"subject"));
                if(a<0||b<=a||b>=1440||name.empty())continue;
                Lesson item{weekday(date),a,b,name,field(slot,"room")};
                item.paper="Self-study";item.details="Self-study · "+h.name;item.tint=0x0D9471;
                events.push_back(item);
            }
            break;
        }
        for(auto& l:events)l.when=date-base;
        std::stable_sort(events.begin(),events.end(),[](const Lesson& a,const Lesson& b){return a.start<b.start;});
        // A long class can overlap several shorter classes in succession.
        for(size_t i=1,last=0;i<events.size();++i){
            if(events[last].end>events[i].start)events[last].clash=events[i].clash=true;
            if(events[i].end>events[last].end)last=i;
        }
        return events;
    }
    int nextExam(int today,int minute)const{
        for(auto it=exams.lower_bound(today);it!=exams.end();it++)
            for(auto&e:it->second)if(it->first>today||e.end>minute)return it->first;
        return BADDATE;
    }
    Schedule window(int today,int shownWeek,bool daysOnly,View view=View::Auto)const{
        // Materialize the week being browsed as well as live and future entries.
        int base=monday(today);set<int> weeks{base,base+7,base+14,base+shownWeek*7};
        if(view==View::Exams){
            auto next=exams.upper_bound(today);
            if(next!=exams.end())weeks.insert(monday(next->first));
            if(!exams.empty())weeks.insert(monday(exams.rbegin()->first));
        }else{
            bool found=false;
            for(int d=today+1;d<=today+730;d++){
                if(!events(d,base,daysOnly,view).empty()){weeks.insert(monday(d));found=true;break;}
            }
            if(!found&&view==View::Auto){
                auto later=exams.upper_bound(today);
                if(later!=exams.end())weeks.insert(monday(later->first));
            }
        }
        Schedule s;
        for(int m:weeks)for(int i=0;i<7;i++){
            auto slots=events(m+i,base,daysOnly,view);
            s.insert(s.end(),slots.begin(),slots.end());
        }
        return s;
    }
};
string parsePlanner(const Json& raw,School& result){
    School c;
    const auto& tools=get(get(raw,"prefs"),"tt2");
    c.examFirst=parseDay(field(tools,"from"));c.examLast=parseDay(field(tools,"until"));
    c.subjects=get(raw,"subjectInfo");
    auto& periods=get(raw,"periods");
    if(!periods.is_array()||periods.empty()||periods.size()>100)return "Choose a Timetable backup (.json) or an exported portable timetable (.html).";
    vector<WeekPeriod> periodsByIndex;
    for(size_t i=0;i<periods.size();++i){
        int a,b;string failure=periodBounds(raw,i,a,b,&c.periodNotices);
        if(!failure.empty())return failure;
        periodsByIndex.push_back({a,b});
    }
    map<string,int> categoryColors;
    if(get(raw,"categories").is_array() && get(get(raw,"prefs"),"autoColors")==false)
        for(const auto& cat:get(raw,"categories"))
            categoryColors[field(cat,"id")]=scheduleTint(field(cat,"color"));
    auto& ab=get(raw,"abState");c.alternate=flagValue(ab,"enabled");c.anchor=parseDay(field(ab,"start"));
    if(get(ab,"types").is_object())for(auto& kv:get(ab,"types").items()){
        int date=parseDay(kv.key());if(date!=BADDATE)c.switches[date]=kv.value()=="B";
    }
    for(int k=0;k<2;k++){
        const auto& table=get(raw,k?"templateB":"templateA");
        if(k&&!table.is_object())continue;
        if(k)c.hasB=true;
        const auto& root=table.is_object()?table:raw;
        auto& rows=get(root,"scheduleLayout");auto& meta=get(root,"cellData");
        if(!rows.is_array()||rows.empty()||rows.size()>7)return "The regular timetable has invalid weekday data.";
        int ri=-1;
        for(auto& row:rows){
            ++ri;int day=integer(row,"weekdayIndex")-1;
            if(day==5&&!flagValue(raw,"showSaturday"))continue;
            auto& cells=get(row,"cells");
            if(day<0||day>6||!cells.is_array()||cells.size()>periods.size())return "A weekday has an invalid layout.";
            int ci=0,offset=0;
            for(auto& cell:cells){
                auto& data=get(meta,to_string(ri)+"-"+to_string(ci));
                int span=integer(cell,"span",1);
                if(span<1||offset+span>(int)periods.size()||!cell.is_object())return "A lesson extends beyond its day.";
                int a=periodsByIndex[offset].start,b=periodsByIndex[offset+span-1].end;offset+=span;
                Lesson item{day,clockMinutes(nonempty(data,"customStart",hh(a))),clockMinutes(nonempty(data,"customEnd",hh(b))),
                    trim(field(data,"customName",field(cell,"name"))),trim(field(data,"room"))};
                if(item.start<0||item.end<=item.start||item.name.size()>1200||item.room.size()>1200)
                    return string("Check ")+(k?"Week B":"Week A")+", "+weekdays[day]+", Period "+to_string(offset-span+1)+". The lesson needs valid times and a short name and room.";
                item.details=details(data,c.subjects,item.name);
                item.tint=scheduleTint(field(data,"customColor"));
                auto& ids=get(data,"categoryIds");
                if(item.tint<0&&ids.is_array()&&!ids.empty()&&ids[0].is_string()){
                    auto it=categoryColors.find(ids[0].get<string>());if(it!=categoryColors.end())item.tint=it->second;
                }
                c.tables[k][day].push_back({item,ci++,a,b,field(cell,"name")});
            }
            if(offset!=(int)periods.size())return "Lesson and period counts do not match.";
        }
    }
    auto& ov=get(raw,"weekOverrides");if(ov.is_object())for(auto& kv:ov.items()){
        int d=parseDay(kv.key());if(d!=BADDATE&&get(kv.value(),"cells").is_object())c.overrides[d]=get(kv.value(),"cells");
    }
    auto& holidays=get(raw,"holidays");if(holidays.is_array())for(auto& h:holidays){
        int a=parseDay(field(h,"start")),b=parseDay(field(h,"end"));
        if(a!=BADDATE&&a<=b)c.holidays.push_back({a,b,nonempty(h,"name","Holiday"),get(h,"study")});
    }
    const auto& sets=get(get(raw,"examState"),"sets");
    if(!sets.is_null()&&(!sets.is_array()||sets.size()>150))return "The exam timetable has invalid sets.";
    if(sets.is_array())for(auto& s:sets){
        auto& rows=get(s,"rows");auto& cols=get(s,"cols");auto& entries=get(s,"cells");
        if(!rows.is_array()||!cols.is_array()||!entries.is_object()||rows.size()>2000||cols.size()>300||entries.size()>5000)return "The exam table is incomplete or too large.";
        if(entries.empty())continue;
        map<string,int> dates,positions;
        for(auto& r:rows)dates[field(r,"id")]=parseDay(field(r,"date"));
        for(int j=0;j<(int)cols.size();j++)positions[field(cols[j],"id")]=j;
        for(auto& kv:entries.items()){
            auto& v=kv.value();string label=trim(field(v,"subject"));if(label.empty())continue;
            auto bar=kv.key().find('|');
            if(bar==string::npos)return "One exam is missing its row or time column.";
            auto row=dates.find(kv.key().substr(0,bar)),col=positions.find(kv.key().substr(bar+1));
            if(row==dates.end()||col==positions.end())return "A saved exam has no matching date row or time column.";
            int date=row->second;if(date==BADDATE){c.undated++;continue;}
            int first=col->second,span=std::max(1,integer(v,"span",1)),last=std::min((int)cols.size()-1,first+span-1);
            int start=clockMinutes(nonempty(v,"start",field(cols[first],"start")));
            int end=clockMinutes(nonempty(v,"end",field(cols[last],"end")));
            if(start<0||end<=start)return "Check the start and end times for "+label+" in your Exams tab.";
            Lesson e{weekday(date),start,end,label,trim(field(v,"room")),BADDATE,true,trim(field(v,"type")),field(s,"name","Exams")};
            e.details=details(v,c.subjects,e.name);
            e.tint=scheduleTint(field(v,"color"));
            auto& items=c.exams[date];bool repeat=false;
            for(auto& x:items)if(x.name==e.name&&x.start==start&&x.end==end&&x.room==e.room&&x.paper==e.paper){repeat=true;break;}
            if(repeat)continue;
            for(auto& x:items)if(x.start<end&&start<x.end){x.clash=true;e.clash=true;}
            if(e.clash)++c.conflicts;
            if(++c.examCount>8000||e.name.size()>1200||e.room.size()>1200||e.paper.size()>1200||e.setName.size()>1200)return "Too many exams or an unusually long exam field.";
            items.push_back(e);c.examMondays.insert(monday(date));
        }
    }
    result=std::move(c);return "";
}
// Read only the inert JSON in a portable HTML export. Never execute JavaScript or HTML.
string sourceJSON(const string& bytes,Json& out){
    size_t first=bytes.find_first_not_of(" \r\n\t");
    if(first==string::npos)return "The timetable file is empty.";
    if(bytes[first]=='<'||bytes.find("<!DOCTYPE html>")<6){
        const string marker="<script id=\"embedded-timetable-state\">";
        auto start=bytes.find(marker);if(start==string::npos)return "This is the planner app. Its saved exam dates live in your browser.\n\nOpen your original Timetable v14 in that browser, choose Export > Backup Schedule (.json), then select the downloaded file here.";
        auto end=bytes.find("</script>",start+marker.size());if(end==string::npos)return "The portable timetable is incomplete.";
        string block=trim(bytes.substr(start+marker.size(),end-start-marker.size()));
        const string prefix="window.__EMBEDDED_TT_STATE__ = ";
        if(block.rfind(prefix,0)!=0)return "Unrecognized portable timetable data.";
        if(!block.empty()&&block.back()==';')block.pop_back();
        out=parseJSON(block.substr(prefix.size()));
    }else out=parseJSON(bytes);
    return out.is_object()?"":"This file does not contain a readable timetable.";
}
