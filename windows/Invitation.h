#pragma once
#include <mbedtls/ecdh.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/hkdf.h>
namespace mobile {
// Each device derives both secrets locally. The rendezvous code only finds a request.
struct Invitation {
    using Save=std::function<bool(const Json&)>;
    struct Keys{
        mbedtls_ecp_group group;
        mbedtls_mpi scalar;
        mbedtls_ecp_point pub;
        Keys(){mbedtls_ecp_group_init(&group);mbedtls_mpi_init(&scalar);mbedtls_ecp_point_init(&pub);}
        ~Keys(){mbedtls_ecp_point_free(&pub);mbedtls_mpi_free(&scalar);mbedtls_ecp_group_free(&group);}
        static int rng(void*,unsigned char* p,size_t n){return wire::bytes(p,n)?0:-1;}
        string generate(){
            unsigned char raw[65];size_t n=0;
            if(psa_crypto_init()!=PSA_SUCCESS||mbedtls_ecp_group_load(&group,MBEDTLS_ECP_DP_SECP256R1)||
               mbedtls_ecp_gen_keypair(&group,&scalar,&pub,rng,nullptr)||
               mbedtls_ecp_point_write_binary(&group,&pub,MBEDTLS_ECP_PF_UNCOMPRESSED,&n,raw,sizeof raw)||n!=65)return {};
            return hex(raw,n);
        }
        bool derive(const string& remote,const string& salt,const string& info,unsigned char* out){
            auto raw=unpack(remote);if(raw.size()!=65||raw[0]!=4)return false;
            mbedtls_ecp_point other;mbedtls_ecp_point_init(&other);
            mbedtls_mpi agreement;mbedtls_mpi_init(&agreement);
            unsigned char bytes[32]={};
            bool ok= !mbedtls_ecp_point_read_binary(&group,&other,raw.data(),raw.size())&&
              !mbedtls_ecp_check_pubkey(&group,&other)&&
              !mbedtls_ecdh_compute_shared(&group,&agreement,&other,&scalar,rng,nullptr)&&
              !mbedtls_mpi_write_binary(&agreement,bytes,sizeof bytes)&&
              !mbedtls_hkdf(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),(const unsigned char*)salt.data(),salt.size(),
                bytes,sizeof bytes,(const unsigned char*)info.data(),info.size(),out,70);
            mbedtls_mpi_free(&agreement);mbedtls_ecp_point_free(&other);
            mbedtls_platform_zeroize(bytes,sizeof bytes);return ok;
        }
    };
    struct Transport {
        string op,request,response;
        std::atomic<bool> ready{false};
    };
    std::shared_ptr<Transport> task;
    std::unique_ptr<Keys> keys;
    string code,owner,point,other,key,access,check,phase;
    bool approved=false,allowed=false;
    Time expires{},due{};
    bool active() const {return !phase.empty();}
    bool pending() const {return active()&&phase!="remoteError"&&phase!="remoteExpired";}
    void run(const string& op){
        auto job=std::make_shared<Transport>();
        job->op=op;
        Json body={{"edition",edition},{"op",op},{"code",code},{"access",owner}};
        if(op=="open")body["point"]=point;
        job->request=jsonText(body);
        if(op!="stop")task=job;
        std::thread([job]{
            job->response=wire::sendRequest(job->request,true);job->request.clear();job->ready.store(true);
        }).detach();
    }
    void stop(const string& why="",bool clearRemote=true){
        if(clearRemote&&!owner.empty()&&!code.empty())run("stop");
        task.reset();keys.reset();access.clear();owner.clear();key.clear();check.clear();point.clear();other.clear();
        code.clear();approved=allowed=false;phase=why;
    }
    void open(){
        if(pending())return;
        stop();unsigned int n=0;
        keys.reset(new Keys());owner=wire::secret();point=keys->generate();
        if(!wire::bytes((unsigned char*)&n,sizeof n)||owner.empty()||point.empty()){stop("remoteError");return;}
        code=to_string(100000000+(n%100000000)).substr(1);
        phase="remoteStarting";expires=Clock::now()+std::chrono::seconds(300);
        run("open");
    }
    void approve(){
        if(phase=="remoteCompare"&&!check.empty())allowed=true;
    }
    void show(Json& s){
        if(!active())return;
        s["state"]=phase;
        if(phase=="remoteWaiting")s["joinCode"]=code;
        if(phase=="remoteCompare"){s["code"]=check;s["confirmed"]=approved;s["permitted"]=allowed;}
        s["seconds"]=std::max(0,(int)std::chrono::duration_cast<std::chrono::seconds>(expires-Clock::now()).count());
    }
    bool tick(Json& config,Save store){
        if(!pending())return false;
        if(Clock::now()>=expires){stop("remoteExpired");return false;}
        if(task&&task->ready.load()){
            auto job=std::move(task);
            auto r=parseJSON(job->response);
            const string st=field(r,"state");
            if(st=="missing"){stop("remoteExpired",false);return false;}
            if(st=="waiting"){phase="remoteWaiting";}
            else if(st=="compare"||st=="approved"){
                string peerPoint=field(r,"point");
                if(other.empty()){
                    unsigned char material[70]={};
                    if(!keys||!keys->derive(peerPoint,"Timetable/pair/v1/"+edition+"/"+code,point+"/"+peerPoint,material)){
                        stop("remoteError");return false;
                    }
                    other=peerPoint;access=hex(material,32);key=hex(material+32,32);
                    check=upper(hex(material+64,6));mbedtls_platform_zeroize(material,sizeof material);keys.reset();
                }else if(peerPoint!=other){stop("remoteError");return false;}
                phase="remoteCompare";approved=st=="approved";
            }else if(phase=="remoteStarting"||st=="busy"||st=="invalid"){
                stop("remoteError");return false;
            }
            due=Clock::now()+std::chrono::milliseconds(2200);
        }
        if(approved&&allowed){
            Json dest=config;
            dest["peer"]="";dest["remoteOnly"]=true;
            dest["cloud"]=Json{{"access",access},{"key",key},{"issued",true}};
            if(!store(dest)){stop("remoteError");return false;}
            config=std::move(dest);stop();return true;
        }
        if(!task&&Clock::now()>=due)run("poll");
        return false;
    }
};
}
