#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objidl.h>
#include "desktop.h"
#include "painter.h"

const wchar_t CLASSNAME[]=L"Timetable.Release1.Widget";
HINSTANCE instance;
HWND window=nullptr,tips=nullptr;
HICON appIcon;
UI ui;
desktop::Server service;
desktop::Session session;
string htmlTemplate;
Json profile;
bool startPersonal=false;
void updateTime(bool force);
void closePlanner();
Schedule plan,previous,localPlan;
School book;
wstring sourcePath;
string problem;
bool haveBook=false,startLocal=false;
WIN32_FILE_ATTRIBUTE_DATA lastStamp{};
void place(bool initial=false);
bool haveUndo=false,modal=false,marked=false;
float scale=1;
int zoomPct=100,lastAlpha=-1;
string lastLayout,lastReminder;
void tray(bool on);
void widgetPrefs(){
    if(!window||!ui.school)return;
    const auto& prefs2=get(get(profile,"prefs"),"tt2");
    int alpha=std::clamp(integer(prefs2,"alpha",0),0,100);
    if(lastAlpha!=alpha){
        lastAlpha=alpha;
        SetWindowLongPtrW(window,GWL_EXSTYLE,GetWindowLongPtrW(window,GWL_EXSTYLE)|WS_EX_LAYERED);
        SetLayeredWindowAttributes(window,0,(BYTE)((100-alpha)*255/100),LWA_ALPHA);
    }
    string mode=field(prefs2,"layout","auto");
    if(mode!=lastLayout){
        lastLayout=mode;
        if(mode=="full"||mode=="mini"){ui.mini=mode=="mini";place();}
    }
    if(get(prefs2,"lead").is_number_integer()){
        string key=to_string(integer(prefs2,"lead",5))+"/"+to_string(integer(prefs2,"examLead",30))+"/"+field(prefs2,"hour")+(flagValue(prefs2,"morning")?"m":"");
        if(key!=lastReminder){lastReminder=key;ui.ping=integer(prefs2,"lead",5)>0||integer(prefs2,"examLead",30)>0||flagValue(prefs2,"morning");}
    }
}
int posX=-100000,posY=-100000;
wstring folder;
const wchar_t* SCHEDULE=L"\\schedule.json";
const wchar_t* PREFS=L"\\window.json";
UINT restartMessage=0;
const UINT TRAY=WM_APP+77;
string alerted;
draw::Surface surface;
std::unique_ptr<draw::Fonts> textCache;


