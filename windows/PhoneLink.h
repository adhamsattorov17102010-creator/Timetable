#pragma once
#include "MobileTLS.h"
#include "CloudTransport.h"
#include "Startup.h"
namespace mobile {
Json outcome(const char* s){return Json{{"state",s}};}
// Screen position, selected view and toolbar pin are local to each display.
Json share(Json p){
    if(!p.is_object())return Json();
    for(auto k:{"exportedAt","timetableFormat","viewWeek","appMode","activeTemplate","scheduleLayout","cellData","focusState","studyPlan"})p.erase(k);
    auto& prefs=p["prefs"];
    if(prefs.is_object())for(auto k:{"toolbarPinned","lastView","studyStart","studyHidden","studyLen"})prefs.erase(k);
    auto& sets=p["examState"];if(sets.is_object())sets.erase("activeId");
    return p;
}
string version(const Json& p){return digest(jsonText(share(p)));}
Json withLocal(Json p,const Json& local){
    if(!p.is_object()||!get(p,"prefs").is_object()||!get(p,"examState").is_object())return Json();
    for(auto k:{"appMode","viewWeek","activeTemplate"})if(local.contains(k))p[k]=local[k];
    for(auto k:{"toolbarPinned","lastView"}){
        if(get(local,"prefs").contains(k))p["prefs"][k]=local["prefs"][k];else p["prefs"].erase(k);
    }
    string active=field(get(local,"examState"),"activeId");
    if(!get(p["examState"],"sets").is_array()||p["examState"]["sets"].empty())return Json();
    p["examState"]["activeId"]=field(p["examState"]["sets"][0],"id");
    for(const auto& x:p["examState"]["sets"])if(field(x,"id")==active)p["examState"]["activeId"]=active;
    p["cellData"]=get(get(p,"templateA"),"cellData");p["scheduleLayout"]=get(get(p,"templateA"),"scheduleLayout");
    return p;
}
// A conflict never chooses a writer based on clocks. Only merge independent changes.
bool merge(const Json& base,const Json& pc,const Json& phone,Json& out,int depth=0){
    if(depth>32)return false;
    if(pc==phone||base==phone){out=pc;return true;}
    if(base==pc){out=phone;return true;}
    if(pc.is_array()&&phone.is_array()&&base.is_array()&&base.size()==pc.size()&&base.size()==phone.size()){
        out=Json::array();
        for(size_t i=0;i<base.size();i++){
            if(base[i].is_object()&&base[i].contains("id")&&(field(base[i],"id")!=field(pc[i],"id")||field(base[i],"id")!=field(phone[i],"id")))return false;
            Json value;if(!merge(base[i],pc[i],phone[i],value,depth+1))return false;
            out.push_back(std::move(value));
        }
        return true;
    }
    if(!base.is_object()||!pc.is_object()||!phone.is_object())return false;
    out=Json::object();set<string> keys;
    for(auto source:{&base,&pc,&phone})for(auto i=source->begin();i!=source->end();i++)keys.insert(i.key());
    for(const auto& key:keys){
        bool b=base.contains(key),l=pc.contains(key),r=phone.contains(key);
        if(!l&&!r)continue;
        if(!b){
            if(l&&r&&pc[key]!=phone[key])return false;
            out[key]=l?pc[key]:phone[key];continue;
        }
        if(!l||!r){if((l?pc[key]:phone[key])!=base[key])return false;continue;}
        Json value;
        if(!merge(base[key],pc[key],phone[key],value,depth+1))return false;
        out[key]=std::move(value);
    }return true;
}
Json counts(const Json& p){
    int n=0,e=0;
    for(auto &row:get(get(p,"templateA"),"scheduleLayout"))for(auto &cell:get(row,"cells"))if(!field(cell,"name").empty())++n;
    for(auto &entry:get(get(p,"examState"),"sets"))e+=(int)get(entry,"cells").size();
    return Json{{"lessons",n},{"exams",e}};
}
using Writer=std::function<bool(const Json&,School&&)>;
Json exchangeData(const Json& input,const Json& current,Writer write){
    if(!fullProfile(current))return outcome("inactive");
    string hash=version(current),base=field(input,"base"),decision=field(input,"use");
    if(hash.empty())return outcome("invalid");
    if(get(input,"fallback")==true&&fullProfile(get(input,"ancestor")))base=version(input["ancestor"]);
    auto review=[&](){return Json{{"state","review"},{"revision",hash},{"pc",counts(current)},{"otherData",current}};};
    auto give=[&](bool apply){return Json{{"state","ok"},{"revision",hash},{"data",current},{"apply",apply}};};
    if(!decision.empty()&&field(input,"expected")!=hash)return review();
    if(decision=="pc")return give(true);
    if(!input.contains("data")){
        if(base.empty())return review();
        return base==hash?outcome("same"):give(true);
    }
    const auto& phone=input["data"];
    if(!fullProfile(phone)||!get(phone,"templateA").is_object())return outcome("invalid");
    const string mobileHash=version(phone);
    if(hash==mobileHash)return give(false);
    Json result=phone;
    if(base!=hash&&decision!="phone"){
        const auto& ancestor=get(input,"ancestor");
        if(base.empty()||!fullProfile(ancestor)||version(ancestor)!=base)return review();
        Json merged;
        if(!merge(share(ancestor),share(current),share(phone),merged))return review();
        result=std::move(merged);
        if(phone.contains("exportedAt"))result["exportedAt"]=phone["exportedAt"];
    }
    result=withLocal(std::move(result),current);
    if(!fullProfile(result)||!get(result,"templateA").is_object()||jsonText(result).size()>maxJSON/3)return outcome("invalid");
    const auto newHash=version(result);
    if(hash==newHash)return give(true);
    School school;
    if(!parsePlanner(result,school).empty())return outcome("invalid");
    if(!write(result,std::move(school)))return outcome("saveFailed");
    return Json{{"state","ok"},{"revision",newHash},{"data",result},{"apply",newHash!=mobileHash}};
}
bool safeDepth(const string& text){
    int depth=0;bool q=false;
    for(size_t i=0;i<text.size();i++){
        char c=text[i];if(q&&c=='\\'){++i;continue;}
        if(c=='"'){q=!q;continue;}if(q)continue;
        if((c=='{'||c=='[')&&++depth>42)return false;
        if((c=='}'||c==']')&&--depth<0)return false;
    }
    return !q&&depth==0;
}
}
#include "Internet.h"
#include "Invitation.h"
namespace mobile {
struct Link{
    Cloud cloud;
    Invitation invitation;
    bool remoteOnly()const{return get(config,"remoteOnly")==true&&config.contains("cloud");}
    bool startupFail=false;
    using Save=std::function<bool(const Json&)>;
    std::unique_ptr<SecureServer> tls;
    Json config;
    Save store;
    std::thread runner;
    std::mutex guard;
    std::condition_variable signal;
    bool posted=false,replied=false;
    string request,reply;
    std::atomic<bool> closing{false},failed{false},pairMode{false},bound{false};
    Time until{},last{},hold{};
    string pending,code,peer;
    vector<string> ips;
    bool linked()const{return !peer.empty()||remoteOnly();}
    bool accepting()const{return Clock::now()<until;}
    ~Link(){shutdown();}
    void shutdown(){
        if(!runner.joinable())return;
        closing=true;signal.notify_all();runner.join();
        closing=failed=pairMode=bound=false;
        posted=replied=false;request.clear();reply.clear();
    }
    Socket bindTo(int kind){
        auto socketFd=socket(AF_INET,kind,0);
        if(socketFd==invalid)return invalid;
        sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(port);
#ifdef LOCAL_INTEGRATION_TEST
        a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
#else
        a.sin_addr.s_addr=htonl(INADDR_ANY);
#endif
        int on=1;
#ifdef _WIN32
        setsockopt(socketFd,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(const char*)&on,sizeof on);
#else
        setsockopt(socketFd,SOL_SOCKET,SO_REUSEADDR,&on,sizeof on);
#endif
        if(bind(socketFd,(sockaddr*)&a,sizeof a)!=0||(kind==SOCK_STREAM&&listen(socketFd,5)!=0)){drop(socketFd);return invalid;}
        return socketFd;
    }
    void loop(){
        auto tcp=bindTo(SOCK_STREAM);
        if(tcp==invalid){failed=true;return;}
        auto udp=bindTo(SOCK_DGRAM);
        bound=true;
        while(!closing){
            fd_set fds;FD_ZERO(&fds);FD_SET(tcp,&fds);if(udp!=invalid)FD_SET(udp,&fds);
            timeval tv{0,160000};
            if(select((int)(udp==invalid?tcp:std::max(tcp,udp))+1,&fds,nullptr,nullptr,&tv)<=0)continue;
            sockaddr_in r{};
#ifdef _WIN32
            int len=sizeof r;
#else
            socklen_t len=sizeof r;
#endif
            if(udp!=invalid&&FD_ISSET(udp,&fds)){
                char q[210];int n=recvfrom(udp,q,sizeof q,0,(sockaddr*)&r,&len);
                if(n>0&&privateIP(r)){
                    string ask(q,n);
                    if((pairMode&&ask==hello+"find")||ask==hello+"find/"+tls->pin){
                        const string answer=hello+"here/"+tls->pin;
                        sendto(udp,answer.data(),(int)answer.size(),0,(sockaddr*)&r,len);
                    }
                }
            }
            if(!FD_ISSET(tcp,&fds))continue;
            len=sizeof r;auto client=accept(tcp,(sockaddr*)&r,&len);if(client==invalid)continue;
            if(!privateIP(r)){drop(client);continue;}
            Channel channel(client);string body;
            if(!channel.open(*tls,body)||!safeDepth(body))continue;
            string output;
            {
                std::unique_lock<std::mutex> lock(guard);
                request=std::move(body);posted=true;replied=false;
                signal.wait_for(lock,std::chrono::seconds(6),[this]{return replied||closing;});
                if(closing)break;
                if(!replied){posted=false;continue;}
                output=std::move(reply);
            }
            channel.reply(output);
        }
        drop(tcp);if(udp!=invalid)drop(udp);bound=false;
    }
    bool start(){
        if(runner.joinable()&&!failed)return true;
        shutdown();failed=false;
        if(!tls){
            tls.reset(new SecureServer);
            Json identity=get(config,"identity");
            if(!tls->setup(identity)){failed=true;tls.reset();return false;}
            config["identity"]=identity;
            if(!store(config)){tls.reset();failed=true;return false;}
        }
        ips=addresses();runner=std::thread(&Link::loop,this);
        return true;
    }
    void initialize(const Json& settings,Save save){
        store=std::move(save);
        config=settings.is_object()?settings:Json::object();
        peer=field(config,"peer");if(!validHex(peer,64))peer.clear();
        if(remoteOnly())psa_crypto_init();if(!peer.empty())start();
    }
    void endPair(){pending.clear();code.clear();until=Time{};pairMode=false;}
    bool setPeer(const string& p){
        Json next=config;next.erase("remoteOnly");next["peer"]=p;if(p.empty()){next.erase("cloud");cloud.reset();}
        if(!store(next))return false;
        config=std::move(next);peer=p;endPair();last=Time{};
        return true;
    }
    void action(const string& cmd){
        if(cmd=="startupOn"||cmd=="startupOff"){startupFail=!login(cmd=="startupOn");return;}
        if(cmd=="remoteOpen"&&!config.contains("cloud")&&!accepting()){invitation.open();return;}
        if(cmd=="remoteStop"){invitation.stop();return;}
        if(cmd=="remoteAllow"){invitation.approve();return;}
        if(invitation.active()&&cmd!="editing"&&cmd!="idle")return;
        if(cmd=="cloudOn"&&linked()){cloud.begin(config,store);return;}
        if(cmd=="cloudOff"){cloud.close(config,store);return;}
        if(cmd=="cloudNow"){cloud.wake();return;}
        if(cmd.rfind("cloudMerge:",0)==0&&cmd.size()<maxJSON&&safeDepth(cmd.substr(11))){
            auto pick=parseJSON(cmd.substr(11));
            if(!cloud.reviewTag.empty()&&field(pick,"revision")==cloud.reviewTag)cloud.picked=get(pick,"resolution");
            return;
        }
        if(cmd=="cloudPC"||cmd=="cloudRemote"){cloud.choice=cmd;return;}
        if(cmd=="editing"){hold=Clock::now()+std::chrono::seconds(5);return;}
        if(cmd=="idle"){hold=Time{};return;}
        if(cmd=="pair"&&!linked()){
            if(!start())return;
            pending.clear();code.clear();until=Clock::now()+std::chrono::minutes(3);pairMode=true;
        }else if(cmd=="approve"&&accepting()&&!pending.empty()){
            if(!setPeer(pending))failed=true;
        }else if(cmd=="stop"||cmd=="reject"){endPair();}
        else if(cmd=="remove"&&!config.contains("cloud")){if(!setPeer(""))failed=true;}
        else if(cmd=="retry"&&linked())start();
    }
    Json status(){
        Json s=outcome(failed?"failed":(accepting()?(!pending.empty()?"compare":bound?"pairing":"starting"):linked()?"linked":"off"));
        if(linked()||accepting())s["addresses"]=ips;
        s["linked"]=linked();s["cloud"]=cloud.status(config);s["startup"]=atLogin();s["startupError"]=startupFail;
        if(accepting()){
            s["seconds"]=std::max(0,(int)std::chrono::duration_cast<std::chrono::seconds>(until-Clock::now()).count());
            if(!pending.empty())s["code"]=code;
        }
        if(linked())s["recent"]=Clock::now()-last<std::chrono::seconds(19);
        if(remoteOnly()){
            s["cloud"]["remote"]=true;
            s["cloud"]["active"]=config["cloud"].contains("tag");
        }
        invitation.show(s);
        return s;
    }
    Json handle(const Json& in,const Json& current,Writer write){
        string token=field(in,"token"),op=field(in,"op");
        if(!validHex(token,64)||field(in,"edition")!=edition)return outcome("denied");
        const string id=digest(token);
        if(id.empty())return outcome("denied");
        if(op=="unlink"&&accepting()&&!linked()&&pending==id){
            pending.clear();code.clear();return outcome("off");
        }
        if(op=="pair"&&accepting()&&!linked()){
            if(!pending.empty()&&pending!=id)return outcome("busy");
            pending=id;code=upper(digest(hello+tls->pin+"/"+token).substr(0,12));
            return outcome("compare");
        }
        if(!linked()||id!=peer)return outcome("denied");
        if(op=="unlink"&&config.contains("cloud"))return outcome("online");
        if(op=="unlink")return outcome(setPeer("")?"off":"saveFailed");
        if(op=="pair")return outcome("accepted");
        if(op!="sync")return outcome("denied");
        last=Clock::now();
        if(Clock::now()<hold&&in.contains("data"))return outcome("editing");
        Json reply=exchangeData(in,current,write);
        cloud.offer(reply,in,current,config,store);
        return reply;
    }
    void tick(const Json& current,Writer write){
        if(pairMode&&!accepting())endPair();
        if(invitation.tick(config,store)){
            cloud.reset();peer.clear();endPair();shutdown();failed=false;
            // New internet invitations also provision a pinned direct route. Only its digest is used for local authentication.
            if(remoteOnly()&&start()){
                string secret=wire::secret();
                if(!secret.empty()){
                    Json candidate=config;candidate["peer"]=digest(secret);
                    candidate["cloud"]["direct"]=Json{{"pin",tls->pin},{"token",secret}};
                    if(store(candidate)){config=std::move(candidate);peer=field(config,"peer");}
                }
            }
        }
        if(linked())cloud.tick(config,store,current,write,Clock::now()<hold);
        if(get(config,"remoteOnly")==true&&!config.contains("cloud")&&!peer.empty()){setPeer("");shutdown();}
        bool finish=false;
        {
            std::unique_lock<std::mutex> lock(guard);
            if(posted){
                posted=false;
                if(request.size()>(linked()?maxJSON:1024))reply=jsonText(outcome("invalid"));
                else reply=jsonText(handle(parseJSON(request),current,write));
                request.clear();replied=true;signal.notify_one();
            }else finish=!linked()&&!accepting()&&runner.joinable()&&!failed;
        }
        if(finish)shutdown();
    }
};
}
