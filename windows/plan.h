#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include <cstdio>
#include <ctime>
#include <nlohmann/json.hpp>
#include "defaults.h"

using std::string;
using std::vector;
using std::to_string;
using Json=nlohmann::json;

const char* const weekdays[]={"Monday","Tuesday","Wednesday","Thursday","Friday","Saturday","Sunday"};
const char* const months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};

struct Lesson {
    int day, start, end;
    string name,room;
    int when=-999999; // days since Monday of the current week, or a repeating local entry
    bool exam=false;
    string paper="",setName="";
    bool clash=false;
    int tint=-1;
    string details="";
};
using Schedule=vector<Lesson>;
struct Moment { int day, minute; }; // Monday is 0
struct Live { int current=-1,next=-1,days=0,until=0; };
Live locate(const Schedule& s,Moment t){
    Live l;
    int best=2147483647;
    for(int i=0;i<(int)s.size();i++){
        const auto& x=s[i];
        if(x.when!=-999999){
            int distance=x.when-t.day;
            if(!distance&&x.start<=t.minute&&t.minute<x.end&&l.current<0)l.current=i;
            int delta=distance*1440+x.start-t.minute;
            if(delta>0&&delta<best){l.next=i;l.days=distance;l.until=delta;best=delta;}
            continue;
        }
        if(x.day==t.day && x.start<=t.minute && t.minute<x.end) l.current=i;
        int days=(x.day-t.day+7)%7;
        int delta=days*1440+x.start-t.minute;
        if(delta<=0){days+=7;delta+=10080;}
        if(delta<best){l.next=i;l.days=days;l.until=delta;best=delta;}
    }
    return l;
}
string hh(int min){
    char v[24]; std::snprintf(v,sizeof v,"%02d:%02d",min/60,min%60);return v;
}
string times(const Lesson& l){return hh(l.start)+" – "+hh(l.end);}
string trim(const string&s){
    auto i=s.find_first_not_of(" \r\t\n");if(i==string::npos)return "";
    return s.substr(i,s.find_last_not_of(" \r\t\n")-i+1);
}
bool numeric(char c){return c>='0' && c<='9';}
int clockMinutes(const string& s){
    if(s.size()<4 || s.size()>5)return -1;
    int h=0;
    for(int i=0;i<(int)s.size()-3;i++){
        if(!numeric(s[i]))return -1;
        h=h*10+s[i]-'0';
    }
    auto end=s.size()-1;
    if(s[end-2]!=':' || !numeric(s[end-1])||!numeric(s[end]))return -1;
    int m=(s[end-1]-'0')*10+(s[end]-'0');
    return h>23 || m>=60 ? -1 : h*60+m;
}
string validate(Schedule& s){
    if(s.size()>700)return "Too many lessons.";
    std::sort(s.begin(),s.end(),[](const Lesson&a,const Lesson&b){return a.day==b.day?a.start<b.start:a.day<b.day;});
    const Lesson* prev=nullptr;
    for(const auto&l:s){
        if(l.day<0||l.day>6||trim(l.name).empty()||l.name.size()>1200||l.room.size()>1200)
            return "Please enter a subject and a valid weekday.";
        for(auto* str:{&l.name,&l.room})for(unsigned char ch:*str)if(ch<32)return "Use one line for each field.";
        if(l.start<0||l.end>1439||l.end<=l.start)return "Enter a valid start and a later end on the same day (HH:MM).";
        if(prev && prev->day==l.day && prev->end>l.start)
            return string(weekdays[l.day])+": "+prev->name+" and "+l.name+" overlap. Please adjust their times.";
        prev=&l;
    }
    return "";
}
const Json& get(const Json& obj,const string& key){
    static const Json empty;
    auto it=obj.find(key);return it==obj.end()?empty:*it;
}
string field(const Json& obj,const string& key,string fallback=""){
    auto& x=get(obj,key);return x.is_string()?x.get<string>():fallback;
}
int integer(const Json& j,const string& key,int fallback=-1){
    auto& x=get(j,key);
    return x.is_number_integer()&&x>=-500000&&x<=500000?x.get<int>():fallback;
}
bool flagValue(const Json& j,const string& key){auto&v=get(j,key);return v.is_boolean()&&v.get<bool>();}
Json parseJSON(const string& raw){
    // Reject very deep files before handing them to the JSON parser.
    bool quote=false,slash=false;int depth=0;
    if(raw.size()>16*1024*1024)return Json();
    for(char c:raw){
        if(quote){if(slash)slash=false;else if(c=='\\')slash=true;else if(c=='"')quote=false;}
        else if(c=='"')quote=true;
        else if(c=='{'||c=='['){if(++depth>60)return Json();}
        else if(c=='}'||c==']'){if(--depth<0)return Json();}
    }
    return Json::parse(raw,nullptr,false);
}
// The v14 planner renders reversed intervals with its 45-minute fallback.
// Use this only for the linked view and only with independent confirmation
// from matching exam columns. Never change the selected file.
bool matchingPeriod(const Json& raw,size_t index,int start,int end){
    auto& sets=get(get(raw,"examState"),"sets");
    if(!sets.is_array()||sets.size()>150)return false;
    bool matched=false;
    for(auto& s:sets){
        auto& cols=get(s,"cols");
        if(!cols.is_array()||index>=cols.size())continue;
        auto& col=cols[index];
        if(clockMinutes(trim(field(col,"start")))!=start)continue;
        if(clockMinutes(trim(field(col,"end")))!=end)return false;
        matched=true;
    }
    return matched;
}
string periodBounds(const Json& raw,size_t index,int& start,int& end,vector<string>* notices){
    auto& p=get(raw,"periods")[index];
    const string text=trim(field(p,"time"));
    string label="Period "+to_string(index+1);
    if(!text.empty()&&text.size()<=55)label+=" ("+text+")";
    vector<int> times;
    for(size_t i=0;i<text.size();){
        if(!numeric(text[i])){++i;continue;}
        const auto at=i;
        while(i<text.size()&&numeric(text[i]))++i;
        if(i+2<text.size()&&text[i]==':'){
            i+=3;
            times.push_back(clockMinutes(text.substr(at,i-at)));
            if(times.size()>2)break;
        }
    }
    if(times.empty()||times.size()>2||times.front()<0||times.back()<0)
        return label+" needs a valid time. Enter a start such as 08:30 or a range such as 08:30-09:15 in the planner, then export again.";
    start=times[0];end=times.size()==2?times[1]:start+45;
    if(end<=start){
        if(notices&&start+45<=1439&&matchingPeriod(raw,index,start,start+45)){
            end=start+45;
            notices->push_back(label+" ends too early. The widget uses "+hh(start)+"-"+hh(end)+", matching the exam columns.");
        }else return label+" must end after "+hh(start)+". Correct Period "+to_string(index+1)+" in the planner and export a new backup.";
    }
    if(end>1439)return label+" needs an explicit end time on the same day.";
    return "";
}
bool isLocalWeek(const Json& v){
    return (integer(v,"timetable")==1||integer(v,"daybell")==1)&&get(v,"lessons").is_array();
}
Json encoded(const Schedule& s){
    Json arr=Json::array();
    for(auto&l:s)arr.push_back({{"day",l.day},{"start",l.start},{"end",l.end},{"name",l.name},{"room",l.room}});
    return {{"timetable",1},{"lessons",arr}};
}
string decode(const Json& raw,Schedule& out){
    Schedule s;
    if(isLocalWeek(raw)){
        if(get(raw,"lessons").size()>700)return "Too many lessons.";
        for(const auto& l:get(raw,"lessons"))s.push_back({integer(l,"day"),integer(l,"start"),integer(l,"end"),field(l,"name"),field(l,"room")});
    }else{
        const auto& temp=get(raw,"templateA").is_object()?get(raw,"templateA"):raw;
        auto& rows=get(temp,"scheduleLayout");auto& periods=get(raw,"periods");auto& metadata=get(temp,"cellData");
        if(!periods.is_array()||periods.empty()||periods.size()>100||!rows.is_array()||rows.empty()||rows.size()>7)
            return "Choose a timetable JSON backup or a local weekly schedule.";
        vector<int> starts,ends;
        for(size_t i=0;i<periods.size();++i){
            int a,b;string failure=periodBounds(raw,i,a,b,nullptr);
            if(!failure.empty())return failure;
            starts.push_back(a);ends.push_back(b);
        }
        int di=-1;
        for(auto& row:rows){
            ++di;int day=integer(row,"weekdayIndex")-1;
            if(day==5&&!flagValue(raw,"showSaturday"))continue;
            auto& cells=get(row,"cells");
            if(day<0||day>6||!cells.is_array()||cells.size()>periods.size())return "A day has invalid lesson data.";
            int ci=0,offset=0;
            for(auto& cell:cells){
                const auto& saved=get(metadata,to_string(di)+"-"+to_string(ci++));
                int span=integer(cell,"span",1);
                if(span<1||offset+span>(int)periods.size()||!cell.is_object())return "A lesson exceeds the available periods.";
                int a=starts[offset],b=ends[offset+span-1];offset+=span;
                string name=trim(field(saved,"customName",field(cell,"name")));
                if(name.empty())continue;
                if(!field(saved,"customStart").empty())a=clockMinutes(field(saved,"customStart"));
                if(!field(saved,"customEnd").empty())b=clockMinutes(field(saved,"customEnd"));
                s.push_back({day,a,b,name,trim(field(saved,"room"))});
            }
            if(offset!=(int)periods.size())return "Period and lesson counts do not match.";
        }
        if(s.empty())return "This backup contains no weekly lessons.";
    }
    auto error=validate(s);if(error.empty())out=std::move(s);return error;
}
Schedule defaultWeek(){Schedule s;decode(parseJSON(starter),s);return s;}
