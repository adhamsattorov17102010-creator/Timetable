package com.timetable.school;
import org.json.JSONObject;
import javax.crypto.KeyAgreement;
import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;
import java.math.BigInteger;
import java.io.IOException;
import java.security.*;
import java.security.interfaces.ECPublicKey;
import java.security.spec.*;
import java.util.*;
import static java.nio.charset.StandardCharsets.UTF_8;

final class Invitation {
    static String hex32(BigInteger n)throws IOException{
        String x=n.toString(16);
        if(x.length()>64||n.signum()<0)throw new IOException();
        return "0000000000000000000000000000000000000000000000000000000000000000".substring(x.length())+x;
    }
    static JSONObject request(String access,String code,String op,String point)throws Exception{
        JSONObject body=new JSONObject().put("edition",Peer.EDITION).put("access",access).put("op",op).put("code",code);
        if(!point.isEmpty())body.put("point",point);
        return Internet.send(body,"pair");
    }
    // RFC 5869, SHA-256. The edition, code and both public keys bind this link.
    static byte[] derive(byte[] secret,String salt,String info)throws Exception{
        Mac m=Mac.getInstance("HmacSHA256");
        m.init(new SecretKeySpec(salt.getBytes(UTF_8),"HmacSHA256"));
        byte[] prk=m.doFinal(secret);
        m.init(new SecretKeySpec(prk,"HmacSHA256"));
        byte[] prev=new byte[0],out=new byte[70];
        for(int i=1;i<=3;i++){
            m.update(prev);m.update(info.getBytes(UTF_8));m.update((byte)i);
            prev=m.doFinal();
            int offset=(i-1)*32;
            System.arraycopy(prev,0,out,offset,Math.min(32,out.length-offset));
        }
        Arrays.fill(prk,(byte)0);Arrays.fill(prev,(byte)0);Arrays.fill(secret,(byte)0);
        return out;
    }
    static JSONObject join(String code)throws Exception{
        if(!code.matches("[0-9]{8}"))return null;
        KeyPairGenerator gen=KeyPairGenerator.getInstance("EC");
        gen.initialize(new ECGenParameterSpec("secp256r1"),Peer.random);
        KeyPair keys=gen.generateKeyPair();
        ECPublicKey own=(ECPublicKey)keys.getPublic();
        String point="04"+hex32(own.getW().getAffineX())+hex32(own.getW().getAffineY());
        String token=Peer.secret();
        JSONObject r=request(token,code,"join",point);
        if(!"compare".equals(r.optString("state")))return null;
        String pc=r.getString("point");
        if(!pc.matches("04[0-9a-f]{128}"))throw new IOException();
        ECPoint w=new ECPoint(new BigInteger(pc.substring(2,66),16),new BigInteger(pc.substring(66),16));
        PublicKey target=KeyFactory.getInstance("EC").generatePublic(new ECPublicKeySpec(w,own.getParams()));
        KeyAgreement ecdh=KeyAgreement.getInstance("ECDH");
        ecdh.init(keys.getPrivate());ecdh.doPhase(target,true);
        byte[] material=derive(ecdh.generateSecret(),"Timetable/pair/v1/"+Peer.EDITION+"/"+code,pc+"/"+point);
        JSONObject result=new JSONObject().put("code",code).put("token",token)
           .put("access",Peer.hex(Arrays.copyOfRange(material,0,32)))
           .put("key",Peer.hex(Arrays.copyOfRange(material,32,64)))
           .put("check",Peer.hex(Arrays.copyOfRange(material,64,70)).toUpperCase(Locale.ROOT))
           .put("expires",System.currentTimeMillis()+1000L*Math.min(300,r.optInt("ttl",300)));
        Arrays.fill(material,(byte)0);return result;
    }
    static void cancel(JSONObject pending){
        try{request(pending.getString("token"),pending.getString("code"),"stop","");}catch(Exception ignored){}
    }
    static void discard(Station st,String error){
        if(st.linked())st.cfg.remove("invite");else st.cfg=new JSONObject();
        st.notice=error;
    }
    static boolean handle(Station st,String cmd,JSONObject arg)throws Exception{
        JSONObject cfg=st.cfg;
        if(cfg.optBoolean("remoteOnly")&&"remoteUnlink".equals(cmd)){
            try{
                JSONObject cloud=cfg.getJSONObject("cloud");
                String r=Internet.call(cloud,"drop",cloud.getString("tag"),"").getString("state");
                if("removed".equals(r)||"missing".equals(r)){st.cfg=new JSONObject();st.notice="";}
                else st.notice="stale";
            }catch(Exception e){st.notice="offline";}
            return true;
        }
        if("remoteStop".equals(cmd)){
            JSONObject p=cfg.optJSONObject("invite");
            if(p!=null)cancel(p);
            if(!cfg.has("cloud"))discard(st,"");return true;
        }
        if("remoteJoin".equals(cmd)&&!cfg.has("cloud")&&!cfg.has("invite")){
            try{
                JSONObject p=join(arg.optString("code"));
                if(p==null){st.notice="remoteMissing";return true;}
                if(!st.linked())st.cfg=cfg=new JSONObject();
                cfg.put("invite",p);st.local(arg.getJSONObject("data"),true);
                st.notice="";
            }catch(Exception e){st.notice="remoteError";}
            return true;
        }
        if(!cfg.has("invite"))return false;
        JSONObject p=cfg.getJSONObject("invite");
        if(System.currentTimeMillis()>p.getLong("expires")+(p.optBoolean("confirmed")?45000:0)){discard(st,"remoteExpired");return true;}
        if("boot".equals(cmd)||"edit".equals(cmd)){st.local(arg.getJSONObject("data"),true);return true;}
        if(!"tick".equals(cmd)&&!"remoteConfirm".equals(cmd)&&!"background".equals(cmd))return true;
        try{
            if("remoteConfirm".equals(cmd)&&!p.optBoolean("confirmed")){
                JSONObject r=request(p.getString("token"),p.getString("code"),"confirm","");
                if(!"approved".equals(r.optString("state"))){discard(st,"remoteExpired");return true;}
                p.put("confirmed",true);
            }
            if(!p.optBoolean("confirmed"))return true;
            JSONObject r=Internet.call(p,"get","","");
            st.notice="";
            if("missing".equals(r.optString("state")))return true;
            if(!"ok".equals(r.optString("state")))throw new IOException();
            JSONObject remote=Internet.unseal(p,r);
            String tag=r.getString("etag");
            JSONObject local=cfg.getJSONObject("local");
            JSONObject cloud=new JSONObject().put("access",p.getString("access")).put("key",p.getString("key")).put("tag",tag);
            boolean same=Internet.equal(Internet.share(remote),Internet.share(local));
            JSONObject paired=new JSONObject().put("cloud",cloud).put("remoteOnly",true).put("linked",true)
                .put("cloudLast",true).put("last",System.currentTimeMillis()).put("dirty",!same)
                .put("local",local).put("localKey",Station.signature(local));
            JSONObject direct=p.optJSONObject("direct");
            if(direct!=null&&direct.optString("pin").matches("[a-f0-9]{64}")&&direct.optString("token").matches("[a-f0-9]{64}")){
                paired.put("pin",direct.getString("pin")).put("token",direct.getString("token")).put("host","");
            }
            if(!same)paired.put("review",Internet.review(remote,tag));
            st.cfg=paired;
            if(same)st.accept(Internet.receive(tag,remote,false));
        }catch(Exception e){st.notice="offline";}
        return true;
    }
}
