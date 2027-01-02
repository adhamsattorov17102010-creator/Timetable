package com.timetable.school;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.*;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.print.PrintManager;
import android.util.Base64;
import android.view.*;
import android.webkit.*;
import android.widget.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;

public final class PlannerActivity extends Activity {
    private WebView browser;
    private FrameLayout frame;
    private boolean ready;
    private static final int OPEN=200,WRITE=201;
    private ValueCallback<Uri[]> picker;
    private byte[] export;
    private final ExecutorService writer=Executors.newSingleThreadExecutor();
    private void say(String message){Toast.makeText(this,message,Toast.LENGTH_SHORT).show();}
    @Override @SuppressLint({"SetJavaScriptEnabled","AddJavascriptInterface"})
    public void onCreate(Bundle state){
        super.onCreate(state);
        // Read a compact local page in parallel with WebView creation.
        // The posted callback runs after onCreate has installed the bridge.
        writer.execute(()->{
            try{
                final String page=TimetableWidget.asset(getApplicationContext(),"planner.html");
                runOnUiThread(()->{
                    if(!isFinishing()&&!isDestroyed()&&browser!=null)
                        browser.loadDataWithBaseURL("https://appassets.androidplatform.net/timetable/",page,"text/html","UTF-8",null);
                });
            }catch(IOException e){runOnUiThread(()->{if(!isDestroyed())say("Unable to load the installed timetable");});}
        });
        frame=new FrameLayout(this);
        browser=new WebView(this);
        frame.addView(browser,new FrameLayout.LayoutParams(-1,-1));
        setContentView(frame);
        if(Build.VERSION.SDK_INT>=30){
            getWindow().setDecorFitsSystemWindows(false);
            frame.setOnApplyWindowInsetsListener((v,insets)->{
                android.graphics.Insets gap=insets.getInsets(WindowInsets.Type.systemBars()|
                    WindowInsets.Type.displayCutout()|WindowInsets.Type.ime());
                v.setPadding(gap.left,gap.top,gap.right,gap.bottom);
                return WindowInsets.CONSUMED;
            });
            frame.requestApplyInsets();
        }
        chrome(true);
        WebSettings cfg=browser.getSettings();
        cfg.setDomStorageEnabled(true);cfg.setJavaScriptEnabled(true);
        cfg.setAllowContentAccess(false);cfg.setAllowFileAccess(false);
        cfg.setBlockNetworkLoads(true);
        cfg.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        cfg.setSupportMultipleWindows(false);cfg.setTextZoom(100);
        browser.setOverScrollMode(View.OVER_SCROLL_NEVER);
        browser.setWebViewClient(new WebViewClient(){
            @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest req){return true;}
            @Override public void onPageFinished(WebView v,String url){ready=true;motionChanged();handleWidget();}
        });
        browser.setWebChromeClient(new WebChromeClient(){
            @Override public boolean onShowFileChooser(WebView v,ValueCallback<Uri[]> callback,FileChooserParams p){
                if(picker!=null)picker.onReceiveValue(null);
                picker=callback;
                Intent open=new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType("*/*").putExtra(Intent.EXTRA_MIME_TYPES,new String[]{"application/json","text/plain","application/octet-stream","text/csv","application/vnd.ms-excel","application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"});
                try{startActivityForResult(open,OPEN);}catch(ActivityNotFoundException ex){picker=null;callback.onReceiveValue(null);say("No file picker is installed");}
                return true;
            }
        });
        browser.addJavascriptInterface(new Phone(),"TimetablePhone");
    }
    private void chrome(boolean dark){
        int color=Color.parseColor(dark?"#091711":"#F8FAF9");
        frame.setBackgroundColor(color);browser.setBackgroundColor(color);
        if(Build.VERSION.SDK_INT>=30){
            WindowInsetsController bar=getWindow().getInsetsController();
            int light=WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS|WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
            if(bar!=null)bar.setSystemBarsAppearance(dark?0:light,light);
        }else{
            getWindow().setStatusBarColor(color);getWindow().setNavigationBarColor(color);
            getWindow().getDecorView().setSystemUiVisibility(dark?0:View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR|View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        }
    }
    @Override protected void onNewIntent(Intent intent){
        super.onNewIntent(intent);setIntent(intent);handleWidget();
    }
    private void handleWidget(){
        Intent i=getIntent();
        if(!ready||!i.hasExtra("exams"))return;
        boolean exams=i.getBooleanExtra("exams",false);
        i.removeExtra("exams");
        browser.evaluateJavascript("window.openFromWidget&&openFromWidget("+exams+")",null);
    }
    private final android.database.ContentObserver animationChange=new android.database.ContentObserver(
            new android.os.Handler(android.os.Looper.getMainLooper())){
        @Override public void onChange(boolean selfChange){motionChanged();}
    };
    private boolean watchingMotion;
    private void motionChanged(){
        if(browser==null||!ready||isDestroyed())return;
        boolean reduce=!android.animation.ValueAnimator.areAnimatorsEnabled();
        try{
            reduce|=android.provider.Settings.Global.getFloat(getContentResolver(),
                android.provider.Settings.Global.ANIMATOR_DURATION_SCALE,1f)==0f;
        }catch(SecurityException ignored){}
        browser.evaluateJavascript("window.ttNativeMotion&&ttNativeMotion("+reduce+")",null);
    }
    @Override protected void onResume(){
        motionChanged();
        try{
            getContentResolver().registerContentObserver(android.provider.Settings.Global.getUriFor(
                android.provider.Settings.Global.ANIMATOR_DURATION_SCALE),false,animationChange);
            watchingMotion=true;
        }catch(SecurityException ignored){}

        super.onResume();
        if(browser!=null){browser.onResume();if(ready)browser.evaluateJavascript("window.phoneResume&&phoneResume()",null);}
    }
    @Override protected void onPause(){
        if(watchingMotion){getContentResolver().unregisterContentObserver(animationChange);watchingMotion=false;}
        if(browser!=null)browser.onPause();super.onPause();}
    @Override public void onBackPressed(){
        if(!ready){super.onBackPressed();return;}
        browser.evaluateJavascript("window.phoneBack&&phoneBack()",result->{
            if(!"true".equals(result)&&!isFinishing())moveTaskToBack(true);
        });
    }
    @Override protected void onDestroy(){
        if(picker!=null)picker.onReceiveValue(null);
        if(browser!=null){frame.removeView(browser);browser.removeJavascriptInterface("TimetablePhone");browser.destroy();}
        writer.shutdown();super.onDestroy();
    }
    @Override protected void onActivityResult(int code,int result,Intent data){
        super.onActivityResult(code,result,data);
        if(code==204){
            if(result==RESULT_OK&&data!=null&&browser!=null){
                String qr=data.getStringExtra("qr");
                if(qr!=null&&qr.matches("TT2:[IL]:[0-9.]{7,15}"))browser.evaluateJavascript("window.ttScan&&window.ttScan("+org.json.JSONObject.quote(qr)+")",null);
            }return;
        }
        Uri uri=result==RESULT_OK&&data!=null?data.getData():null;
        if(uri!=null&&!"content".equals(uri.getScheme()))uri=null;
        if(code==OPEN&&picker!=null){picker.onReceiveValue(uri==null?null:new Uri[]{uri});picker=null;}
        if(code!=WRITE)return;
        byte[] bytes=export;export=null;
        if(uri==null)return;
        if(bytes==null){say("Please save the file again");return;}
        final Uri target=uri;
        writer.execute(()->{
            try(OutputStream stream=getContentResolver().openOutputStream(target,"wt")){
                if(stream==null)throw new IOException();
                stream.write(bytes);stream.flush();runOnUiThread(()->say("File saved"));
            }catch(Exception e){runOnUiThread(()->say("Could not save this file"));}
        });
    }
    void scan(){
        if(checkSelfPermission("android.permission.CAMERA")==0)startActivityForResult(new Intent(this,Scanner.class),204);
        else requestPermissions(new String[]{"android.permission.CAMERA"},202);
    }
    @Override public void onRequestPermissionsResult(int code,String[] p,int[] g){
        super.onRequestPermissionsResult(code,p,g);
        if(code==202&&g.length>0&&g[0]==0)scan();
        if(code==203)TimetableWidget.refresh(getApplicationContext());
    }
    final class Phone{
        @JavascriptInterface public String exportAsset(String key){
            if(!"capture".equals(key)&&!"excel".equals(key)&&!"fonts".equals(key))return "";
            try{return TimetableWidget.asset(getApplicationContext(),key+".txt");}
            catch(IOException e){return "";}
        }
        @JavascriptInterface public void scanQR(){runOnUiThread(()->scan());}
        @JavascriptInterface public void allowAlerts(){
            runOnUiThread(()->{if(Build.VERSION.SDK_INT>=33&&checkSelfPermission("android.permission.POST_NOTIFICATIONS")!=0)requestPermissions(new String[]{"android.permission.POST_NOTIFICATIONS"},203);});
        }
        @JavascriptInterface public void openRelease(){
            runOnUiThread(()->{try{startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse("https://github.com/adhamsattorov17102010-creator/Timetable/releases/latest")));}catch(Exception ignored){say("No browser available");}});
        }
        @JavascriptInterface public void checkUpdates(){
            new Thread(()->{
                String tag="";
                try{
                    java.net.HttpURLConnection con=(java.net.HttpURLConnection)new java.net.URL("https://api.github.com/repos/adhamsattorov17102010-creator/Timetable/releases/latest").openConnection();
                    con.setConnectTimeout(6000);con.setReadTimeout(6000);con.setInstanceFollowRedirects(false);
                    con.setRequestProperty("User-Agent","Timetable/2.2");
                    try(InputStream input=con.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){
                        byte[] b=new byte[8192];int n;
                        while((n=input.read(b))!=-1&&out.size()<512000)out.write(b,0,n);
                        String v=new org.json.JSONObject(out.toString("UTF-8")).optString("tag_name");
                        if(v.matches("v?[0-9.]{1,30}"))tag=v;
                    }finally{con.disconnect();}
                }catch(Exception ignored){}
                String result=tag;
                runOnUiThread(()->{if(!isDestroyed())browser.evaluateJavascript("window.ttVersion&&window.ttVersion('"+result+"')",null);});
            }).start();
        }
        @JavascriptInterface public void wifi(String action,String json){
            if(action==null||json==null||json.length()>6100000)return;
            WifiSync.dispatch(PlannerActivity.this,action,json,result->runOnUiThread(()->{
                if(!isDestroyed()&&browser!=null){
                    String escaped=org.json.JSONObject.quote(result).replace("\u2028","\\u2028").replace("\u2029","\\u2029");
                    browser.evaluateJavascript("window.onWifiStatus&&window.onWifiStatus(JSON.parse("+escaped+"))",null);
                }
            }));
        }
        @JavascriptInterface public void theme(boolean dark){runOnUiThread(()->{if(!isDestroyed())chrome(dark);});}
        @JavascriptInterface public void publish(String json){
            if(json==null||json.length()>6000000||writer.isShutdown())return;
            writer.execute(()->{
                Context ctx=getApplicationContext();
                SharedPreferences prefs=TimetableWidget.prefs(ctx);
                if(json.equals(prefs.getString("current",null)))return;
                try{new org.json.JSONObject(json);}catch(Exception e){return;}
                prefs.edit().putString("current",json).apply();
                TimetableWidget.refresh(ctx);
            });
        }
        @JavascriptInterface public void printPage(){
            runOnUiThread(()->{
                if(isDestroyed())return;
                PrintManager pm=(PrintManager)getSystemService(PRINT_SERVICE);
                if(pm!=null)pm.print("Timetable",browser.createPrintDocumentAdapter("Timetable"),null);
            });
        }
        @JavascriptInterface public void save(String kind,String content){
            if(content==null||content.length()>28000000)return;
            String mime,name;
            if("json".equals(kind)){mime="application/json";name="Timetable-backup.json";}
            else if("ics".equals(kind)){mime="text/calendar";name="Timetable.ics";}
            else if("png".equals(kind)){mime="image/png";name="Timetable.png";}
            else return;
            byte[] bytes;
            try{bytes=kind.equals("png")?Base64.decode(content,Base64.DEFAULT):content.getBytes(StandardCharsets.UTF_8);}
            catch(IllegalArgumentException e){return;}
            runOnUiThread(()->{
                if(export!=null||isDestroyed())return;
                export=bytes;
                Intent save=new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType(mime).putExtra(Intent.EXTRA_TITLE,name);
                try{startActivityForResult(save,WRITE);}catch(ActivityNotFoundException ex){export=null;say("File picker unavailable");}
            });
        }
    }
}
