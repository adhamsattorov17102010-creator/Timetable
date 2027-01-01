#pragma once
namespace mobile {
struct Cloud {
    using Save=std::function<bool(const Json&)>;
    struct Job {
        string op,tag,body,response; Json snapshot;
        std::atomic<bool> finished{false};
    };
    std::shared_ptr<Job> job;
    Time next{},scan{};
    string error,reviewTag,reviewVersion;
    Json remote,picked;
    bool refresh=false;
    long long last=0;
    void reset(){
        job.reset();next=scan=Time{};last=0;refresh=false;
        error.clear();reviewTag.clear();reviewVersion.clear();remote=Json();
    }
    bool save(Json& cfg,Save store,Json cloud){
        Json dest=cfg;
        if(cloud.is_object())dest["cloud"]=std::move(cloud);else dest.erase("cloud");
        if(!store(dest)){error="storage";return false;}
        cfg=std::move(dest);return true;
    }
    void wake(){next=scan=Time{};}
    void begin(Json& cfg,Save store){
        if(cfg.contains("cloud"))return;
        reset();const string access=wire::secret(),key=wire::secret();
        if(access.empty()||key.empty()){error="storage";return;}
        save(cfg,store,Json{{"access",access},{"key",key}});
    }
    static bool yes(const Json& obj,const char* key){return get(obj,key)==true;}
    Json status(const Json& cfg){
        if(!cfg.contains("cloud"))return Json{{"on",false},{"error",error}};
        const auto& c=cfg["cloud"];
        Json s={{"on",true},{"active",yes(c,"issued")},{"busy",(bool)job},{"last",last},{"error",error},
          {"closing",yes(c,"closing")},{"created",c.contains("tag")},{"review",!reviewTag.empty()}};
        if(!reviewTag.empty()){
            s["other"]=counts(remote);s["otherData"]=remote;s["revision"]=reviewTag;
            if(c.contains("ancestor"))s["ancestor"]=c["ancestor"];
        }
        return s;
    }
    void close(Json& cfg,Save store){
        if(!cfg.contains("cloud"))return;
        Json c=cfg["cloud"];c["closing"]=true;
        if(save(cfg,store,c)){reviewTag.clear();remote=Json();error.clear();wake();}
    }
    void offer(Json& result,const Json& in,const Json& current,Json& cfg,Save store){
        if(!yes(in,"internet")||!cfg.contains("cloud")||!reviewTag.empty())return;
        const string state=field(result,"state");
        if(state!="same"&&state!="ok")return;
        auto c=cfg["cloud"];
        if(yes(c,"closing")||!c.contains("tag")||field(c,"base")!=version(current))return;
        if(!yes(c,"issued")){c["issued"]=true;if(!save(cfg,store,c))return;}
        result["cloud"]=Json{{"access",c["access"]},{"key",c["key"]},{"tag",c["tag"]}};
    }
    void delay(const string& msg,int seconds=22){
        error=msg;next=scan=Clock::now()+std::chrono::seconds(seconds);
    }
    void contact(){
        last=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        error.clear();refresh=false;
        next=Clock::now()+std::chrono::seconds(16);scan=Time{};
    }
    void record(Json& cfg,Save store,const string& tag,const Json& snapshot){
        auto c=cfg["cloud"];c.erase("direct");c["tag"]=tag;c["base"]=version(snapshot);c["ancestor"]=snapshot;
        if(save(cfg,store,std::move(c))){contact();reviewTag.clear();reviewVersion.clear();remote=Json();}
        else delay("storage");
    }
    void queue(const Json& c,const string& op,const string& tag,const Json& data=Json()){
        Json msg={{"op",op},{"access",field(c,"access")},{"edition",edition},{"match",tag}};
        if(op=="create"||op=="put"){
            Json envelope=data;
            if(op=="create"&&c.contains("direct"))envelope["_pair2"]=c["direct"];
            string raw=jsonText(envelope);
            if(raw.size()>1049900){delay("tooBig",45);return;}
            string text=wire::seal(field(c,"key"),raw);
            if(text.empty()){delay("storage");return;}
            msg["value"]=std::move(text);
        }
        auto task=std::make_shared<Job>();task->op=op;task->tag=tag;task->snapshot=data;
        task->body=jsonText(msg);job=task;
        std::thread([task]{
            task->response=wire::sendRequest(task->body);task->body.clear();
            task->finished.store(true);
        }).detach();
    }
    void choose(bool pc,Json& cfg,Save store,const Json& current,Writer write){
        if(reviewTag.empty()||job||!cfg.contains("cloud"))return;
        if(version(current)!=reviewVersion){reviewTag.clear();refresh=true;wake();return;}
        if(pc){
            queue(cfg["cloud"],"put",reviewTag,current);reviewTag.clear();return;
        }
        Json req={{"data",remote},{"use","phone"},{"expected",reviewVersion}};
        Json reply=exchangeData(req,current,write);
        if(field(reply,"state")=="ok")record(cfg,store,reviewTag,remote);else delay("storage");
    }
    void finish(Json& cfg,Save store,const Json& current,Writer write){
        auto task=std::move(job);
        if(!safeDepth(task->response)){delay("offline");return;}
        Json r=parseJSON(task->response);
        string st=field(r,"state"),tag=field(r,"etag"),op=task->op;
        auto c=cfg["cloud"];
        if(st=="limit"){delay("limit",90);return;}
        if(st=="stale"){refresh=true;wake();return;}
        if(st=="removed"||st=="missing"){
            if(save(cfg,store,Json())){reset();if(!yes(c,"closing"))error="gone";}
            return;
        }
        if(st=="same"){contact();return;}
        if(st!="ok"||!validHex(tag,64)){delay("offline");return;}
        if(op=="create"||op=="put"){
            record(cfg,store,tag,task->snapshot);
            if(yes(c,"closing"))wake();
            return;
        }
        if(op!="get"){delay("offline");return;}
        auto sealed=field(r,"value");
        if(digest(sealed)!=tag){delay("invalid");return;}
        auto raw=wire::openBox(field(c,"key"),sealed);
        if(raw.empty()||!safeDepth(raw)){delay("invalid");return;}
        auto data=parseJSON(raw);if(data.is_object())data.erase("_pair2");
        if(!fullProfile(data)||!get(data,"templateA").is_object()){delay("invalid");return;}
        if(yes(c,"closing")){
            c["tag"]=tag;
            if(save(cfg,store,c)){refresh=false;wake();}
            return;
        }
        Json req={{"op","sync"},{"base",field(c,"base")},{"data",data}};
        if(c.contains("ancestor"))req["ancestor"]=c["ancestor"];
        Json reply=exchangeData(req,current,write);
        string state=field(reply,"state");
        if(state=="review"){
            contact();reviewTag=tag;remote=std::move(data);reviewVersion=version(current);return;
        }
        if(state!="ok"){delay(state=="saveFailed"?"storage":"invalid");return;}
        record(cfg,store,tag,data);
    }
    string choice;
    void tick(Json& cfg,Save store,const Json& current,Writer write,bool held){
        if(!cfg.contains("cloud")||!fullProfile(current))return;
        if(job){
            if(!job->finished.load()||(held&&job->op=="get"))return;
            finish(cfg,store,current,write);return;
        }
        if(picked.is_object()&&!held){
            Json selected=std::move(picked);picked=Json();
            if(!reviewTag.empty()&&version(current)==reviewVersion){
                Json req={{"data",selected},{"use","phone"},{"expected",reviewVersion}};
                Json reply=exchangeData(req,current,write);
                if(field(reply,"state")=="ok"){queue(cfg["cloud"],"put",reviewTag,selected);reviewTag.clear();}
                else delay("storage");
            }else {reviewTag.clear();refresh=true;wake();}
            return;
        }
        if(!choice.empty()&&!held){
            bool local=choice=="cloudPC";choice.clear();
            choose(local,cfg,store,current,write);return;
        }
        if(!reviewTag.empty()||Clock::now()<scan)return;
        scan=Clock::now()+std::chrono::milliseconds(1150);
        const auto& c=cfg["cloud"];
        string tag=field(c,"tag");
        if(yes(c,"closing")){
            if(refresh||tag.empty())queue(c,"get","");
            else queue(c,"drop",tag);
        }else if(held)return;
        else if(refresh)queue(c,"get","");
        else if(tag.empty())queue(c,"create","",current);
        else if(version(current)!=field(c,"base"))queue(c,"put",tag,current);
        else if(Clock::now()>=next)queue(c,"get",tag);
    }
};
}
