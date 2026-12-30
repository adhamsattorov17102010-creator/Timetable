#include "PhoneLink.h"
#include <dpapi.h>
mobile::Link phones;
const wchar_t mobileFile[]=L"\\phone-pair.bin";
bool saveMobileSettings(const Json& settings){
    if(folder.empty())return false;
    const string raw=desktop::jsonText(settings);
    DATA_BLOB in{(DWORD)raw.size(),(BYTE*)raw.data()},out{};
    if(!CryptProtectData(&in,L"Timetable local sync",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
    Json data={{"protected",mobile::hex(out.pbData,out.cbData)}};LocalFree(out.pbData);
    return saveFile(folder+mobileFile,data);
}
void initMobile(){
    string raw;Json settings=Json::object();
    if(!folder.empty()&&readFile(folder+mobileFile,raw)){
        auto bytes=mobile::unpack(field(parseJSON(raw),"protected"));
        DATA_BLOB in{(DWORD)bytes.size(),bytes.data()},plain{};
        if(in.cbData&&CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain)){
            settings=parseJSON(string((const char*)plain.pbData,plain.cbData));LocalFree(plain.pbData);
        }
    }
    phones.initialize(settings,saveMobileSettings);
}
