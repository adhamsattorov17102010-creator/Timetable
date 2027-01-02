#pragma once
#include "layout.h"
#include <chrono>
#include "pairing.h"
#ifdef _WIN32
#include <winsock2.h>
#include <bcrypt.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <random>
#define UI OPENSSL_TEST_UI
#include <openssl/hmac.h>
#undef UI
#endif

// A loopback-only connection between the embedded web planner and its owner.
// The widget pumps nonblocking I/O on its own thread. There is no file serving.
namespace desktop {
#ifdef _WIN32
using Socket=SOCKET;
const Socket invalid=INVALID_SOCKET;
void drop(Socket s){if(s!=invalid)closesocket(s);}
bool nonblock(Socket s){u_long on=1;return ioctlsocket(s,FIONBIO,&on)==0;}
bool pending(){return WSAGetLastError()==WSAEWOULDBLOCK;}
#else
using Socket=int;
const Socket invalid=-1;
void drop(Socket s){if(s!=invalid)close(s);}
bool nonblock(Socket s){return fcntl(s,F_SETFL,O_NONBLOCK)==0;}
bool pending(){return errno==EAGAIN||errno==EWOULDBLOCK;}
#endif
using Clock=std::chrono::steady_clock;
constexpr size_t limit=16*1024*1024;
string jsonText(const Json& v){return v.dump(-1,' ',false,Json::error_handler_t::replace);}
string render(const string& page,Json profile,int rev,View mode){
    const string begin="<script id=\"embedded-timetable-state\">";
    auto i=page.find(begin),j=page.find("</script>",i);
    if(i==string::npos||j==string::npos)return {};
    i+=begin.size();
    if(mode!=View::Auto)profile["appMode"]=viewName(mode);
    string data=jsonText(profile),escaped;
    escaped.reserve(data.size());
    for(char c:data)if(c=='<')escaped+="\\u003c";else escaped+=c;
    return page.substr(0,i)+"window.__EMBEDDED_TT_STATE__ = "+escaped+
           ";window.__TT_DESKTOP__={revision:"+to_string(rev)+",view:'"+viewName(mode)+"'};"+page.substr(j);
}
// Browser and widget verify the personal pair before exchanging planner data.
// Per-run keys are independent of the local browser page's address.
string mac(const string& message){
    unsigned char digest[32]={};
#ifdef _WIN32
    BCRYPT_ALG_HANDLE alg=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)<0)return {};
    BCRYPT_HASH_HANDLE hash=nullptr;
    bool ok=BCryptCreateHash(alg,&hash,nullptr,0,(PUCHAR)pairedKey,sizeof pairedKey-1,0)>=0&&
        BCryptHashData(hash,(PUCHAR)message.data(),(ULONG)message.size(),0)>=0&&
        BCryptFinishHash(hash,digest,sizeof digest,0)>=0;
    if(hash)BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg,0);
    if(!ok)return {};
#else
    unsigned int size=0;
    if(!HMAC(EVP_sha256(),pairedKey,sizeof pairedKey-1,(const unsigned char*)message.data(),message.size(),digest,&size)||size!=32)return {};
