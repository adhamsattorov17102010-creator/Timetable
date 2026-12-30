#pragma once
#include <mbedtls/gcm.h>
#include <mbedtls/base64.h>
#ifdef _WIN32
#include <winhttp.h>
#else
#include <curl/curl.h>
#include <openssl/rand.h>
#endif

namespace mobile {
namespace wire {
constexpr size_t limit=1400000;
static const string aad="Timetable/snapshot/v1/"+edition;
const string relayHost="timetable-sync-26.osmo-3693.chatgpt.site";
bool bytes(unsigned char* out,size_t count){
#ifdef _WIN32
    return BCryptGenRandom(nullptr,out,(ULONG)count,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0;
#else
    return RAND_bytes(out,(int)count)==1;
#endif
}
string secret(){unsigned char b[32];return bytes(b,32)?hex(b,32):"";}
struct AES {
    mbedtls_gcm_context ctx;
    AES(){mbedtls_gcm_init(&ctx);}
    ~AES(){mbedtls_gcm_free(&ctx);}
    bool setKey(const string& key){
        auto k=unpack(key);return k.size()==32&&mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,k.data(),256)==0;
    }
};
string seal(const string& key,const string& plain){
    if(plain.empty()||plain.size()>1049900)return {};
    AES box;vector<unsigned char> blob(plain.size()+28),encoded(blob.size()*4/3+12);size_t n=0;
    if(!box.setKey(key)||!bytes(blob.data(),12))return {};
    if(mbedtls_gcm_crypt_and_tag(&box.ctx,MBEDTLS_GCM_ENCRYPT,plain.size(),blob.data(),12,
       (const unsigned char*)aad.data(),aad.size(),(const unsigned char*)plain.data(),blob.data()+12,16,blob.data()+12+plain.size()))return {};
    if(mbedtls_base64_encode(encoded.data(),encoded.size(),&n,blob.data(),blob.size()))return {};
    return string((const char*)encoded.data(),n);
}
string openBox(const string& key,const string& encoded){
    if(encoded.size()>limit)return {};
    AES box;vector<unsigned char> blob(encoded.size());size_t n=0;
    if(!box.setKey(key)||mbedtls_base64_decode(blob.data(),blob.size(),&n,(const unsigned char*)encoded.data(),encoded.size())||n<29)return {};
    string plain(n-28,' ');
    if(mbedtls_gcm_auth_decrypt(&box.ctx,n-28,blob.data(),12,(const unsigned char*)aad.data(),aad.size(),blob.data()+n-16,16,blob.data()+12,(unsigned char*)plain.data()))return {};
    return plain;
}
#ifdef _WIN32
struct InternetHandle{
    HINTERNET h;
    explicit InternetHandle(HINTERNET v):h(v){}
    ~InternetHandle(){if(h)WinHttpCloseHandle(h);}
};
string sendRequest(const string& body,bool pairing=false){
    InternetHandle session(WinHttpOpen(L"Timetable/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
    if(!session.h||!WinHttpSetTimeouts(session.h,12000,14000,18000,23000))return {};
    wstring host(relayHost.begin(),relayHost.end());
    InternetHandle conn(WinHttpConnect(session.h,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0));
    if(!conn.h)return {};
    InternetHandle req(WinHttpOpenRequest(conn.h,L"POST",pairing?L"/v1/pair":L"/v1/sync",nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH));
    DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if(!req.h||!WinHttpSetOption(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof redirects))return {};
    const wchar_t headers[]=L"Content-Type: application/json\r\nAccept: application/json\r\n";
    if(!WinHttpSendRequest(req.h,headers,(DWORD)-1L,(LPVOID)body.data(),(DWORD)body.size(),(DWORD)body.size(),0)||!WinHttpReceiveResponse(req.h,nullptr))return {};
    DWORD status=0,size=sizeof status;
    if(!WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)||status!=200)return {};
    string out;
    while(out.size()<=limit+512){
        char buf[16384];DWORD n=0;
        if(!WinHttpReadData(req.h,buf,sizeof buf,&n))return {};
        if(!n)return out;
        out.append(buf,n);
    }
    return {};
}
#else
// Portable test build. Desktop releases use the Windows system HTTPS stack above.
size_t collect(char* ptr,size_t size,size_t count,void* ctx){
    auto& s=*reinterpret_cast<string*>(ctx);
    if(size*count+s.size()>limit+512)return 0;
    s.append(ptr,size*count);return size*count;
}
string sendRequest(const string& body,bool pairing=false){
    string result,url="https://"+relayHost+(pairing?"/v1/pair":"/v1/sync");
    CURL* ch=curl_easy_init();if(!ch)return {};
    auto* headers=curl_slist_append(nullptr,"Content-Type: application/json");
    curl_easy_setopt(ch,CURLOPT_URL,url.c_str());
    if(auto* path=std::getenv("SSL_CERT_FILE"))curl_easy_setopt(ch,CURLOPT_CAINFO,path);
    curl_easy_setopt(ch,CURLOPT_HTTPHEADER,headers);curl_easy_setopt(ch,CURLOPT_TIMEOUT,32L);
    curl_easy_setopt(ch,CURLOPT_POSTFIELDS,body.c_str());curl_easy_setopt(ch,CURLOPT_WRITEFUNCTION,collect);
    curl_easy_setopt(ch,CURLOPT_WRITEDATA,&result);curl_easy_setopt(ch,CURLOPT_NOSIGNAL,1L);
    auto code=curl_easy_perform(ch);long status=0;curl_easy_getinfo(ch,CURLINFO_RESPONSE_CODE,&status);
    curl_easy_cleanup(ch);curl_slist_free_all(headers);
    if(code!=CURLE_OK||status!=200)return {};
    return result;
}
#endif
}
}