int px(float n){return int(n*scale+0.5f);}
void redraw(){InvalidateRect(window,nullptr,FALSE);}
void showError(const string& text,HWND owner=nullptr){
    MessageBoxW(owner?owner:window,wide(text).c_str(),L"Timetable",MB_OK|MB_ICONWARNING);
}
bool ask(const string& text,HWND owner=nullptr){
    return MessageBoxW(owner?owner:window,wide(text).c_str(),L"Timetable",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
}
bool readFile(const wstring& path,string& data){
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER count={};bool ok=GetFileSizeEx(h,&count)&&count.QuadPart>0&&count.QuadPart<=16*1024*1024;
    if(ok){DWORD n=0;data.resize((size_t)count.QuadPart);ok=ReadFile(h,data.data(),(DWORD)data.size(),&n,nullptr)&&n==data.size();}
    CloseHandle(h);return ok;
}
bool saveFile(const wstring& path,const Json& current){
    string raw=desktop::jsonText(current);
    if(raw.size()>desktop::limit)return false;
    wstring tmp=path+L".timetable-"+std::to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD sent=0;bool ok=WriteFile(h,raw.data(),(DWORD)raw.size(),&sent,nullptr)&&sent==raw.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    if(ok)ok=MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if(!ok)DeleteFileW(tmp.c_str());
    return ok;
}
#include "pair.h"
void settings(){
    if(!window||folder.empty())return;
    RECT r{};if(!IsIconic(window)&&GetWindowRect(window,&r)){posX=r.left;posY=r.top;}
    saveFile(folder+PREFS,Json{{"widgetZoom",zoomPct},{"x",posX},{"y",posY},{"small",ui.mini},{"light",ui.light},{"alwaysOnTop",ui.pin},{"reminders",ui.ping},{"timetable",utf(sourcePath.c_str())},{"datesOnly",ui.daysOnly},{"view",viewName(ui.view)},{"scheduleMode",!ui.school?"local":(ui.personal?"personal":(sourcePath.empty()?"builtIn":"linked"))}});
}
void load(){
    plan=defaultWeek();
    ui.light=field(get(parseJSON(starter),"prefs"),"mode")=="light";
    wchar_t path[MAX_PATH]={};
    if(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,path)!=S_OK)return;
    folder=wstring(path)+L"\\TimetableRelease";
    if(!CreateDirectoryW(folder.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS){folder.clear();return;}
    string raw;
    if(readFile(folder+PREFS,raw)){
        Json cfg=parseJSON(raw);zoomPct=std::clamp(integer(cfg,"widgetZoom",100),60,190);posX=integer(cfg,"x",-100000);posY=integer(cfg,"y",-100000);
        ui.daysOnly=flagValue(cfg,"datesOnly");sourcePath=wide(field(cfg,"timetable"));ui.mini=flagValue(cfg,"small");ui.ping=flagValue(cfg,"reminders");
        ui.view=readView(field(cfg,"view"));
        startPersonal=field(cfg,"scheduleMode")=="personal"&&sourcePath.empty();
        startLocal=field(cfg,"scheduleMode")=="local"&&sourcePath.empty();
        if(get(cfg,"scheduleMode").is_string())ui.light=flagValue(cfg,"light");
        ui.pin=!get(cfg,"alwaysOnTop").is_boolean()||flagValue(cfg,"alwaysOnTop");
    }
    if(GetFileAttributesW((folder+SCHEDULE).c_str())!=INVALID_FILE_ATTRIBUTES){
        if(!readFile(folder+SCHEDULE,raw)||!decode(parseJSON(raw),plan).empty()){
            showError("The saved schedule could not be read. Timetable will show the original timetable. Save a copy of the existing schedule.json before making edits.");
        }
    }
}
bool applyPlan(Schedule s,HWND owner=nullptr){
    string problem=validate(s);
    if(!problem.empty()){showError(problem,owner);return false;}
    if(folder.empty()||!saveFile(folder+SCHEDULE,encoded(s))){
        showError("Your schedule could not be saved. Check free space and access to your local app data folder. No changes were applied.",owner);return false;
    }
    previous=plan;haveUndo=true;plan=std::move(s);ui.hover=ui.focus=0;redraw();return true;
}
void follow(){ui.day=-1;ui.week=0;ui.offset=0;ui.focus=0;redraw();}
void browse(int day,int offset=0){
    if(ui.day<0){Live l=locate(plan,ui.now);ui.week=(ui.now.day+ui.liveOffset(l)-ui.activeDay(l))/7;}
    ui.day=(day+7)%7;ui.offset=std::max(0,offset);redraw();
}
#include "smooth.h"
void scrollBy(int step){
    Agenda a(plan,ui,locate(plan,ui.now));
    const int target=std::clamp(a.first+step,0,a.maxFirst);
    if(target!=a.first)browse(a.day,target);
}
int today(){return dayNumber(ui.calendar);}
void rebuild(){
    widgetPrefs();
    if(ui.school)plan=book.window(today(),ui.week,ui.daysOnly,ui.view);
    redraw();
}
void useSnapshot(bool keepLink=false){
    School embedded;
    string err=parsePlanner(parseJSON(starter),embedded);
    if(!err.empty()){showError(err);return;}
    if(!ui.school)localPlan=plan;
    closePlanner();profile=parseJSON(starter);ui.personal=false;
    book=std::move(embedded);ui.school=&book;ui.builtIn=true;ui.offline=false;
    haveBook=true;haveUndo=false;problem.clear();
    if(!keepLink)sourcePath.clear();
    follow();rebuild();
}
const wchar_t* SAVED=L"\\planner.json";
const wchar_t* CACHE=L"\\linked.json";
bool exists(const wstring& path){return GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;}
bool myFile(){return !folder.empty()&&exists(folder+SAVED);}
ULONGLONG lastHTML=0;
UINT syncInterval=10;
void closePlanner(){
    lastHTML=0;
    if(service.listener!=desktop::invalid){
        for(auto& client:service.clients)client.clear();
        if(!service.rotate())service.closeAll();
    }
    session.revision=1;
}
bool loadPersonal(){
    string bytes;School parsed;
    if(folder.empty()||!readFile(folder+SAVED,bytes))return false;
    Json next=parseJSON(bytes);
    if(!fullProfile(next)||!parsePlanner(next,parsed).empty())return false;
    closePlanner();
    if(!ui.school)localPlan=plan;
    sourcePath.clear();profile=std::move(next);book=std::move(parsed);ui.school=&book;
    ui.personal=true;ui.builtIn=ui.offline=false;haveBook=true;haveUndo=false;problem.clear();
    follow();rebuild();return true;
}
void cacheLink(){
    if(sourcePath.empty()||folder.empty())return;
    if(!saveFile(folder+CACHE,Json{{"path",utf(sourcePath.c_str())},{"profile",profile}}))
        problem="Unable to keep an offline copy. Check your disk space.";
}
void cachedLink(){
    string bytes;
    if(folder.empty()||!readFile(folder+CACHE,bytes))return;
    Json cached=parseJSON(bytes);
    if(!cached.is_object()||field(cached,"path")!=utf(sourcePath.c_str()))return;
    School other;
    if(!parsePlanner(get(cached,"profile"),other).empty())return;
    profile=std::move(cached["profile"]);book=std::move(other);ui.builtIn=false;ui.offline=true;
    rebuild();
}
bool storePersonal(const Json& next){
    if(folder.empty())return false;
    // Retain a recovery copy if this save replaces a private profile.
    if(myFile()&&!CopyFileW((folder+SAVED).c_str(),(folder+L"\\planner.previous.json").c_str(),FALSE))return false;
    return saveFile(folder+SAVED,next);
}
void switchView(View next){
    if(!ui.school){
        if(next==View::Lessons)return;
        if(!ask("Open your full planner to show exams? Your local weekly copy will stay saved."))return;
        if(!loadPersonal())useSnapshot();
    }
    bool wasManual=ui.day>=0;
    ui.view=next;ui.offset=0;ui.focus=0;
    if(!wasManual||next==View::Exams||ui.week!=0)follow();
    rebuild();settings();updateTime(true);
}
#include "pc.h"
#include "frame.h"
void openPlanner(){
    if(fullapp::frame){fullapp::activate(fullapp::frame);return;}
    if(folder.empty()){showError("No writable Timetable folder. Open the standalone HTML planner instead.");return;}
    if(!ui.school){
        if(!ask("Open your saved planner? Your separate weekly copy will stay saved."))return;
        if(!loadPersonal())useSnapshot();
    }
    if(!fullProfile(profile)){
        showError("This older link contains schedule data only. Press Ctrl+O and choose the full JSON backup from your HTML planner, or choose My saved planner from the menu.");return;
    }
    if(!ui.personal){
        if(!sourcePath.empty()&&!ask("Edit a private copy of this schedule in the widget? The widget will stop watching the linked file. The file itself stays unchanged."))return;
        if(myFile()){
            int answer=MessageBoxW(window,L"You already have a saved planner on this PC.\n\nYes   Open my saved planner\nNo    Replace it with the current schedule and keep one recovery copy\nCancel   Go back",L"Timetable | Open planner",MB_YESNOCANCEL|MB_ICONQUESTION|MB_DEFBUTTON1);
            if(answer!=IDYES&&answer!=IDNO)return;
            if(answer==IDYES&&!loadPersonal()){showError("Your saved planner could not be opened. Check planner.json in your TimetableRelease folder.");return;}
        }
        if(!ui.personal){
            if(!storePersonal(profile)){showError("Unable to save this planner. Check the available disk space.");return;}
            sourcePath.clear();problem.clear();ui.personal=true;ui.builtIn=false;ui.offline=false;
        }
        settings();rebuild();
    }
    if(htmlTemplate.empty()){
        HRSRC r=FindResourceW(instance,MAKEINTRESOURCEW(301),RT_RCDATA);
        const char* bytes=r?(const char*)LockResource(LoadResource(instance,r)):nullptr;
        if(!bytes){showError("The full planner could not be loaded.");return;}
        htmlTemplate.assign(bytes,SizeofResource(instance,r));
    }
    if(!service.start()||!SetTimer(window,3,syncInterval,nullptr)){
        closePlanner();showError("The local connection is unavailable. Close another running copy of Timetable, then restart the widget.");return;
    }
    // Wake the GUI on loopback activity. The timer remains a fallback.
    service.notify(window);
    if(!fullapp::open())fullapp::fallback();
    session.prepare(htmlTemplate);
}
bool saveCurrentPlan(const Json& next,School&& fresh,View mode){
            if(!storePersonal(next))return false;
            auto& prefs=get(next,"prefs");
            if(field(prefs,"mode")!=field(get(profile,"prefs"),"mode"))ui.light=field(prefs,"mode")=="light";
            if(!ui.school)localPlan=plan;
            if(!ui.personal){
                ui.school=&book;ui.personal=true;ui.builtIn=false;ui.offline=false;
                sourcePath.clear();problem.clear();haveBook=true;haveUndo=false;follow();
            }
            profile=next;book=std::move(fresh);
            if(ui.view!=mode){ui.view=mode;follow();}
            rebuild();settings();updateTime(true);return true;
}
void pumpMobile(){
    if(!phones.linked()&&!phones.invitation.active()&&!phones.runner.joinable())return;
    const bool live=ui.personal&&sourcePath.empty()&&ui.school;
    static const Json empty=Json();
    phones.tick(live?profile:empty,[](const Json& fresh,School&& changed){
        if(!saveCurrentPlan(fresh,std::move(changed),ui.view))return false;
        ++session.revision;return true;
    });
}
void pumpPlanner(){
    service.pump([](desktop::Client& c,const string& input){
        if(!ui.personal&&!c.direct){c.reply(409);return;}
        if(c.direct){
            if(!lastHTML)redraw();
            lastHTML=GetTickCount64();
        }
        const bool choose=!ui.personal&&(!ui.builtIn||!sourcePath.empty()||myFile());
        session.request(c,input,htmlTemplate,profile,ui.view,[](const Json& next,School&& fresh,View mode){
            return saveCurrentPlan(next,std::move(fresh),mode);
        },choose);
    });
}

string summary(const School& c){
    string q=to_string(c.examCount)+" dated exam"+(c.examCount==1?"":"s")+" across "+to_string(c.examMondays.size())+" week"+(c.examMondays.size()==1?"":"s")+".";
    if(!c.periodNotices.empty()){
        q+="\n";
        for(size_t i=0;i<std::min(size_t(5),c.periodNotices.size());++i)q+="\n"+c.periodNotices[i];
        if(c.periodNotices.size()>5)q+="\nMore period times need review.";
        q+="\nCheck the end time in your planner. The linked file is unchanged.";
    }
    if(c.undated)q+="\n"+to_string(c.undated)+" undated exam(s) skipped. Set their dates in Timetable.";
    if(c.conflicts)q+="\nOverlapping exams detected. Review the marked times.";
    if(c.examCount==0)q+="\nUse Exams > Setup to add exam dates.";
    return q;
}
void info(){
    string text;
    if(!ui.school)text="Click Full app to open the full timetable, or press Ctrl+O to link a full JSON backup.";
    else if(ui.personal){
        text="The full planner is saved on this PC.\n\n"+summary(book)+"\n\nOpen Full app to edit your timetable. Press Ctrl+S to export everything.\n\n"+utf((folder+SAVED).c_str());
    }else if(ui.builtIn&&sourcePath.empty()){
        text="This edition starts with an empty timetable.\n\n"+summary(book)+"\n\n";
        text+=ui.daysOnly?"Auto replaces lessons only on exam dates.":"Auto combines exams and lessons. Set exam-only dates in Tools.";
        text+="\n\nClick Full app to edit a copy directly on this PC. Ctrl+O links another backup.";
    }else{
        text=(ui.offline?"Link unavailable. The schedule shown may be out of date.\n":"Reading changes from this file every 3 seconds.\n")+utf(sourcePath.c_str())+"\n\n";
        if(!problem.empty())text+=problem+"\n\n";
        if(haveBook)text+=summary(book)+"\n\n";
        text+=ui.daysOnly?"Auto replaces lessons only on exam dates.":"Auto combines exams and lessons. Set exam-only dates in Tools.";
        text+="\n\nSave changes to this same file in the planner, or select another export with Ctrl+O.";
    }
    if(ui.school)text+="\n\n"+string(ui.view==View::Lessons?"Lessons mode shows classes even during exam weeks.":ui.view==View::Exams?"Exams mode shows dated papers only.":"Auto follows the exam calendar.");
    text+="\n\n"+string(service.listener==desktop::invalid?"Direct HTML sync unavailable. Restart this widget.":lastHTML&&GetTickCount64()-lastHTML<10000?"Connected to Timetable-2.2.html on this PC.":"Ready to sync. Open the matching Timetable-2.2.html on this PC.");
    MessageBoxW(window,wide(text).c_str(),L"Timetable | Connection",MB_OK|MB_ICONINFORMATION);
}
bool fileStamp(const wstring& path,WIN32_FILE_ATTRIBUTE_DATA& stamp){
    return GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&stamp)&&!(stamp.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
}
void disconnected(){
    closePlanner();ui.view=View::Lessons;ui.personal=false;profile=Json();ui.school=nullptr;ui.offline=false;ui.builtIn=false;sourcePath.clear();problem.clear();book=School();haveBook=false;
    plan=localPlan;haveUndo=false;settings();follow();
}
void connectFile(const wstring& path,bool prompt,bool force){
    WIN32_FILE_ATTRIBUTE_DATA now{};
    bool present=fileStamp(path,now);
    if(!force&&!prompt&&!ui.offline&&present&&now.nFileSizeLow==lastStamp.nFileSizeLow&&
          CompareFileTime(&now.ftLastWriteTime,&lastStamp.ftLastWriteTime)==0)return;
    string bytes;Json root;School candidate;
    string err=(!present||!readFile(path,bytes))?"The linked file is missing, unreadable or larger than 16 MB.":sourceJSON(bytes,root);
    if(prompt&&err.empty()&&isLocalWeek(root)){
        Schedule restored;err=decode(root,restored);
        if(!err.empty()){showError(err);return;}
        if(!ask("Restore the local weekly timetable from this Timetable backup? This will disconnect any linked file."))return;
        if(ui.school)disconnected();
        if(applyPlan(restored))follow();
        return;
    }
    if(err.empty())err=parsePlanner(root,candidate);
    if(!err.empty()){
        if(prompt){showError(err);return;}
        problem=err;ui.offline=true;redraw();return;
    }
    if(prompt){
        string q="Connect the widget to this file?\n\n"+summary(candidate);
        q+=fullProfile(root)?"\nFull planner data. A private copy will be saved for offline use.":"\nSchedule only. Link a full backup to include all preferences and notes.";
        q+="\n\n"+string(ui.daysOnly?"Auto replaces classes only on exam dates.":"Auto combines exams and lessons. Set exam-only dates in Tools.")+
           "\n\nTimetable will read updates from the same file. Your local weekly timetable stays saved separately.";
        if(!ask(q))return;
    }
    // Apply a verified time correction only to our in-memory copy.
    if(!candidate.periodNotices.empty()){
        for(size_t i=0;i<root["periods"].size();++i){
            vector<string> notice;int a=0,b=0;
            if(periodBounds(root,i,a,b,&notice).empty()&&!notice.empty())
                root["periods"][i]["time"]=hh(a)+"-"+hh(b);
        }
    }
    if(!ui.school)localPlan=plan;
    bool oldFull=fullProfile(profile),newFull=fullProfile(root);
    if(newFull){
        string appearance=field(get(root,"prefs"),"mode");
        if((prompt||appearance!=field(get(profile,"prefs"),"mode"))&&appearance!="auto")ui.light=appearance=="light";
        if((prompt&&field(root,"timetableFormat")=="timetable-v3-full")||
           (!force&&oldFull&&field(profile,"appMode")!=field(root,"appMode")))ui.view=readView(field(root,"appMode"));
    }
    closePlanner();ui.personal=false;profile=std::move(root);
    ui.school=&book;ui.builtIn=false;book=std::move(candidate);sourcePath=path;ui.offline=false;haveBook=true;problem.clear();lastStamp=now;haveUndo=false;
    cacheLink();if(prompt)follow();settings();
    rebuild();
}
void jumpWeek(int step){
    if(!ui.school)return;
    auto l=locate(plan,ui.now);Agenda a(plan,ui,l);
    int w=(a.target-a.day)/7+step;
    ui.day=a.day;ui.offset=0;ui.week=std::clamp(w,-5200,5200);rebuild();
}
void showExamDate(int target){
    if(ui.view==View::Lessons){ui.view=View::Exams;settings();}
    ui.week=(monday(target)-monday(today()))/7;ui.day=weekday(target);ui.offset=0;
    if(ui.mini){ui.mini=false;place();settings();}
    rebuild();
    if(target==today()){
        int finished=0;
        for(auto& item:plan)if(item.when==ui.now.day&&item.end<=ui.now.minute)finished++;
        ui.offset=finished;
    }
}
void nextExam(){
    if(!ui.school){info();return;}
    int target=book.nextExam(today(),ui.now.minute);
    if(target==BADDATE&&!book.exams.empty()){showExamDate(book.exams.rbegin()->first);return;}
    if(target==BADDATE){
        string text="No upcoming dated exams in this schedule.";
        if(book.undated)text+="\n"+to_string(book.undated)+" exam(s) still need dates in Timetable.";
        MessageBoxW(window,wide(text).c_str(),L"Timetable | Exams",MB_OK|MB_ICONINFORMATION);return;
    }
    showExamDate(target);
}
void fileDialog(bool save){
    if(save&&ui.school&&!fullProfile(profile)){showError("This older file contains schedule data only. Export a full backup in the HTML planner.");return;}
    wchar_t path[MAX_PATH]={};
    if(save)lstrcpyW(path,ui.school?L"Timetable-backup.json":L"Timetable-week.json");
    OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=window;o.lpstrFile=path;o.nMaxFile=MAX_PATH;
    o.lpstrFilter=save?L"Timetable backup (*.json)\0*.json\0\0":L"Timetable backup or portable export\0*.json;*.html;*.htm\0JSON schedule (*.json)\0*.json\0Portable timetable (*.html)\0*.html;*.htm\0\0";
    o.lpstrDefExt=L"json";o.lpstrTitle=save?(ui.school?L"Save full planner backup":L"Save local weekly schedule"):L"Connect a backup or sync file";
    o.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save){
        if(GetSaveFileNameW(&o)){
            if(!sourcePath.empty()&&lstrcmpiW(path,sourcePath.c_str())==0){showError("Save to a different file to keep the link unchanged.");return;}
            Json out=ui.school?profile:encoded(plan);
            if(ui.school){out.erase("timetableFormat");if(ui.view!=View::Auto)out["appMode"]=viewName(ui.view);}
            if(!saveFile(path,out))showError("The backup could not be written.");
        }
    }
    else if(GetOpenFileNameW(&o))connectFile(path,true,true);
}
int editing=-1;
Lesson draft;
INT_PTR CALLBACK editor(HWND dlg,UINT msg,WPARAM wp,LPARAM){
    if(msg==WM_INITDIALOG){
        if(editing<0){SetWindowTextW(dlg,L"Add weekly lesson");ShowWindow(GetDlgItem(dlg,306),SW_HIDE);}
        for(auto text:weekdays)SendDlgItemMessageW(dlg,302,CB_ADDSTRING,0,(LPARAM)wide(text).c_str());
        SendDlgItemMessageW(dlg,302,CB_SETCURSEL,draft.day,0);
        auto put=[&](int id,const string& text,int n){
            SendDlgItemMessageW(dlg,id,EM_SETLIMITTEXT,n,0);
            SetDlgItemTextW(dlg,id,wide(text).c_str());
        };
        put(301,draft.name,300);put(303,draft.room,300);put(304,hh(draft.start),5);put(305,hh(draft.end),5);
        return TRUE;
    }
    if(msg==WM_CLOSE){EndDialog(dlg,0);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    int act=LOWORD(wp);
    if(act==IDCANCEL){EndDialog(dlg,0);return TRUE;}
    if(act!=IDOK&&act!=306)return FALSE;
    auto val=[&](int id){wchar_t v[401]={};GetDlgItemTextW(dlg,id,v,401);return trim(utf(v));};
    Schedule copy=plan;
    if(editing>=0)copy.erase(copy.begin()+editing);
    if(act==306){
        if(editing<0||!ask("Remove "+draft.name+" from every "+weekdays[draft.day]+"?",dlg))return TRUE;
    }else{
        auto day=(int)SendDlgItemMessageW(dlg,302,CB_GETCURSEL,0,0);
        Lesson item{day,clockMinutes(val(304)),clockMinutes(val(305)),val(301),val(303)};
        copy.push_back(item);
        if(!applyPlan(copy,dlg))return TRUE;
        int idx=0;for(auto& l:plan)if(l.day==day&&l.start<item.start)idx++;
        browse(day,idx-2);EndDialog(dlg,1);return TRUE;
    }
    if(applyPlan(copy,dlg))EndDialog(dlg,1);
    return TRUE;
}
void edit(int index){
    if(ui.school){
        if(index<0||index>=(int)plan.size()){info();return;}
        auto& item=plan[index];auto date=shifted(ui.calendar,item.when-ui.now.day);
        string desc=string(weekdays[item.day])+", "+shortDate(date)+" "+to_string(date.tm_year+1900)+"  ·  "+times(item);
        desc+="\n\n"+subject(item.name);
        if(!item.paper.empty())desc+="\n"+item.paper;
        if(!item.room.empty())desc+="\nRoom  "+item.room;
        if(item.exam)desc+="\n"+item.setName;
        if(item.clash)desc+="\n\nTime clash. Check the other events on this date.";
        if(!item.details.empty())desc+="\n"+item.details;
        desc+=sourcePath.empty()?"\n\nSelect Full app to edit on this PC.":"\n\nMake changes in the linked planner.";
        MessageBoxW(window,wide(desc).c_str(),item.exam?L"Timetable | Exam":L"Timetable | Lesson",MB_OK|MB_ICONINFORMATION);
        return;
    }
    editing=index;
    if(index<0){
        int day=ui.activeDay(locate(plan,ui.now)),start=510;
        for(auto& x:plan)if(x.day==day)start=x.end+10;
        if(start+45>=1440)start=510;
        draft={day,start,start+45,"",""};
    }else draft=plan.at(index);
    if(DialogBoxParamW(instance,MAKEINTRESOURCEW(201),window,editor,0)==-1)showError("The lesson editor could not open.");
}
void tray(bool on){
    if(marked==on)return;
    NOTIFYICONDATAW t{};t.cbSize=sizeof t;t.uID=1;t.hWnd=window;
    t.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;t.hIcon=appIcon;t.uCallbackMessage=TRAY;
    lstrcpynW(t.szTip,L"Timetable  |  Lesson reminders",128);
    if(on)marked=Shell_NotifyIconW(NIM_ADD,&t)!=FALSE;
    else{Shell_NotifyIconW(NIM_DELETE,&t);marked=false;}
}
void updateTime(bool force=false){
    SYSTEMTIME local{};GetLocalTime(&local);
    Moment next{(local.wDayOfWeek+6)%7,local.wHour*60+local.wMinute};
    bool newDay=ui.calendar.tm_mday!=local.wDay||ui.calendar.tm_mon!=local.wMonth-1||ui.calendar.tm_year!=local.wYear-1900;
    if(!force&&!newDay&&ui.now.minute==next.minute)return;
    ui.calendar.tm_year=local.wYear-1900;ui.calendar.tm_mon=local.wMonth-1;ui.calendar.tm_mday=local.wDay;
    ui.now=next;
    if(newDay){follow();if(ui.school)rebuild();}
    if(ui.ping&&marked&&!ui.offline){
        const auto l=locate(plan,ui.now);
        const auto& opt=get(get(profile,"prefs"),"tt2");
        static int summarized=BADDATE;
        int morning=clockMinutes(field(opt,"hour","07:00"));
        if(flagValue(opt,"morning")&&morning>=0&&next.minute>=morning&&next.minute<morning+15&&summarized!=today()&&ui.school){
            summarized=today();auto day=book.events(today(),monday(today()),ui.daysOnly,ui.view);
            string info=to_string(day.size())+" today";
            for(const auto& item:day){info+="  ·  "+hh(item.start)+" "+subject(item.name)+(item.room.empty()?"":" / "+item.room);if(info.size()>200)break;}
            NOTIFYICONDATAW n{};n.cbSize=sizeof n;n.uID=1;n.hWnd=window;n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_INFO|NIIF_RESPECT_QUIET_TIME;
            lstrcpynW(n.szInfoTitle,L"Timetable  |  Today",64);lstrcpynW(n.szInfo,wide(info).c_str(),256);Shell_NotifyIconW(NIM_MODIFY,&n);
        }
        if(l.next>=0&&l.until>0&&l.until<=std::clamp(plan[l.next].exam?integer(opt,"examLead",30):integer(opt,"lead",5),0,180)){
            const auto& entry=plan[l.next];
            string id=to_string(local.wYear)+"-"+to_string(local.wMonth)+"-"+to_string(local.wDay)+"-"+to_string(entry.start)+"-"+entry.name+(entry.exam?"-exam":"-lesson");
            if(id!=alerted){
                NOTIFYICONDATAW t{};t.cbSize=sizeof t;t.uID=1;t.hWnd=window;t.uFlags=NIF_INFO;t.dwInfoFlags=NIIF_INFO|NIIF_RESPECT_QUIET_TIME;
                string msg=subject(entry.name)+(entry.paper.empty()?"":" · "+entry.paper)+" starts at "+hh(entry.start)+(entry.room.empty()?"":" · "+entry.room);
                lstrcpynW(t.szInfoTitle,entry.exam?L"Timetable  |  Upcoming exam":L"Timetable  |  Up next",64);
                lstrcpynW(t.szInfo,wide(msg).c_str(),256);
                if(Shell_NotifyIconW(NIM_MODIFY,&t))alerted=id;
            }
        }
    }
    redraw();
}
void place(bool initial){
    if(!initial&&!IsIconic(window)){
        RECT r{};GetWindowRect(window,&r);posX=r.left;posY=r.top;
    }
    POINT pt{posX,posY};MONITORINFO mi{};mi.cbSize=sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTOPRIMARY),&mi);
    RECT a=mi.rcWork;HDC dc=GetDC(window);
    float dpi=GetDeviceCaps(dc,LOGPIXELSX)/96.f;ReleaseDC(window,dc);
    scale=std::min({dpi*zoomPct/100.f,(a.right-a.left-6)/float(W),(a.bottom-a.top-6)/float(H)});
    if(scale<=0)scale=1;
    int w=px(W),h=px(ui.mini?SMALL:H);
    if(posX==-100000||posY==-100000){posX=a.right-w-22;posY=a.top+22;}
    posX=std::clamp(posX,(int)a.left,std::max((int)a.left,(int)a.right-w));
    posY=std::clamp(posY,(int)a.top,std::max((int)a.top,(int)a.bottom-h));
    SetWindowPos(window,ui.pin?HWND_TOPMOST:HWND_NOTOPMOST,posX,posY,w,h,SWP_NOACTIVATE);
    auto region=CreateRoundRectRgn(0,0,w+1,h+1,px(37),px(37));
    if(region&&!SetWindowRgn(window,region,TRUE))DeleteObject(region);
    ui.focus=ui.hover=0;redraw();
}
int popup(){
    HMENU m=CreatePopupMenu();
    HMENU dest=m;
    auto item=[&](int action,const wchar_t* label,bool checked=false,bool enabled=true){
        AppendMenuW(dest,MF_STRING|(checked?MF_CHECKED:0)|(enabled?0:MF_GRAYED),action,label);
    };
    auto sep=[&](){AppendMenuW(m,MF_SEPARATOR,0,nullptr);};
    item(PLANNER,L"Open full planner\tCtrl+Enter");
    item(HOME,L"Follow live timetable\tT");
    if(ui.school){
        item(TODAY,L"Show today");item(NEXT_EXAM,L"Jump to next exam\tE");
        item(EXAM_POLICY,L"Auto only on exam dates",ui.daysOnly);
    }else{
        item(ADD,L"Add weekly lesson...\tN");
        item(UNDO_EDIT,L"Undo last schedule change\tCtrl+Z",false,haveUndo);
    }
    sep();
    item(PIN,L"Always on top\tP",ui.pin);item(SMALLER,L"Compact view\tC",ui.mini);item(LIGHT,L"Light theme\tL",ui.light);
    item(PING,L"Class and exam reminders",ui.ping);item(9876,L"Restore widget size and visibility");
    sep();
    item(PAIR_CODE,L"Copy connection code");
    item(LINK_INFO,ui.offline?L"Link unavailable - details...":service.listener==desktop::invalid?L"Direct sync unavailable...":
        lastHTML&&GetTickCount64()-lastHTML<10000?L"Connected to HTML - details...":L"Sync and schedule details...");
    HMENU data=CreatePopupMenu();
    if(data)dest=data;
    item(RESUME_PLAN,L"My saved planner",ui.personal,myFile());
    item(IMPORT,!sourcePath.empty()?L"Change linked timetable...\tCtrl+O":L"Link a timetable file...\tCtrl+O");
    if(ui.school&&!sourcePath.empty())item(RELOAD,L"Refresh linked file\tF5");
    if(!ui.school||fullProfile(profile))item(BACKUP,L"Save backup...\tCtrl+S");
    item(BUILTIN,L"Open blank template",ui.builtIn&&sourcePath.empty());
    if(ui.school)item(UNLINK,L"Edit local week...");
    else item(RESET,L"Clear weekly lessons...");
    if(data){dest=m;AppendMenuW(m,MF_POPUP,(UINT_PTR)data,L"Timetable data");}
    item(HELP,L"Help\tF1");item(QUIT,L"Exit\tAlt+F4");
    POINT pt;GetCursorPos(&pt);RECT win{};GetWindowRect(window,&win);
    if(!PtInRect(&win,pt))pt={win.left+px(280),win.top+px(44)};
    SetForegroundWindow(window);
    int cmd=TrackPopupMenuEx(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_RIGHTALIGN,pt.x,pt.y,window,nullptr);
    DestroyMenu(m);return cmd;
}
void action(int id){
    wheel.stop();
    if(!id||modal)return;
    modal=true;
    if(tips)SendMessageW(tips,TTM_POP,0,0);
    if(id==MENU)id=popup();
    switch(id){
    case PIN:ui.pin=!ui.pin;SetWindowPos(window,ui.pin?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);settings();break;
    case 9876:zoomPct=100;SetLayeredWindowAttributes(window,0,255,LWA_ALPHA);place();settings();break;
    case SMALLER:ui.mini=!ui.mini;place();settings();break;
    case LIGHT:ui.light=!ui.light;settings();break;
    case MINIMIZE:ShowWindow(window,SW_MINIMIZE);break;
    case QUIT:PostMessageW(window,WM_CLOSE,0,0);break;
    case HOME:case GO_LIVE:follow();rebuild();break;
    case MODE_AUTO:switchView(View::Auto);break;
    case MODE_LESSONS:switchView(View::Lessons);break;
    case MODE_EXAMS:switchView(View::Exams);break;
    case PLANNER:openPlanner();break;
    case RESUME_PLAN:
        if(!ui.personal){
            if(!loadPersonal())showError("No readable saved planner found.");
            else settings();
        }
        break;
    case IMPORT:fileDialog(false);break;
    case EXAM_POLICY:ui.daysOnly=!ui.daysOnly;settings();follow();rebuild();break;
    case BUILTIN:
        if(sourcePath.empty()||ask("Use the timetable included with this app? Your linked file will stay unchanged.")){
            useSnapshot();settings();
        }
        break;
    case UNLINK:if(ask("Switch to your editable weekly copy? This mode shows regular lessons only. Select My saved planner to return to your exams."))disconnected();break;
    case PAIR_CODE:copyCode(window);break;
    case LINK_INFO:info();break;
    case RELOAD:if(ui.school&&!sourcePath.empty()){connectFile(sourcePath,false,true);if(ui.offline)info();}break;
    case NEXT_EXAM:nextExam();break;
    case FOLLOW_WEEK:jumpWeek(1);break;
    case PRIOR_WEEK:jumpWeek(-1);break;
    case TODAY:ui.day=ui.now.day;ui.week=ui.offset=0;rebuild();break;
    case BACKUP:fileDialog(true);break;
    case RESET:if(ask("Clear all lessons in this weekly copy? Your saved planner will stay unchanged.")&&applyPlan(defaultWeek()))follow();break;
    case UNDO_EDIT:if(haveUndo&&applyPlan(previous)){haveUndo=false;follow();}break;
    case ADD:edit(-1);break;
    case EARLIER:scrollBy(-1);break;
    case LATER:scrollBy(1);break;
    case PING:
        ui.ping=!ui.ping;tray(true);
        if(ui.ping&&!marked){ui.ping=false;showError("Windows could not start reminders.");}
        settings();updateTime(true);break;
    case HELP:
        MessageBoxW(window,
         L"Open Full app, then select any free slot to add a lesson or exam.\n"
         L"1   Auto     2   Lessons     3   Exams     Ctrl+Enter   Full planner\n"
         L"Choose Copy sync code in the app toolbar. In Timetable-2.2.html, choose Toolbar and Connect.\n"
         L"Keep the widget open while editing in the full planner. Ctrl+S saves a full backup.\n"
         L"Press Ctrl+O to link a Timetable JSON backup or portable export.\n"
         L"An exam replaces the full Monday-Sunday week unless you choose the exam dates only option.\n"
         L"Use E for the next exam, Page Up / Down to change weeks and F5 to refresh the linked file.\n\n"
         L"Drag the header to move the widget. Click an item to view details. Linked items are edited in Timetable.\n\n"
         L"The top panel always follows your PC clock. Choose a weekday to browse. Scroll over the list to see earlier or later lessons. Live returns to the current or next class.\n\n"
         L"P   Pin or unpin     C   Compact view     L   Theme\nT   Live view          N   New lesson          F1   Help\n"
         L"Left / Right   Weekday       Up / Down   Scroll\nTab and Enter   Select and activate a control\n\n"
         L"Right-click for link details, themes and reminder options. Reminders are optional and only work while Timetable is open.\n\n"
         L"Data is saved on this PC in %LOCALAPPDATA%\\Timetable.",
         L"Timetable",MB_OK|MB_ICONINFORMATION);break;
    default:
        if(id>=LATER_EXAM&&id<LATER_EXAM+(int)ui.laterDays.size()&&ui.school)showExamDate(ui.laterDays[id-LATER_EXAM]);
        else if(id>=CHANGE_DAY&&id<CHANGE_DAY+7)browse(id-CHANGE_DAY);
        else if(id>=EDIT_ROW&&id<EDIT_ROW+ROWS){
            Agenda a(plan,ui,locate(plan,ui.now));
            int slot=a.first+id-EDIT_ROW;
            if(slot<(int)a.rows.size())edit(a.rows[slot]);
        }
    }
    ui.hover=ui.focus=0;modal=false;redraw();
}
void tabFocus(bool back){
    if(ui.hits.empty())return;
    int n=(int)ui.hits.size(),i=0;
    for(;i<n;i++)if(ui.hits[i].id==ui.focus)break;
    if(i==n)i=back?0:-1;
    ui.focus=ui.hits[(i+(back?-1:1)+n)%n].id;
    ui.hover=0;redraw();
}
void keyboard(WPARAM k){
    bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
    if(ctrl){if(k==VK_RETURN)action(PLANNER);if(k=='O')action(IMPORT);if(k=='S')action(BACKUP);if(k=='Z')action(UNDO_EDIT);return;}
    switch(k){
        case '1':case '2':case '3':action(MODE_AUTO+int(k-'1'));break;
        case 'E':action(NEXT_EXAM);break;
        case VK_PRIOR:action(PRIOR_WEEK);break;case VK_NEXT:action(FOLLOW_WEEK);break;
        case VK_F5:action(RELOAD);break;
        case VK_LEFT:case VK_RIGHT:if(!ui.mini)browse(ui.activeDay(locate(plan,ui.now))+(k==VK_LEFT?-1:1));break;
        case VK_UP:case VK_DOWN:if(!ui.mini)scrollBy(k==VK_UP?-1:1);break;
        case VK_TAB:tabFocus(GetKeyState(VK_SHIFT)<0);break;
        case VK_SPACE:case VK_RETURN:action(ui.focus);break;
        case VK_ESCAPE:case 'T':action(HOME);break;
        case 'P':action(PIN);break;case 'C':action(SMALLER);break;case 'L':action(LIGHT);break;
        case 'N':action(ADD);break;case VK_F1:action(HELP);break;case VK_F10:action(MENU);break;
    }
}
void initTips(){
    tips=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
        CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,window,nullptr,instance,nullptr);
    if(!tips)return;
    TOOLINFOW ti{};ti.cbSize=sizeof ti;ti.hwnd=window;ti.uId=1;ti.uFlags=TTF_SUBCLASS;
    ti.lpszText=LPSTR_TEXTCALLBACKW;ti.rect={0,0,px(W),px(H)};
    SendMessageW(tips,TTM_ADDTOOLW,0,(LPARAM)&ti);
    SendMessageW(tips,TTM_SETMAXTIPWIDTH,0,px(330));
    SendMessageW(tips,TTM_SETDELAYTIME,TTDT_INITIAL,650);
}
int commandAt(LPARAM p){return ui.hit(int(GET_X_LPARAM(p)/scale),int(GET_Y_LPARAM(p)/scale));}
LRESULT CALLBACK receive(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(restartMessage&&msg==restartMessage){marked=false;tray(true);return 0;}
    switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC screen=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);
        if(r.right>0&&r.bottom>0&&!IsIconic(w)){
            HDC mem=surface.target(screen,r.right,r.bottom);
            if(!textCache)textCache=std::make_unique<draw::Fonts>();
            {draw::Canvas canvas(mem,scale,*textCache);paint(canvas,ui,plan);
             if(ui.pressed)for(const auto& b:ui.hits)if(b.id==ui.pressed){
                Gdiplus::GraphicsPath ring;draw::rect(ring,b.x+1,b.y+1,b.w-2,b.h-2,8);
                Gdiplus::SolidBrush shade(Gdiplus::Color(59,91,222,170));
                Gdiplus::Pen outline(draw::rgb(ui.light?0x047857:0x86E6BD),1.5f);
                canvas.g.FillPath(&shade,&ring);canvas.g.DrawPath(&outline,&ring);
             }
             if(ui.focus)for(auto& b:ui.hits)if(b.id==ui.focus){
                Gdiplus::GraphicsPath path;draw::rect(path,b.x+1,b.y+1,b.w-2,b.h-2,8);
                Gdiplus::Pen pen(draw::rgb(ui.light?0x047857:0x86E6BD),2.f);canvas.g.DrawPath(&pen,&path);
             }}
            const RECT& area=ps.rcPaint;
            if(mem!=screen)BitBlt(screen,area.left,area.top,area.right-area.left,area.bottom-area.top,
                                  mem,area.left,area.top,SRCCOPY);
        }
        EndPaint(w,&ps);return 0;}
    case WM_NOTIFY:
        if(((NMHDR*)lp)->code==TTN_GETDISPINFOW){
            static wstring hint;hint.clear();
            for(const auto& b:ui.hits)if(b.id==ui.hover)hint=wide(b.hint);
            if(!ui.hover)hint=L"Drag to move · Right-click for options";
            ((NMTTDISPINFOW*)lp)->lpszText=hint.data();return 0;
        }
        break;
    case WM_MOUSEMOVE:{
        if(wheel.held){wheel.move(int(GET_Y_LPARAM(lp)/scale));return 0;}
        if(modal)return 0;
        int id=commandAt(lp);
        if(id!=ui.hover){ui.hover=id;ui.focus=0;redraw();if(tips)SendMessageW(tips,TTM_POP,0,0);}
        SetCursor(LoadCursorW(nullptr,id?IDC_HAND:IDC_ARROW));
        TRACKMOUSEEVENT tr{sizeof tr,TME_LEAVE,w,0};TrackMouseEvent(&tr);return 0;}
    case WM_MOUSELEAVE:ui.hover=0;redraw();return 0;
    case WM_LBUTTONDOWN:{
        int id=commandAt(lp);
        if(wheel.grab(id,int(GET_Y_LPARAM(lp)/scale))||id){
            ui.pressed=id;SetCapture(w);redraw();UpdateWindow(w);return 0;
        }
        ReleaseCapture();POINT pt;GetCursorPos(&pt);
        SendMessageW(w,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(pt.x,pt.y));return 0;}
    case WM_LBUTTONUP:{
        if(GetCapture()!=w)return 0;
        const int hit=ui.pressed;
        const bool swiped=wheel.release();ui.pressed=0;
        ReleaseCapture();redraw();
        if(!swiped&&hit&&hit==commandAt(lp))action(hit);
        return 0;}
    case WM_CAPTURECHANGED:
    case WM_CANCELMODE:
        if(wheel.held||ui.pressed){ui.pressed=0;wheel.stop();redraw();}
        break;
    case WM_EXITSIZEMOVE:settings();return 0;
    case WM_CONTEXTMENU:action(MENU);return 0;
    case WM_MOUSEWHEEL:
        if((GET_KEYSTATE_WPARAM(wp)&MK_CONTROL)&&!modal){
            zoomPct=std::clamp(zoomPct+(GET_WHEEL_DELTA_WPARAM(wp)>0?5:-5),60,190);place();settings();return 0;
        }
        if(!ui.mini&&!modal)wheel.input(GET_WHEEL_DELTA_WPARAM(wp));
        return 0;
    case desktop::Server::WAKE:
        if(!modal)pumpPlanner();
        return 0;
    case WM_APP+199:
        initTips();tray(true);updateTime(true);initMobile();
        SetTimer(window,6,150,nullptr);return 0;
    case fullapp::SHOW_FULL:
        if(!modal)openPlanner();
        if(!fullapp::frame&&!IsWindowVisible(window))fullapp::activate(window);
        return 0;
    case WM_KEYDOWN:if(!(lp&(1u<<30))||(wp>=VK_LEFT&&wp<=VK_DOWN)||wp==VK_TAB)keyboard(wp);return 0;
    case WM_KILLFOCUS:ui.focus=0;redraw();return 0;
    case WM_TIMER:
        if(wp==6){if(!modal)pumpMobile();return 0;}
        if(wp==4){wheel.tick();return 0;}
        if(wp==1){
            updateTime();
            if(service.listener==desktop::invalid&&service.start())SetTimer(window,3,syncInterval,nullptr);
        }
        if(wp==3&&!modal){
            pumpPlanner();
            bool launching=fullapp::frame&&!fullapp::ready;
            UINT interval=launching?10:fullapp::frame?35:(lastHTML&&GetTickCount64()-lastHTML<10000?55:200);
            for(const auto& c:service.clients)if(c.s!=desktop::invalid){interval=launching?10:16;break;}
            if(interval!=syncInterval&&SetTimer(window,3,interval,nullptr))syncInterval=interval;
        }
        if(wp==2&&!modal&&ui.school&&!sourcePath.empty())connectFile(sourcePath,false,false);
        return 0;
    case WM_TIMECHANGE:case WM_POWERBROADCAST:if(window)updateTime(true);break;
    case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:case WM_FONTCHANGE:surface.reset();textCache.reset();if(window&&!IsIconic(w))place();break;
    case TRAY:
        if(fullapp::frame){if(lp==WM_LBUTTONUP||lp==WM_RBUTTONUP||lp==NIN_BALLOONUSERCLICK)fullapp::activate(fullapp::frame);return 0;}
        if(lp==WM_LBUTTONUP||lp==NIN_BALLOONUSERCLICK||lp==WM_RBUTTONUP){
            if(IsIconic(w))ShowWindow(w,SW_RESTORE);
            SetForegroundWindow(w);if(lp==WM_RBUTTONUP)action(MENU);else follow();
        }return 0;
    case WM_CLOSE:if(fullapp::frame){PostMessageW(fullapp::frame,WM_CLOSE,0,0);return 0;}if(!modal){settings();DestroyWindow(w);}return 0;
    case WM_DESTROY:KillTimer(window,6);phones.shutdown();surface.reset();textCache.reset();KillTimer(window,3);service.closeAll();tray(false);KillTimer(w,1);KillTimer(w,2);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
