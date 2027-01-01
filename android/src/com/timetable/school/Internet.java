package com.timetable.school;
import java.io.*;
import java.util.*;
import javax.net.ssl.HttpsURLConnection;
import javax.crypto.Cipher;
import javax.crypto.spec.GCMParameterSpec;
import javax.crypto.spec.SecretKeySpec;
import org.json.*;
import static java.nio.charset.StandardCharsets.UTF_8;

final class Internet {
    static final String URL_STRING="https://timetable-sync-26.osmo-3693.chatgpt.site/v1/sync";
    static final byte[] AAD=("Timetable/snapshot/v1/"+Peer.EDITION).getBytes(UTF_8);
    static byte[] key(JSONObject c)throws Exception{
        String s=c.getString("key");
        if(!s.matches("[a-f0-9]{64}"))throw new IOException();
        byte[] out=new byte[32];
        for(int i=0;i<32;i++)out[i]=(byte)Integer.parseInt(s.substring(i*2,i*2+2),16);
        return out;
    }
    static String seal(JSONObject c,JSONObject data)throws Exception{
        byte[] iv=new byte[12];Peer.random.nextBytes(iv);
        Cipher box=Cipher.getInstance("AES/GCM/NoPadding");
        box.init(Cipher.ENCRYPT_MODE,new SecretKeySpec(key(c),"AES"),new GCMParameterSpec(128,iv));
        box.updateAAD(AAD);
        byte[] enc=box.doFinal(data.toString().getBytes(UTF_8));
        byte[] payload=Arrays.copyOf(iv,iv.length+enc.length);
        System.arraycopy(enc,0,payload,iv.length,enc.length);
        return Base64.getEncoder().encodeToString(payload);
    }
    static JSONObject unseal(JSONObject c,JSONObject response)throws Exception{
        String value=response.getString("value");
        if(!Peer.sha(value.getBytes(UTF_8)).equals(response.getString("etag")))throw new IOException();
        byte[] bytes=Base64.getDecoder().decode(value);
        if(bytes.length<29)throw new IOException();
        Cipher box=Cipher.getInstance("AES/GCM/NoPadding");
        box.init(Cipher.DECRYPT_MODE,new SecretKeySpec(key(c),"AES"),new GCMParameterSpec(128,bytes,0,12));
        box.updateAAD(AAD);
        JSONObject data=new JSONObject(new String(box.doFinal(bytes,12,bytes.length-12),UTF_8));
        Object direct=data.remove("_pair2");
        if(direct instanceof JSONObject&&c.has("code"))c.put("direct",direct);
        data.getJSONObject("templateA");data.getJSONObject("examState");data.getJSONObject("prefs");
        return data;
    }
    static JSONObject call(JSONObject c,String op,String match,String payload)throws Exception{
        JSONObject q=new JSONObject().put("access",c.getString("access")).put("edition",Peer.EDITION).put("op",op).put("match",match).put("value",payload);
        return send(q,"sync");
    }
    static JSONObject send(JSONObject q,String method)throws Exception{
        HttpsURLConnection h=(HttpsURLConnection)java.net.URI.create("pair".equals(method)?"https://timetable-sync-26.osmo-3693.chatgpt.site/v1/pair":URL_STRING).toURL().openConnection();
        h.setInstanceFollowRedirects(false);
        h.setUseCaches(false);h.setConnectTimeout(15000);h.setReadTimeout(23000);
        h.setRequestMethod("POST");h.setDoOutput(true);
        h.setRequestProperty("Content-Type","application/json");h.setRequestProperty("Accept","application/json");
        // Android's JSON encoder may escape slashes. Base64 can be sent verbatim.
        byte[] bytes=q.toString().replace("\\/","/").getBytes(UTF_8);
        h.setFixedLengthStreamingMode(bytes.length);
        try{
            try(OutputStream out=h.getOutputStream()){out.write(bytes);}
            if(h.getResponseCode()!=200)throw new IOException();
            try(InputStream in=h.getInputStream()){
                byte[] buffer=new byte[16384];int n;
                ByteArrayOutputStream body=new ByteArrayOutputStream();
                while((n=in.read(buffer))!=-1){
                    if(n+body.size()>1400512)throw new IOException();
                    body.write(buffer,0,n);
                }
                return new JSONObject(new String(body.toByteArray(),UTF_8));
            }
        }finally{h.disconnect();}
    }
    static Set<String> keys(JSONObject a){
        Set<String> out=new HashSet<>();Iterator<String> it=a.keys();while(it.hasNext())out.add(it.next());return out;
    }
    static boolean equal(Object a,Object b){
        if(a==b)return true;
        if(a==null||b==null)return false;
        if(a instanceof JSONObject&&b instanceof JSONObject){
            JSONObject x=(JSONObject)a,y=(JSONObject)b;
            if(x.length()!=y.length())return false;
            for(String k:keys(x))if(!equal(x.opt(k),y.opt(k)))return false;
            return true;
        }
        if(a instanceof JSONArray&&b instanceof JSONArray){
            JSONArray x=(JSONArray)a,y=(JSONArray)b;
            if(x.length()!=y.length())return false;
            for(int i=0;i<x.length();i++)if(!equal(x.opt(i),y.opt(i)))return false;
            return true;
        }
        if(a instanceof Number&&b instanceof Number)return ((Number)a).doubleValue()==((Number)b).doubleValue();
        return a.equals(b);
    }
    static final class Conflict extends Exception {private static final long serialVersionUID=1L;}
    static Object merge(Object b,Object pc,Object phone,int depth)throws Exception{
        if(depth>36)throw new Conflict();
        if(equal(pc,phone)||equal(b,phone))return pc;
        if(equal(b,pc))return phone;
        if(b instanceof JSONObject&&pc instanceof JSONObject&&phone instanceof JSONObject){
            JSONObject orig=(JSONObject)b,a=(JSONObject)pc,d=(JSONObject)phone,out=new JSONObject();
            Set<String> ks=keys(orig);ks.addAll(keys(a));ks.addAll(keys(d));
            for(String k:ks){
                Object v=merge(orig.opt(k),a.opt(k),d.opt(k),depth+1);
                if(v!=null)out.put(k,v);
            }
            return out;
        }
        if(b instanceof JSONArray&&pc instanceof JSONArray&&phone instanceof JSONArray){
            JSONArray orig=(JSONArray)b,a=(JSONArray)pc,d=(JSONArray)phone,out=new JSONArray();
            if(orig.length()!=a.length()||orig.length()!=d.length())throw new Conflict();
            for(int i=0;i<orig.length();i++){
                JSONObject o=orig.optJSONObject(i);
                if(o!=null&&o.has("id")&&(!equal(o.opt("id"),a.getJSONObject(i).opt("id"))||!equal(o.opt("id"),d.getJSONObject(i).opt("id"))))throw new Conflict();
                out.put(merge(orig.get(i),a.get(i),d.get(i),depth+1));
            }
            return out;
        }
        throw new Conflict();
    }
    static JSONObject share(JSONObject p)throws Exception{
        JSONObject v=new JSONObject(p.toString());
        for(String k:new String[]{"appMode","viewWeek","activeTemplate","exportedAt","scheduleLayout","cellData","timetableFormat"})v.remove(k);
        JSONObject prefs=v.getJSONObject("prefs");prefs.remove("lastView");prefs.remove("toolbarPinned");
        v.getJSONObject("examState").remove("activeId");
        return v;
    }
    static JSONObject withView(JSONObject result,JSONObject local)throws Exception{
        JSONObject d=new JSONObject(result.toString());
        for(String k:new String[]{"appMode","viewWeek","activeTemplate","exportedAt"})d.put(k,local.opt(k));
        for(String k:new String[]{"lastView","toolbarPinned"})d.getJSONObject("prefs").put(k,local.getJSONObject("prefs").opt(k));
        for(String k:new String[]{"cellData","scheduleLayout"})d.put(k,d.getJSONObject("templateA").get(k));
        JSONObject ex=d.getJSONObject("examState");
        JSONArray sets=ex.getJSONArray("sets");
        String id=local.getJSONObject("examState").optString("activeId"),chosen=sets.getJSONObject(0).getString("id");
        for(int i=0;i<sets.length();i++)if(id.equals(sets.getJSONObject(i).optString("id")))chosen=id;
        ex.put("activeId",chosen);return d;
    }
    static JSONObject result(String state)throws Exception{return new JSONObject().put("state",state);}
    static JSONObject receive(String tag,JSONObject data,boolean apply)throws Exception{
        return result("ok").put("revision",tag).put("cloudTag",tag).put("data",data).put("apply",apply);
    }
    static JSONObject review(JSONObject data,String tag)throws Exception{
        int lessons=0,exams=0;
        JSONArray days=data.getJSONObject("templateA").getJSONArray("scheduleLayout");
        for(int i=0;i<days.length();i++){
            JSONArray cells=days.getJSONObject(i).getJSONArray("cells");
            for(int j=0;j<cells.length();j++)if(!cells.getJSONObject(j).optString("name").isEmpty())lessons++;
        }
        JSONArray sets=data.getJSONObject("examState").getJSONArray("sets");
        for(int i=0;i<sets.length();i++)exams+=sets.getJSONObject(i).getJSONObject("cells").length();
        return result("review").put("otherData",data).put("revision",tag).put("pc",new JSONObject().put("lessons",lessons).put("exams",exams));
    }
    static JSONObject upload(JSONObject c,String tag,JSONObject data,boolean apply)throws Exception{
        String value=seal(c,data);
        if(value.length()>1400000)return result("tooBig");
        JSONObject r=call(c,"put",tag,value);
        if(!"ok".equals(r.getString("state")))return r;
        if(!Peer.sha(value.getBytes(UTF_8)).equals(r.getString("etag")))throw new IOException();
        return receive(r.getString("etag"),data,apply);
    }
    static JSONObject sync(JSONObject cfg,String use,String expected,boolean staged)throws Exception{
        JSONObject c=cfg.getJSONObject("cloud"),local=cfg.getJSONObject("local");
        boolean dirty=cfg.optBoolean("dirty")&&!staged;
        String tag=staged?cfg.getJSONObject("pending").optString("revision"):c.getString("tag");
        if((dirty&&use.isEmpty())||"phone".equals(use)){
            JSONObject r=upload(c,use.isEmpty()?tag:expected,local,false);
            if(!"stale".equals(r.getString("state")))return r;
        }
        JSONObject r=call(c,"get",use.isEmpty()?tag:"","");
        if(!"ok".equals(r.getString("state")))return r;
        JSONObject remote;
        try{remote=unseal(c,r);}catch(Exception e){return result("invalid");}
        String other=r.getString("etag");
        if(!use.isEmpty()&&!other.equals(expected))return review(remote,other);
        if(!dirty||"pc".equals(use))return receive(other,remote,true);
        if(!cfg.has("ancestor"))return review(remote,other);
        JSONObject merged;
        try{merged=(JSONObject)merge(share(cfg.optJSONObject("cloudAncestor")==null?cfg.getJSONObject("ancestor"):cfg.getJSONObject("cloudAncestor")),share(remote),share(local),0);}
        catch(Conflict conflict){return review(remote,other);}
        if(equal(merged,share(remote)))return receive(other,remote,!equal(merged,share(local)));
        return upload(c,other,withView(merged,local),!equal(merged,share(local)));
    }
    static void off(JSONObject cfg){
        cfg.remove("cloud");cfg.remove("base");cfg.remove("ancestor");cfg.remove("review");cfg.remove("pending");cfg.remove("last");
        cfg.remove("cloudLast");
    }
}
