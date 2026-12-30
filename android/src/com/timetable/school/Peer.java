package com.timetable.school;
import org.json.JSONObject;
import java.io.*;
import java.net.*;
import java.security.*;
import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import javax.net.ssl.*;
import java.util.*;
import static java.nio.charset.StandardCharsets.UTF_8;

// No web content or browser networking. A single, certificate-pinned TLS endpoint per edition.
final class Peer {
    static final int PORT=38421;
    static final String EDITION="public", PREFIX="timetable.lan.v1/"+EDITION+"/";
    static final SecureRandom random=new SecureRandom();
    static String hex(byte[] b){
        char[] digits="0123456789abcdef".toCharArray(),str=new char[b.length*2];
        for(int i=0;i<b.length;i++){str[2*i]=digits[(b[i]&255)>>>4];str[2*i+1]=digits[b[i]&15];}
        return new String(str);
    }
    static String sha(byte[] bytes)throws Exception{return hex(MessageDigest.getInstance("SHA-256").digest(bytes));}
    static String secret(){byte[] b=new byte[32];random.nextBytes(b);return hex(b);}
    static boolean local(InetAddress a){
        return a instanceof Inet4Address && (a.isSiteLocalAddress()||a.isLinkLocalAddress());
    }
    static InetAddress address(String host)throws Exception{
        if(!host.matches("[0-9]{1,3}(\\.[0-9]{1,3}){3}"))throw new IOException();
        String[] parts=host.split("\\.");byte[] ip=new byte[4];
        for(int i=0;i<4;i++){int n=Integer.parseInt(parts[i]);if(n>255)throw new IOException();ip[i]=(byte)n;}
        InetAddress a=InetAddress.getByAddress(ip);if(!local(a))throw new IOException();
        return a;
    }
    static String[] discover(String known)throws Exception{
        final String prefix=PREFIX+"here/";
        try(DatagramSocket d=new DatagramSocket()){
            d.setBroadcast(true);
            HashSet<InetAddress> dest=new HashSet<>();
            dest.add(InetAddress.getByName("255.255.255.255"));
            try{
                Enumeration<NetworkInterface> interfaces=NetworkInterface.getNetworkInterfaces();
                while(interfaces.hasMoreElements()){
                    NetworkInterface ni=interfaces.nextElement();
                    if(ni.isUp()&&!ni.isLoopback())for(InterfaceAddress ia:ni.getInterfaceAddresses()){
                        if(ia.getBroadcast()!=null&&local(ia.getAddress()))dest.add(ia.getBroadcast());
                    }
                }
            }catch(Exception ignored){}
            byte[] payload=(PREFIX+"find"+(known.isEmpty()?"":"/"+known)).getBytes(UTF_8);
            for(int i=0;i<2;i++){
                for(InetAddress target:dest)try{d.send(new DatagramPacket(payload,payload.length,target,PORT));}catch(IOException ignored){}
                long end=System.nanoTime()+650000000L;
                while(System.nanoTime()<end){
                    DatagramPacket p=new DatagramPacket(new byte[208],208);
                    d.setSoTimeout(Math.max(1,(int)((end-System.nanoTime())/1000000L)));
                    try{d.receive(p);}catch(SocketTimeoutException timeout){break;}
                    if(p.getPort()!=PORT||!local(p.getAddress()))continue;
                    String msg=new String(p.getData(),0,p.getLength(),UTF_8);
                    if(!msg.startsWith(prefix))continue;
                    String pin=msg.substring(prefix.length());
                    if(pin.matches("[a-f0-9]{64}")&&(known.isEmpty()||known.equals(pin)))
                        return new String[]{p.getAddress().getHostAddress(),pin};
                }
            }
        }throw new IOException();
    }
    static final class Check implements X509TrustManager{
        final String expected;
        String seen;
        Check(String pin){expected=pin;}
        @Override public X509Certificate[] getAcceptedIssuers(){return new X509Certificate[0];}
        @Override public void checkClientTrusted(X509Certificate[] c,String s)throws CertificateException{throw new CertificateException();}
        @Override public void checkServerTrusted(X509Certificate[] chain,String auth)throws CertificateException{
            try{
                if(chain==null||chain.length!=1)throw new CertificateException();
                X509Certificate cert=chain[0];cert.checkValidity();cert.verify(cert.getPublicKey());
                seen=sha(cert.getEncoded());
                if(!expected.isEmpty()&&!MessageDigest.isEqual(seen.getBytes(UTF_8),expected.getBytes(UTF_8)))throw new CertificateException();
            }catch(Exception e){throw new CertificateException(e);}
        }
    }
    static JSONObject call(JSONObject cfg, JSONObject req)throws Exception{
        String pin=cfg.optString("pin","");
        String op=req.getString("op");
        if(!pin.matches("[a-f0-9]{64}")&&!(pin.isEmpty()&&"pair".equals(op)))throw new IOException();
        String host=cfg.getString("host");
        Check check=new Check(pin);
        SSLContext tls=SSLContext.getInstance("TLS");
        tls.init(null,new TrustManager[]{check},random);
        try(Socket tcp=new Socket()){
            tcp.connect(new InetSocketAddress(address(host),PORT),1800);tcp.setSoTimeout(6000);
            try(SSLSocket s=(SSLSocket)tls.getSocketFactory().createSocket(tcp,host,PORT,true)){
                s.setSoTimeout(7000);
                s.setEnabledProtocols(new String[]{"TLSv1.2"});
                s.setEnabledCipherSuites(new String[]{"TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256","TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384"});
                s.startHandshake();
                if(check.seen==null)throw new IOException();
                cfg.put("pin",check.seen);
                req.put("token",cfg.getString("token")).put("edition",EDITION);
                byte[] data=req.toString().getBytes(UTF_8);
                if(data.length>12582912)throw new IOException();
                DataOutputStream out=new DataOutputStream(s.getOutputStream());
                out.writeInt(data.length);out.write(data);out.flush();
                DataInputStream in=new DataInputStream(s.getInputStream());
                int n=in.readInt();if(n<=0||n>12582912)throw new IOException();
                byte[] b=new byte[n];in.readFully(b);
                return new JSONObject(new String(b,UTF_8));
            }
        }
    }
    static JSONObject ask(JSONObject cfg,JSONObject req)throws Exception{
        try{return call(cfg,req);}
        catch(IOException ex){
            if(!cfg.optBoolean("linked")||!"sync".equals(req.getString("op")))throw ex;
            String[] found=discover(cfg.getString("pin"));cfg.put("host",found[0]);
            return call(cfg,req);
        }
    }
}
