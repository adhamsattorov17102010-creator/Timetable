package com.timetable.school;
import org.json.*;
import java.util.Locale;
import static java.nio.charset.StandardCharsets.UTF_8;

// All mutations are serialized by the Android service. A pulled copy remains staged
// until the WebView acknowledges that its local timetable has been saved.
final class Station {
    JSONObject cfg;
    String notice="";
    Station(String saved)throws Exception{cfg=new JSONObject(saved);}
    boolean linked(){return cfg.optBoolean("linked");}
    boolean waiting(){return !linked()&&cfg.has("token");}
    String save(){return cfg.toString();}
    static String signature(JSONObject p)throws Exception{
        JSONObject v=new JSONObject(p.toString());
        for(String k:new String[]{"appMode","viewWeek","activeTemplate","exportedAt","scheduleLayout","cellData","timetableFormat"})v.remove(k);
        JSONObject prefs=v.getJSONObject("prefs");prefs.remove("lastView");prefs.remove("toolbarPinned");
        v.getJSONObject("examState").remove("activeId");
        return Peer.sha(v.toString().getBytes(UTF_8));
    }
    void local(JSONObject p,boolean edit)throws Exception{
        String key=signature(p);
        if(!key.equals(cfg.optString("localKey"))&&edit){
            cfg.put("dirty",true);cfg.remove("pending");if(cfg.has("base")||!cfg.has("cloud"))cfg.remove("review");
        }
        cfg.put("localKey",key).put("local",p);
    }
    void accept(JSONObject r)throws Exception{
        if(r.has("cloudTag")&&cfg.has("cloud")){
            cfg.getJSONObject("cloud").put("tag",r.getString("cloudTag"));cfg.remove("cloudAncestor");
        }
        if(r.optBoolean("fallback")&&!cfg.has("cloudAncestor")&&cfg.has("ancestor"))cfg.put("cloudAncestor",cfg.getJSONObject("ancestor"));
        cfg.put("base",r.getString("revision")).put("ancestor",r.getJSONObject("data")).put("dirty",r.optBoolean("fallback"));
        cfg.remove("review");cfg.remove("pending");
    }
    void pair()throws Exception{
        String state=Peer.call(cfg,new JSONObject().put("op","pair")).getString("state");
        if("accepted".equals(state)&&cfg.optBoolean("confirm")){
            cfg.put("linked",true);cfg.remove("confirm");cfg.remove("expires");notice="";return;
        }
        if(!"compare".equals(state)){cfg=new JSONObject();notice="rejected";}
    }
    void sync(String use,String expected,boolean background)throws Exception{
        if(background&&cfg.has("pending")){
            JSONObject req=new JSONObject().put("op","sync").put("base",cfg.getJSONObject("pending").getString("revision"));
            JSONObject r=cfg.has("cloud")?Internet.sync(cfg,"","",true):Peer.ask(cfg,req);
            if("ok".equals(r.optString("state"))&&r.optBoolean("apply"))cfg.put("pending",r);
            return;
        }
        if(cfg.has("pending")||(!use.isEmpty()&&!expected.equals(cfg.optJSONObject("review")==null?"":cfg.getJSONObject("review").optString("revision"))))return;
        if(cfg.has("review")&&use.isEmpty())return;
        JSONObject req=new JSONObject().put("op","sync").put("base",cfg.optString("base",""));
        if(!use.isEmpty())req.put("use",use).put("expected",expected);
        if(cfg.optBoolean("dirty")||!cfg.has("base")||!use.isEmpty()){
            req.put("data",cfg.getJSONObject("local"));
            if(cfg.has("ancestor"))req.put("ancestor",cfg.getJSONObject("ancestor"));
        }
        req.put("internet",true);
        boolean online=cfg.has("cloud");
        JSONObject r;
        boolean localReview=!use.isEmpty()&&cfg.getJSONObject("review").optBoolean("fallback");
        if(online&&!localReview){
            try{r=Internet.sync(cfg,use,expected,false);}
            catch(java.io.IOException offline){
                if(!use.isEmpty()||!cfg.has("pin")||!cfg.has("token")||!cfg.has("ancestor"))throw offline;
                online=false;r=direct(req);
            }
        }else if(localReview){online=false;r=direct(req);}
        else r=Peer.ask(cfg,req);
        if("ok".equals(r.optString("state"))&&cfg.has("resolution"))r.put("apply",true);
        if("ok".equals(r.optString("state"))||"review".equals(r.optString("state")))cfg.remove("resolution");
        String state=r.getString("state");
        if("missing".equals(state)&&online){if(cfg.optBoolean("remoteOnly")){cfg=new JSONObject();notice="remoteGone";}else{Internet.off(cfg);notice="gone";}return;}
        if(!online&&!cfg.has("cloud")&&r.has("cloud")&&("ok".equals(state)||"same".equals(state))){
            JSONObject connection=r.getJSONObject("cloud");
            for(String k:new String[]{"tag","access","key"})if(!connection.getString(k).matches("[a-f0-9]{64}"))throw new Exception();
            cfg.put("cloud",connection);r.remove("cloud");
        }
        if(online&&("ok".equals(state)||"same".equals(state)||"review".equals(state)))cfg.put("cloudLast",true);
        if("review".equals(state)){cfg.put("review",r);notice="";return;}
        if("ok".equals(state)){
            cfg.remove("review");
            if(r.getBoolean("apply"))cfg.put("pending",r);else accept(r);
        }else if(!"same".equals(state)){notice=state;return;}
        notice="";
        if(!cfg.has("last")||System.currentTimeMillis()-cfg.optLong("last")>60000L||"ok".equals(state))
            cfg.put("last",System.currentTimeMillis());
    }
    JSONObject direct(JSONObject req)throws Exception{
        req.put("internet",false).put("fallback",true).put("ancestor",cfg.getJSONObject("ancestor")).put("data",cfg.getJSONObject("local"));
        JSONObject r=Peer.ask(cfg,req);r.remove("cloud");
        cfg.put("cloudLast",false);
        if("ok".equals(r.optString("state"))&&!r.optBoolean("apply")&&!cfg.optBoolean("dirty")&&!req.has("use"))return new JSONObject().put("state","same");
        return r.put("fallback",true);
    }
    JSONObject run(String cmd,JSONObject arg)throws Exception{
        if(Invitation.handle(this,cmd,arg))return display();
        if(waiting()&&System.currentTimeMillis()>cfg.optLong("expires")){cfg=new JSONObject();notice="expired";}
        if(("unlink".equals(cmd)||"cancel".equals(cmd))&&cfg.has("cloud"))return display();
        if("unlink".equals(cmd)||"cancel".equals(cmd)){
            if(linked()||waiting())try{Peer.call(cfg,new JSONObject().put("op","unlink"));}catch(Exception ignored){}
            cfg=new JSONObject();notice="";
        }else if("find".equals(cmd)&&!linked()){
            cfg=new JSONObject();notice="";
            String host=arg.optString("host","").trim();
            try{
                String[] found=host.isEmpty()?Peer.discover(""):new String[]{Peer.address(host).getHostAddress(),""};
                cfg.put("host",found[0]).put("pin",found[1]).put("token",Peer.secret()).put("expires",System.currentTimeMillis()+180000L);
                local(arg.getJSONObject("data"),true);
                pair();
            }catch(Exception e){cfg=new JSONObject();notice="missing";}
        }else if(linked()||waiting()){
            if("boot".equals(cmd)||"edit".equals(cmd)){
                local(arg.getJSONObject("data"),true);
            }else if(linked()&&"ack".equals(cmd)){
                JSONObject r=cfg.optJSONObject("pending");
                if(r!=null&&r.getString("revision").equals(arg.optString("revision"))){
                    local(arg.getJSONObject("data"),false);accept(r);notice="";
                }
            }else if("background".equals(cmd)||"tick".equals(cmd)||"confirm".equals(cmd)||"phone".equals(cmd)||"pc".equals(cmd)){
                try{
                    if(waiting()&&"confirm".equals(cmd))cfg.put("confirm",true);
                    if(waiting()&&cfg.optBoolean("confirm"))pair();
                    if(linked()&&"phone".equals(cmd)&&arg.has("resolution")){
                        JSONObject prior=cfg.optJSONObject("review");
                        if(prior==null||!prior.getString("revision").equals(arg.optString("revision")))return display();
                        JSONObject chosen=arg.getJSONObject("resolution");
                        chosen.getJSONObject("templateA");chosen.getJSONObject("examState");chosen.getJSONObject("prefs");
                        local(chosen,false);cfg.put("dirty",true).put("resolution",true);
                    }
                    if(linked())sync(("phone".equals(cmd)||"pc".equals(cmd))?cmd:"",arg.optString("revision",""),"background".equals(cmd));
                }catch(Exception e){notice="offline";}
            }
        }
        return display();
    }
    JSONObject display()throws Exception{
        JSONObject out=new JSONObject();
        if(cfg.has("invite")){
            JSONObject p=cfg.getJSONObject("invite");
            return out.put("state","remoteCompare").put("code",p.getString("check"))
                 .put("confirmed",p.optBoolean("confirmed")).put("error",notice)
                 .put("seconds",Math.max(0,(p.getLong("expires")-System.currentTimeMillis())/1000));
        }
        out.put("cloud",new JSONObject().put("remote",cfg.optBoolean("remoteOnly")).put("on",cfg.has("cloud")).put("active",cfg.optBoolean("cloudLast")));
        out.put("linked",linked()).put("dirty",cfg.optBoolean("dirty")).put("last",cfg.optLong("last"));
        String state=linked()?"linked":waiting()?"compare":"off";
        if(!notice.isEmpty())state=notice;
        if(cfg.has("host"))out.put("host",cfg.getString("host"));
        if(waiting()){
            String code=Peer.sha((Peer.PREFIX+cfg.getString("pin")+"/"+cfg.getString("token")).getBytes(UTF_8));
            out.put("code",code.substring(0,12).toUpperCase(Locale.ROOT)).put("confirmed",cfg.optBoolean("confirm"));
        }
        if(cfg.has("review")){
            JSONObject r=cfg.getJSONObject("review");
            out.put("otherData",r.optJSONObject("otherData")).put("ancestor",r.optBoolean("fallback")||!cfg.has("cloudAncestor")?cfg.optJSONObject("ancestor"):cfg.optJSONObject("cloudAncestor"));
            out.put("pc",r.getJSONObject("pc")).put("revision",r.getString("revision")).put("first",!cfg.has("base"));
            out.put("error",notice);state="review";
        }
        if(cfg.has("pending")){
            JSONObject r=cfg.getJSONObject("pending");
            out.put("via",r.has("cloudTag")?"Windows · Internet":"Windows · Wi-Fi").put("data",r.getJSONObject("data")).put("revision",r.getString("revision"));state="pending";
        }
        return out.put("state",state);
    }
}