int WINAPI WinMain(HINSTANCE h,HINSTANCE,LPSTR,int){
    HWND existing=FindWindowW(CLASSNAME,nullptr);
    if(existing){if(auto mainView=FindWindowW(fullapp::frameClass,nullptr))fullapp::activate(mainView);else {fullapp::activate(existing);PostMessageW(existing,fullapp::SHOW_FULL,0,0);}return 0;}
    fullapp::comOK=SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
    instance=h;
    Gdiplus::GdiplusStartupInput inp;ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&inp,nullptr)!=Gdiplus::Ok){showError("Could not initialize Windows graphics.");return 1;}
    INITCOMMONCONTROLSEX cc{sizeof cc,ICC_WIN95_CLASSES};InitCommonControlsEx(&cc);
    load();if(!createKey()){showError("Unable to initialize the app connection.");return 1;}restartMessage=RegisterWindowMessageW(L"TaskbarCreated");
    appIcon=LoadIconW(h,MAKEINTRESOURCEW(101));
    WNDCLASSEXW wc{};wc.cbSize=sizeof wc;wc.lpfnWndProc=receive;wc.hInstance=h;wc.lpszClassName=CLASSNAME;
    wc.hIcon=appIcon;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIconSm=(HICON)LoadImageW(h,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR);
    RegisterClassExW(&wc);
    window=CreateWindowExW(WS_EX_APPWINDOW,CLASSNAME,L"Timetable 2.2",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
                          0,0,W,H,nullptr,nullptr,h,nullptr);
    if(!window){showError("Timetable could not create a desktop window.");Gdiplus::GdiplusShutdown(token);return 1;}
    place(true);
    updateTime(true);
    if(!startLocal){
        if(!startPersonal||!loadPersonal()){
            if(startPersonal)showError("The saved planner could not be loaded. Timetable will display the blank template. Check your planner.json and planner.previous.json files.");
            useSnapshot(true);
            if(!sourcePath.empty()){cachedLink();connectFile(sourcePath,false,true);}
        }
    }
    SetTimer(window,2,3000,nullptr);
    if(service.start())SetTimer(window,3,syncInterval,nullptr);
    // Start creating WebView2 before opening the phone sync store.
    
    SetTimer(window,1,1000,nullptr);
    PostMessageW(window,fullapp::SHOW_FULL,0,0);
    PostMessageW(window,WM_APP+199,0,0);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    surface.reset();textCache.reset();Gdiplus::GdiplusShutdown(token);if(fullapp::comOK)CoUninitialize();return 0;
}
