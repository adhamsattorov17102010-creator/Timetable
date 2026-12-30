package com.timetable.school;
import android.app.job.*;
import android.content.*;
import org.json.*;
import java.util.concurrent.*;

final class WifiSync {
    static final int JOB=37927;
    static final ExecutorService worker=Executors.newSingleThreadExecutor();
    static Station station;
    interface Reply {void show(String json);}
    static void schedule(Context ctx,boolean linked){
        try{
            JobScheduler jobs=(JobScheduler)ctx.getSystemService(Context.JOB_SCHEDULER_SERVICE);
            if(!linked){jobs.cancel(JOB);return;}
            if(jobs.getPendingJob(JOB)!=null)return;
            jobs.schedule(new JobInfo.Builder(JOB,new ComponentName(ctx,SyncJob.class))
                .setRequiredNetworkType(JobInfo.NETWORK_TYPE_ANY).setPeriodic(15*60*1000L).setPersisted(true).build());
        }catch(Exception ignored){}
    }
    static void dispatch(Context context,String cmd,String msg,Reply reply){
        Context ctx=context.getApplicationContext();
        worker.execute(()->{
            String output="{\"state\":\"saveFailed\"}";
            try{
                SharedPreferences prefs=ctx.getSharedPreferences("paired_pc",Context.MODE_PRIVATE);
                if(station==null)station=new Station(Vault.open(prefs.getString("sync","{}")));
                String before=station.save();
                boolean linked=station.linked();
                JSONObject arg=new JSONObject(msg);
                JSONObject result=station.run(cmd,arg);
                String after=station.save();
                if(!before.equals(after)&&!prefs.edit().putString("sync",after).commit()){
                    station=new Station(before);throw new Exception();
                }
                if("edit".equals(cmd)&&station.cfg.has("cloud")&&station.cfg.optBoolean("dirty")){
                    dispatch(ctx,"tick",new JSONObject().put("seq",arg.optInt("seq",-1)).toString(),reply);
                }
                if(linked!=station.linked()||"boot".equals(cmd))schedule(ctx,station.linked());
                if(result.has("data")&&!before.equals(after)){
                    try{
                        JSONObject current=result.getJSONObject("data");
                        JSONObject local=station.cfg.optJSONObject("local");
                        if(local!=null){
                            current=new JSONObject(current.toString());
                            current.put("appMode",local.optString("appMode","regular"));
                        }
                        TimetableWidget.prefs(ctx).edit().putString("current",current.toString()).apply();
                        TimetableWidget.refresh(ctx);
                    }catch(Exception ignored){}
                }
                output=result.put("seq",arg.optInt("seq",-1)).toString();
            }catch(Exception ignored){}
            if(reply!=null)reply.show(output);
        });
    }
}
