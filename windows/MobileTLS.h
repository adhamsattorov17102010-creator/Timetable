#pragma once
#include "desktop.h"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <chrono>
#include <memory>
#include <cstring>
#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/time.h>
#endif
#include <mbedtls/entropy.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/ssl.h>
#include <mbedtls/sha256.h>
#include <mbedtls/error.h>
#include <psa/crypto.h>
namespace mobile {
using desktop::Socket;
using desktop::invalid;
using desktop::drop;
using desktop::jsonText;
using desktop::Clock;
constexpr int port=38421;
const string edition="public";
static const string hello="timetable.lan.v1/"+edition+"/";
constexpr size_t maxJSON=12*1024*1024;
using Time=Clock::time_point;
string hex(const unsigned char *data,size_t n){
    string out;out.reserve(n*2);
    for(size_t i=0;i<n;i++){out+="0123456789abcdef"[data[i]>>4];out+="0123456789abcdef"[data[i]&15];}
    return out;
}
bool validHex(const string& s,size_t len){return s.size()==len&&s.find_first_not_of("0123456789abcdef")==string::npos;}
vector<unsigned char> unpack(const string& s){
    vector<unsigned char> b;
    if(s.size()>12582912||s.size()%2||!validHex(s,s.size()))return b;
    auto val=[](char c){return c>='a'?c-'a'+10:c-'0';};
    for(size_t i=0;i<s.size();i+=2)b.push_back(16*val(s[i])+val(s[i+1]));
    return b;
}
string digest(const string& s){
    unsigned char hash[32];
    if(mbedtls_sha256((const unsigned char*)s.data(),s.size(),hash,0)!=0)return {};
    return hex(hash,sizeof hash);
}
bool privateIP(const sockaddr_in& r){
    auto a=ntohl(r.sin_addr.s_addr);
#ifdef LOCAL_INTEGRATION_TEST
    if((a>>24)==127)return true;
#endif
    return (a>>24)==10||(a>>20)==0xac1||(a>>16)==0xc0a8||(a>>16)==0xa9fe;
}
vector<string> addresses(){
    char host[256]={};addrinfo *items=nullptr,hints{};
    hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;
    vector<string> out;
    if(!gethostname(host,sizeof host-1)&&getaddrinfo(host,nullptr,&hints,&items)==0){
        for(auto item=items;item;item=item->ai_next){
            auto& ip=*reinterpret_cast<sockaddr_in*>(item->ai_addr);char buf[48]={};
            if(privateIP(ip)&&inet_ntop(AF_INET,&ip.sin_addr,buf,sizeof buf))out.push_back(buf);
        }
        freeaddrinfo(items);
    }
    std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());
    return out;
}
struct SecureServer{
    mbedtls_entropy_context ent;
    mbedtls_ctr_drbg_context rng;
    mbedtls_ssl_config cfg;
    mbedtls_pk_context key;
    mbedtls_x509_crt cert;
    string pin;
    SecureServer(){
        mbedtls_entropy_init(&ent);mbedtls_ctr_drbg_init(&rng);
        mbedtls_ssl_config_init(&cfg);mbedtls_pk_init(&key);mbedtls_x509_crt_init(&cert);
    }
    ~SecureServer(){
        mbedtls_ssl_config_free(&cfg);mbedtls_pk_free(&key);mbedtls_x509_crt_free(&cert);
        mbedtls_ctr_drbg_free(&rng);mbedtls_entropy_free(&ent);
    }
    static int random(void *p,unsigned char *out,size_t len){return mbedtls_ctr_drbg_random(p,out,len);}
    bool makeIdentity(Json& identity){
        if(mbedtls_pk_setup(&key,mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY))!=0)return false;
        if(mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1,mbedtls_pk_ec(key),random,&rng)!=0)return false;
        unsigned char buf[2048],serial[16];
        int n=mbedtls_pk_write_key_der(&key,buf,sizeof buf);
        if(n<=0||random(&rng,serial,sizeof serial)!=0)return false;
        string priv=hex(buf+sizeof(buf)-n,n);serial[0]=(serial[0]&0x7f)|1;
        mbedtls_x509write_cert writer;mbedtls_x509write_crt_init(&writer);
        mbedtls_x509write_crt_set_version(&writer,MBEDTLS_X509_CRT_VERSION_3);
        mbedtls_x509write_crt_set_md_alg(&writer,MBEDTLS_MD_SHA256);
        mbedtls_x509write_crt_set_subject_key(&writer,&key);mbedtls_x509write_crt_set_issuer_key(&writer,&key);
        const char* dn="CN=Timetable Local";
        bool ok=!mbedtls_x509write_crt_set_issuer_name(&writer,dn)&&!mbedtls_x509write_crt_set_subject_name(&writer,dn)&&
          !mbedtls_x509write_crt_set_serial_raw(&writer,serial,sizeof serial)&&
          !mbedtls_x509write_crt_set_validity(&writer,"20240101000000","20491231000000")&&
          !mbedtls_x509write_crt_set_basic_constraints(&writer,0,-1)&&
          !mbedtls_x509write_crt_set_key_usage(&writer,MBEDTLS_X509_KU_DIGITAL_SIGNATURE);
        n=ok?mbedtls_x509write_crt_der(&writer,buf,sizeof buf,random,&rng):-1;
        mbedtls_x509write_crt_free(&writer);if(n<=0)return false;
        identity={{"cert",hex(buf+sizeof(buf)-n,n)},{"private",priv}};
        return true;
    }
    bool setup(Json& identity){
        if(psa_crypto_init()!=PSA_SUCCESS||mbedtls_ctr_drbg_seed(&rng,mbedtls_entropy_func,&ent,(const unsigned char*)hello.data(),hello.size()))return false;
        if(identity.empty()){if(!makeIdentity(identity))return false;}
        else{
            auto pk=unpack(field(identity,"private"));
            if(pk.empty()||mbedtls_pk_parse_key(&key,pk.data(),pk.size(),nullptr,0,random,&rng))return false;
        }
        auto der=unpack(field(identity,"cert"));
        if(der.empty()||mbedtls_x509_crt_parse_der(&cert,der.data(),der.size()))return false;
        pin=digest(string((char*)der.data(),der.size()));
        if(pin.empty()||mbedtls_ssl_config_defaults(&cfg,MBEDTLS_SSL_IS_SERVER,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT))return false;
        mbedtls_ssl_conf_rng(&cfg,random,&rng);
        mbedtls_ssl_conf_min_tls_version(&cfg,MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_max_tls_version(&cfg,MBEDTLS_SSL_VERSION_TLS1_2);
        static const int suites[]={MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,0};
        mbedtls_ssl_conf_ciphersuites(&cfg,suites);
        return !mbedtls_ssl_conf_own_cert(&cfg,&cert,&key);
    }
};
struct Channel{
    Socket s;mbedtls_ssl_context ctx;Time until;
    Channel(Socket sock):s(sock),until(Clock::now()+std::chrono::seconds(12)){
        mbedtls_ssl_init(&ctx);
#ifdef _WIN32
        DWORD ms=3500;
#else
        timeval ms{3,500000};
#endif
        setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(const char*)&ms,sizeof ms);
        setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(const char*)&ms,sizeof ms);
    }
    ~Channel(){mbedtls_ssl_free(&ctx);drop(s);}
    static int transmit(void* opaque,const unsigned char *data,size_t len){
        auto& c=*(Channel*)opaque;if(Clock::now()>c.until)return -1;
        int n=send(c.s,(const char*)data,(int)len,0);return n>0?n:-1;
    }
    static int receive(void* opaque,unsigned char *data,size_t len){
        auto& c=*(Channel*)opaque;if(Clock::now()>c.until)return -1;
        int n=recv(c.s,(char*)data,(int)len,0);return n>0?n:-1;
    }
    bool readData(void* bytes,size_t size){
        auto p=(unsigned char*)bytes;
        while(size){int n=mbedtls_ssl_read(&ctx,p,size);if(n<=0)return false;p+=n;size-=n;}return true;
    }
    bool writeData(const string& out){
        size_t pos=0;
        while(pos<out.size()){
            int n=mbedtls_ssl_write(&ctx,(unsigned char*)out.data()+pos,std::min<size_t>(out.size()-pos,8192));
            if(n<=0)return false;pos+=n;
        }return true;
    }
    bool open(SecureServer& service,string& input){
        if(mbedtls_ssl_setup(&ctx,&service.cfg))return false;
        mbedtls_ssl_set_bio(&ctx,this,transmit,receive,nullptr);
        if(mbedtls_ssl_handshake(&ctx)!=0)return false;
        uint32_t n=0;if(!readData(&n,sizeof n))return false;
        n=ntohl(n);if(!n||n>maxJSON)return false;
        input.resize(n);return readData(&input[0],n);
    }
    void reply(const string& data){
        uint32_t len=htonl((uint32_t)data.size());
        if(writeData(string((char*)&len,4))&&writeData(data))mbedtls_ssl_close_notify(&ctx);
    }
};
}
