#pragma once
#ifdef _WIN32
namespace mobile {
const wchar_t* startupName(){return edition=="public"?L"TimetableSchool":L"TimetablePersonal";}
wstring runCommand(){
    wchar_t path[32768];const auto n=GetModuleFileNameW(nullptr,path,32768);
    if(n==0||n>=32768)return {};
    return L"\""+wstring(path,n)+L"\"";
}
constexpr const wchar_t* runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool atLogin(){
    wchar_t v[32770];DWORD len=sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER,runKey,startupName(),RRF_RT_REG_SZ,nullptr,v,&len)==ERROR_SUCCESS&&runCommand()==v;
}
bool login(bool on){
    if(!on){LONG e=RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,startupName());return e==ERROR_SUCCESS||e==ERROR_FILE_NOT_FOUND;}
    auto v=runCommand();if(v.empty()||v.size()>258)return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER,runKey,startupName(),REG_SZ,v.c_str(),(DWORD)((v.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
}
#else
namespace mobile {
static bool startupTest=false;
bool login(bool on){startupTest=on;return true;}
bool atLogin(){return startupTest;}
}
#endif
