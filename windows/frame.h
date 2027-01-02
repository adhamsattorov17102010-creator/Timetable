#pragma once
#include <WebView2.h>
#include <cstring>
namespace fullapp {
HWND frame=nullptr;
ICoreWebView2Controller *ctrl=nullptr;
ICoreWebView2 *view=nullptr;
HMODULE loader=nullptr;
bool ready=false,closing=false,comOK=false;
const UINT TO_WIDGET=WM_APP+171,EXIT_APP=WM_APP+172,FAILED_RUNTIME=WM_APP+173,
           COPY_CODE=WM_APP+174,SHOW_FULL=WM_APP+175,ABORT_CLOSE=WM_APP+176;
const wchar_t frameClass[]=L"Timetable.Window.Release1";
const wchar_t frameTitle[]=L"Timetable 2.2";
wstring address;
bool local(const wstring& u){return u==address||u.find(address+L"#")==0;}
void activate(HWND w){
    if(!w)return;
    if(IsIconic(w))ShowWindow(w,SW_RESTORE);
    else if(!IsWindowVisible(w))ShowWindow(w,SW_SHOWNORMAL);
    SetForegroundWindow(w);
}
void updateMotion(){
    BOOL enabled=TRUE;
    if(view&&ready&&SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0))
        view->ExecuteScript(enabled?L"window.ttNativeMotion&&ttNativeMotion(false)":L"window.ttNativeMotion&&ttNativeMotion(true)",nullptr);
}
void bounds(){
    if(!frame||!ctrl)return;
    bool show=!IsIconic(frame);
    RECT r{};GetClientRect(frame,&r);
    if(show&&r.right>0&&r.bottom>0)ctrl->put_Bounds(r);
    ctrl->put_IsVisible(show);
}
void dispose(){
    ready=false;closing=false;
    if(view){view->Release();view=nullptr;}
    if(ctrl){ctrl->Close();ctrl->Release();ctrl=nullptr;}
    if(frame){DestroyWindow(frame);frame=nullptr;}
}
void fallback(){
    dispose();activate(window);
    if(service.listener==desktop::invalid||
       (INT_PTR)ShellExecuteW(window,L"open",wide(service.url()).c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)
       showError("Open Timetable.html or install Microsoft Edge WebView2 Runtime for the full app.");
}
HRESULT fail(){
    if(frame)PostMessageW(frame,FAILED_RUNTIME,0,0);
    return S_OK;
}
// Each callback is a static object, valid until the process exits.
template<class T, const IID* id> struct Handler: T{
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid,void** p) override {
        if(!p)return E_POINTER;
        *p=nullptr;
        if(IsEqualIID(riid,IID_IUnknown)||IsEqualIID(riid,*id)){
            *p=static_cast<T*>(this);AddRef();return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return 2;}
    ULONG STDMETHODCALLTYPE Release() override {return 1;}
};
#define TT_CALLBACK(x) Handler<x,&IID_##x>
struct WebMessage: TT_CALLBACK(ICoreWebView2WebMessageReceivedEventHandler){
 HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,ICoreWebView2WebMessageReceivedEventArgs* a) override{
    if(!frame||sender!=view)return S_OK;
    LPWSTR source=nullptr,p=nullptr;
    a->get_Source(&source);
    bool allowed=source&&local(source);CoTaskMemFree(source);
    if(!allowed)return S_OK;
    a->TryGetWebMessageAsString(&p);
    wstring m=p?p:L"";CoTaskMemFree(p);
    if(m.compare(0,6,L"phone:")==0){
        const auto cmd=utf(m.substr(6).c_str());
        if(cmd!="status")phones.action(cmd);
        const string out="phone:"+desktop::jsonText(phones.status());
        sender->PostWebMessageAsString(wide(out).c_str());
        return S_OK;
    }
    if(m==L"loaded"){
        ready=true;KillTimer(frame,1);bounds();updateMotion();
        ctrl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    }else if(m==L"widget")PostMessageW(frame,TO_WIDGET,0,0);
    else if(m==L"code")PostMessageW(frame,COPY_CODE,0,0);
    else if(m==L"close")PostMessageW(frame,EXIT_APP,0,0);
    else if(m==L"cancelClose")PostMessageW(frame,ABORT_CLOSE,0,0);
    return S_OK;
 }
} messaging;
struct Navigation:TT_CALLBACK(ICoreWebView2NavigationStartingEventHandler){
 HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* a) override{
    LPWSTR p=nullptr;a->get_Uri(&p);
    wstring dest=p?p:L"";CoTaskMemFree(p);
    if(!local(dest)&&dest.find(L"blob:")!=0)a->put_Cancel(TRUE);
    return S_OK;
 }
} navigating;
struct External:TT_CALLBACK(ICoreWebView2NewWindowRequestedEventHandler){
 HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* a) override{
    a->put_Handled(TRUE);
    LPWSTR p=nullptr;a->get_Uri(&p);
    wstring u=p?p:L"";CoTaskMemFree(p);
    BOOL user=FALSE;a->get_IsUserInitiated(&user);
    if(user&&(u.find(L"https://")==0||u.find(L"http://")==0))
       ShellExecuteW(frame,L"open",u.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    return S_OK;
 }
} newWindow;
struct GotController:TT_CALLBACK(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler){
 HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr,ICoreWebView2Controller* result) override{
    if(!frame)return S_OK;
    if(FAILED(hr)||!result)return fail();
    HWND parent=nullptr;
    if(FAILED(result->get_ParentWindow(&parent))||parent!=frame){result->Close();return S_OK;}
    ctrl=result;ctrl->AddRef();
    if(FAILED(ctrl->get_CoreWebView2(&view))||!view)return fail();
    ICoreWebView2Settings *settings=nullptr;
    if(SUCCEEDED(view->get_Settings(&settings))&&settings){
        settings->put_IsScriptEnabled(TRUE);
        settings->put_IsWebMessageEnabled(TRUE);
        settings->put_AreDefaultScriptDialogsEnabled(TRUE);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_AreHostObjectsAllowed(FALSE);
        settings->Release();
    }
    EventRegistrationToken e{};
    if(FAILED(view->add_WebMessageReceived(&messaging,&e))||
       FAILED(view->add_NavigationStarting(&navigating,&e))||
       FAILED(view->add_NewWindowRequested(&newWindow,&e)))return fail();
    bounds();
    if(FAILED(view->Navigate(address.c_str())))return fail();
    return S_OK;
 }
} madeController;
struct GotEnvironment:TT_CALLBACK(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler){
 HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr,ICoreWebView2Environment* result) override{
    if(!frame)return S_OK;
    if(FAILED(hr)||!result||FAILED(result->CreateCoreWebView2Controller(frame,&madeController)))return fail();
    return S_OK;
 }
} madeEnvironment;
#undef TT_CALLBACK
// Extract only the embedded Microsoft loader. The WebView2 runtime itself stays system-managed.
bool loadSdk(){
    if(loader)return true;
    HRSRC rc=FindResourceW(instance,MAKEINTRESOURCEW(302),RT_RCDATA);
    if(!rc)return false;
    const void* bytes=LockResource(LoadResource(instance,rc));
    DWORD length=SizeofResource(instance,rc);
    if(!length||!bytes)return false;
    wstring file=folder+L"\\Timetable.WebView2Loader.1.0.2903.40.dll";
    string disk;
    if(!readFile(file,disk)||disk.size()!=length||memcmp(disk.data(),bytes,length)){
        auto temp=file+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        HANDLE handle=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(handle==INVALID_HANDLE_VALUE)return false;
        DWORD count=0;
        bool good=WriteFile(handle,bytes,length,&count,nullptr)&&count==length;
        CloseHandle(handle);
        if(!good||!MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            DeleteFileW(temp.c_str());return false;
        }
    }
    loader=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);
    return loader!=nullptr;
}
LRESULT CALLBACK frameProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_PAINT:{
        PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);
        RECT r{};GetClientRect(w,&r);
        HBRUSH brush=CreateSolidBrush(ui.light?RGB(246,250,248):RGB(10,20,17));FillRect(dc,&r,brush);DeleteObject(brush);
        if(!ready){
            int n=MulDiv(56,GetDeviceCaps(dc,LOGPIXELSX),96);
            if(auto icon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,n,n,LR_DEFAULTCOLOR)){
                DrawIconEx(dc,(r.right-n)/2,(r.bottom-n)/2,icon,n,n,0,nullptr,DI_NORMAL);DestroyIcon(icon);
            }
        }
        EndPaint(w,&ps);return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_SETTINGCHANGE:updateMotion();break;
    case WM_SIZE:bounds();return 0;
    case WM_GETMINMAXINFO:{
        auto info=(MINMAXINFO*)lp;info->ptMinTrackSize.x=520;info->ptMinTrackSize.y=410;return 0;}
    case WM_MOVE:if(ctrl)ctrl->NotifyParentWindowPositionChanged();break;
    case WM_SETFOCUS:if(ctrl&&ready)ctrl->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);break;
    case WM_CLOSE:
        if(closing)return 0;
        if(ready&&view&&SUCCEEDED(view->PostWebMessageAsString(L"requestClose"))){
            closing=true;SetTimer(w,2,9000,nullptr);return 0;
        }
        PostMessageW(w,EXIT_APP,0,0);return 0;
    case WM_TIMER:
        if(wp==1&&!ready){KillTimer(w,1);PostMessageW(w,FAILED_RUNTIME,0,0);}
        if(wp==2&&closing){
            closing=false;KillTimer(w,2);
            if(ask("Timetable is still waiting for the editor. Close anyway? Unsaved changes may be lost.",w))PostMessageW(w,EXIT_APP,0,0);
        }
        return 0;
    case ABORT_CLOSE:KillTimer(w,2);closing=false;return 0;
    case FAILED_RUNTIME:fallback();return 0;
    case COPY_CODE:copyCode(w); return 0;
    case TO_WIDGET:
        dispose();updateTime(true);activate(window);return 0;
    case EXIT_APP:
        dispose();PostMessageW(window,WM_CLOSE,0,0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
bool open(){
    if(frame){activate(frame);return true;}
    if(!comOK||!loadSdk())return false;
    auto init=reinterpret_cast<decltype(&CreateCoreWebView2EnvironmentWithOptions)>(GetProcAddress(loader,"CreateCoreWebView2EnvironmentWithOptions"));
    if(!init)return false;
    WNDCLASSEXW wc{};wc.cbSize=sizeof wc;wc.lpfnWndProc=frameProc;wc.hInstance=instance;wc.lpszClassName=frameClass;
    wc.hIcon=appIcon;
    wc.hIconSm=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassExW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    MONITORINFO mi{};mi.cbSize=sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTOPRIMARY),&mi);
    RECT r=mi.rcWork;
    int width=std::min<int>(px(1520),r.right-r.left-40),height=std::min<int>(px(960),r.bottom-r.top-40);
    frame=CreateWindowExW(WS_EX_APPWINDOW,frameClass,frameTitle,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        (r.left+r.right-width)/2,(r.top+r.bottom-height)/2,width,height,nullptr,nullptr,instance,nullptr);
    if(!frame)return false;
    BOOL dark=!ui.light;
    if(auto mod=LoadLibraryExW(L"dwmapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){
        using Attr=HRESULT (WINAPI*)(HWND,DWORD,LPCVOID,DWORD);
        if(auto set=(Attr)GetProcAddress(mod,"DwmSetWindowAttribute")){if(FAILED(set(frame,20,&dark,sizeof dark)))set(frame,19,&dark,sizeof dark);}
        FreeLibrary(mod);
    }
    address=wide(service.url());
    wstring dataFolder=folder+L"\\DesktopView";
    ShowWindow(window,SW_HIDE);ShowWindow(frame,SW_SHOWMAXIMIZED);UpdateWindow(frame);
    SetTimer(frame,1,18000,nullptr);
    if(FAILED(init(nullptr,dataFolder.c_str(),nullptr,&madeEnvironment))){dispose();return false;}
    return true;
}
}
