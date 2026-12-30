constexpr int PAIR_CODE=9052;
bool createKey(){
    string raw,key;
    const wstring file=folder+L"\\connection.json";
    if(!folder.empty()&&readFile(file,raw))key=field(parseJSON(raw),"secret");
    if(key.size()!=64||key.find_first_not_of("0123456789abcdef")!=string::npos){
        unsigned char data[32];
        if(BCryptGenRandom(nullptr,data,sizeof data,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return false;
        key.clear();
        for(auto n:data){key+="0123456789abcdef"[n>>4];key+="0123456789abcdef"[n&15];}
        if(!folder.empty())saveFile(file,Json{{"secret",key}});
    }
    std::copy(key.begin(),key.end(),pairedKey);return true;
}
void copyCode(HWND owner){
    if(service.listener==desktop::invalid){showError("Reopen Timetable to connect the HTML file.",owner);return;}
    wstring value=wide(string(pairedKey));
    size_t size=(value.size()+1)*sizeof(wchar_t);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,size);
    void* dest=mem?GlobalLock(mem):nullptr;
    if(dest){
        memcpy(dest,value.c_str(),size);GlobalUnlock(mem);
        if(OpenClipboard(owner)){
            bool ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem);
            CloseClipboard();
            if(ok){
                MessageBoxW(owner,L"Open Timetable-1.4.html on this PC, choose Toolbar and Connect, then paste the code. Keep it private.",L"Connection code copied",MB_OK|MB_ICONINFORMATION);
                return;
            }
        }
    }
    if(mem)GlobalFree(mem);
    showError("Could not copy the code. Please try again.",owner);
}