#endif
    string value;
    for(auto v:digest){value+="0123456789abcdef"[v>>4];value+="0123456789abcdef"[v&15];}
    return value;
}
struct Client{
    bool direct=false;
    Socket s=invalid;string in,out;size_t sent=0,body=0,expected=0;string route;
    Clock::time_point created;
    void clear(){drop(s);*this=Client{};}
    void reply(int status,const string& data="",bool html=false,bool asset=false){
        out=string("HTTP/1.1 ")+to_string(status)+(status==200?" OK":" Error")+
            "\r\nContent-Type: "+(html?"text/html; charset=utf-8":asset?"text/plain; charset=utf-8":"application/json; charset=utf-8")+
            "\r\nContent-Length: "+to_string(data.size())+
            "\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff"
            "\r\nX-Frame-Options: DENY"+
            (direct?"\r\nAccess-Control-Allow-Origin: null\r\nAccess-Control-Allow-Methods: GET, POST, OPTIONS\r\nAccess-Control-Allow-Headers: Content-Type, X-Timetable\r\nAccess-Control-Allow-Private-Network: true\r\nAccess-Control-Max-Age: 300\r\nVary: Origin":"\r\nCross-Origin-Resource-Policy: same-origin")+
            "\r\nContent-Security-Policy: default-src 'none'; script-src 'unsafe-inline' 'unsafe-eval'; style-src 'unsafe-inline'; font-src data:; img-src data: blob:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'"
            "\r\nConnection: close\r\n\r\n"+data;
        in.clear();
    }
    bool headers(const string& host,const string& prefix,const string& salt,const string& channel){
        auto end=in.find("\r\n\r\n");
        if(end==string::npos){if(in.size()>16384)reply(400);return false;}
        if(end>16384){reply(400);return false;}
        size_t pos=in.find("\r\n");
        string req=in.substr(0,pos);
        map<string,string> h;
        while(pos<end){
            size_t next=in.find("\r\n",pos+2);
            string header=in.substr(pos+2,next-pos-2);pos=next;
            auto mid=header.find(':');
            if(mid==string::npos){reply(400);return false;}
            auto name=upper(trim(header.substr(0,mid)));
            if(h.count(name)){reply(400);return false;}
            h[name]=trim(header.substr(mid+1));
        }
        if(h["HOST"]!=host||h.count("TRANSFER-ENCODING")){reply(403);return false;}
        const bool localFile=h.count("ORIGIN")&&h["ORIGIN"]=="null";
        if(h.count("ORIGIN")&&!localFile&&h["ORIGIN"]!="http://"+host){reply(403);return false;}
        if(localFile){
            const string hello="/timetable-release1/connect/";
            const auto space=req.find(' '),tail=req.rfind(' ');
            if(space==string::npos||tail<=space||req.substr(tail)!=" HTTP/1.1"){reply(400);return false;}
            string path=req.substr(space+1,tail-space-1);
            bool probe=path.compare(0,hello.size(),hello)==0&&path.size()==hello.size()+32;
            if(salt.empty()||channel.empty()||(!probe&&path!=channel+"state"&&path!=channel+"data"&&path!=channel+"save")){reply(403);return false;}
            direct=true;
            if(req.compare(0,8,"OPTIONS ")==0){reply(200,"{}");return false;}
            if(probe&&req.compare(0,4,"GET ")==0){
                string nonce=path.substr(hello.size());
                if(nonce.find_first_not_of("0123456789abcdef")!=string::npos){reply(400);return false;}
                reply(200,jsonText(Json{{"salt",salt},{"proof",mac("widget:"+nonce+":"+salt)}}));return false;
            }
        }
        const string& path=direct?channel:prefix;
        if(!direct&&req=="GET "+prefix+" HTTP/1.1")route="page";
        else if(!direct&&req=="GET "+prefix+"tool-excel HTTP/1.1")route="excel";
        else if(!direct&&req=="GET "+prefix+"tool-capture HTTP/1.1")route="capture";
        else if(!direct&&req=="GET "+prefix+"tool-fonts HTTP/1.1")route="fonts";
        else if(req=="GET "+path+"state HTTP/1.1")route="state";
        else if(req=="GET "+path+"data HTTP/1.1")route="data";
        else if(req=="POST "+path+"save HTTP/1.1"&&(direct||h["ORIGIN"]=="http://"+host)&&
            h["CONTENT-TYPE"]=="application/json"&&h["X-TIMETABLE"]=="planner"){
            route="save";
            auto& digits=h["CONTENT-LENGTH"];
            if(digits.empty()||digits.size()>8){reply(400);return false;}
            for(char c:digits){if(!numeric(c)){reply(400);return false;}expected=expected*10+c-'0';}
            if(expected>limit){reply(413);return false;}
        }else{reply(404);return false;}
        body=end+4;return true;
    }
};
struct Server{
    Socket listener=invalid;string host,prefix,salt,channel;Client clients[5];
#ifdef _WIN32
    HWND messages=nullptr;
    static constexpr UINT WAKE=WM_APP+198;
    void notify(HWND target){
        messages=target;
        if(listener!=invalid)WSAAsyncSelect(listener,target,WAKE,FD_ACCEPT);
    }
#endif
    string url()const{return "http://"+host+prefix;}
    void closeAll(){
        for(auto& c:clients)c.clear();
        drop(listener);listener=invalid;
    }
    bool rotate(){
        unsigned char key[24];
#ifdef _WIN32
        static bool ready=[](){WSADATA w{};return WSAStartup(MAKEWORD(2,2),&w)==0;}();
        if(!ready||BCryptGenRandom(nullptr,key,sizeof key,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return false;
#else
        std::random_device rd;for(auto& n:key)n=rd();
#endif
        prefix="/";
        for(auto v:key){prefix+="0123456789abcdef"[v>>4];prefix+="0123456789abcdef"[v&15];}
        prefix+="/";
        salt=mac("session:"+prefix);
        string k=mac("browser:"+salt);
        channel=k.empty()?"":"/sync/"+k+"/";
        return !channel.empty()&&!salt.empty();
    }
    bool start(){
        if(listener!=invalid)return true;
        if(!rotate())return false;
        listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(listener==invalid)return false;
        sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=0;
#ifdef _WIN32
        int len=sizeof addr;int yes=1;
        setsockopt(listener,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(const char*)&yes,sizeof yes);
#else
        socklen_t len=sizeof addr;int yes=1;
        setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
#endif
        // The previous session may still be releasing its port after a quick restart.
        bool bound=false;
        for(int port:{37289,37290,37291}){
            addr.sin_port=htons((unsigned short)port);
            if(bind(listener,(sockaddr*)&addr,sizeof addr)==0){bound=true;break;}
        }
        if(!nonblock(listener)||!bound||
           getsockname(listener,(sockaddr*)&addr,&len)!=0||listen(listener,5)!=0){closeAll();return false;}
        host="127.0.0.1:"+to_string(ntohs(addr.sin_port));return true;
    }
    template<class F>void pump(F respond){
        if(listener==invalid)return;
        for(auto& c:clients)if(c.s==invalid){
            Socket socketIn=accept(listener,nullptr,nullptr);
            if(socketIn==invalid)break;
            if(nonblock(socketIn)){
                c.s=socketIn;c.created=Clock::now();
#ifdef _WIN32
                if(messages)WSAAsyncSelect(c.s,messages,WAKE,FD_READ|FD_WRITE|FD_CLOSE);
#endif
            }
            else drop(socketIn);
        }
        for(auto& c:clients){
            if(c.s==invalid)continue;
            if(Clock::now()-c.created>std::chrono::seconds(20)){c.clear();continue;}
            if(c.out.empty()){
                for(int attempt=0;attempt<32;attempt++){
                    char buf[32768];int n=recv(c.s,buf,sizeof buf,0);
                    if(n<=0){if(n==0||!pending())c.clear();break;}
                    c.in.append(buf,n);
                    if(!c.body&&!c.headers(host,prefix,salt,channel)){if(!c.out.empty())break;continue;}
                    if(c.in.size()>=c.body+c.expected){
                        if(c.in.size()!=c.body+c.expected)c.reply(400);
                        else respond(c,c.in.substr(c.body));
                        break;
                    }
                }
            }
            if(c.s==invalid||c.out.empty())continue;
            for(int pass=0;pass<16;pass++){
                int n=send(c.s,c.out.data()+c.sent,(int)std::min<size_t>(c.out.size()-c.sent,131072),0);
                if(n<=0){if(!n||!pending())c.clear();break;}
                c.sent+=n;
                if(c.sent==c.out.size()){c.clear();break;}
            }
        }
    }
};
struct Session{
    // The full document stays portable. The app serves its optional tools
    // only under this session's private page prefix, never over device sync.
    map<string,string> tools;
    void prepare(string& html){
        if(!tools.empty()||html.empty())return;
        auto take=[&](const string& id,const string& key,const string& endTag){
            size_t tag=html.find("id=\""+id+"\"");
            if(tag==string::npos)return;
            size_t start=html.find('>',tag);if(start==string::npos)return;
            size_t end=html.find(endTag,++start);if(end==string::npos||end==start)return;
            tools[key]=html.substr(start,end-start);
            html.erase(start,end-start);
        };
        take("twExcel","excel","</script>");
        take("timetable-image-export-runtime","capture","</script>");
        take("ttExtraFonts","fonts","</style>");
    }
    int revision=1;
    Json state(View v)const{return Json{{"revision",revision},{"view",viewName(v)}};}
    template<class F>void request(Client& c,const string& data,string& html,const Json& profile,View& view,F write,bool choose=false){
        if(c.route=="page"){prepare(html);c.reply(200,render(html,profile,revision,view),true);return;}
        if(!c.direct){
            auto a=tools.find(c.route);
            if(a!=tools.end()){c.reply(200,a->second,false,true);return;}
        }
        if(c.route=="state"||c.route=="data"){
            Json output=state(view);
            if(c.direct||c.route=="data"){
                output["choose"]=choose;
                if(c.route=="data")output["profile"]=fullProfile(profile)?profile:Json(nullptr);
            }
            c.reply(200,jsonText(output));return;
        }
        auto msg=parseJSON(data);
        if(!msg.is_object()||!fullProfile(get(msg,"profile"))){c.reply(400);return;}
        if(choose&&(!c.direct||!flagValue(msg,"confirm"))){c.reply(409);return;}
        if(integer(msg,"revision")!=revision){c.reply(409);return;}
        School candidate;auto& next=msg["profile"];
        View choice=readView(field(msg,"pick"));
        View nextView=(choice==View::Auto?view:choice);
        if(nextView!=View::Auto)next["appMode"]=viewName(nextView);
        auto failure=parsePlanner(next,candidate);
        if(!failure.empty()){c.reply(422,jsonText(Json{{"error",failure}}));return;}
        if(!write(next,std::move(candidate),nextView)){c.reply(507);return;}
        view=nextView;++revision;c.reply(200,jsonText(state(view)));
    }
};
}
