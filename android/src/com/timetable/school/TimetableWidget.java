package com.timetable.school;

import android.app.*;
import android.appwidget.*;
import android.content.*;
import android.widget.RemoteViews;
import java.io.*;
import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.*;
import org.json.JSONObject;

public final class TimetableWidget extends AppWidgetProvider {
    static final String MODE="com.timetable.school.CHANGE_MODE",REFRESH="com.timetable.school.REFRESH";
    private static final String EXTRA="widget";
    static SharedPreferences prefs(Context c){return c.getSharedPreferences("timetable",Context.MODE_PRIVATE);}
    static String asset(Context c,String name)throws IOException {
        try(InputStream in=c.getAssets().open(name);ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[32768];int count;
            while((count=in.read(buf))!=-1)out.write(buf,0,count);
            return out.toString("UTF-8");
        }
    }
    private static PendingIntent signal(Context c,String action,int id){
        Intent it=new Intent(c,TimetableWidget.class).setAction(action).putExtra(EXTRA,id);
        return PendingIntent.getBroadcast(c,id,it,PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE);
    }
    @Override public void onUpdate(Context c, AppWidgetManager manager, int[] ids){refresh(c);}
    @Override public void onReceive(Context c,Intent intent){
        String action=intent.getAction();
        if(MODE.equals(action)){
            int id=intent.getIntExtra(EXTRA,-1);
            if(id<0)return;
            String key="mode-"+id;
            prefs(c).edit().putInt(key,(prefs(c).getInt(key,0)+1)%3).apply();
            refresh(c);
        }else if(REFRESH.equals(action)||Intent.ACTION_TIME_CHANGED.equals(action)||Intent.ACTION_TIMEZONE_CHANGED.equals(action)
                 ||Intent.ACTION_DATE_CHANGED.equals(action)||Intent.ACTION_MY_PACKAGE_REPLACED.equals(action)){
            refresh(c);
        }else super.onReceive(c,intent);
    }
    @Override public void onDeleted(Context c,int[] ids){
        SharedPreferences.Editor e=prefs(c).edit();
        for(int id:ids)e.remove("mode-"+id);
        e.apply();
    }
    @Override public void onDisabled(Context c){
        AlarmManager manager=(AlarmManager)c.getSystemService(Context.ALARM_SERVICE);
        if(manager!=null)manager.cancel(signal(c,REFRESH,0));
    }
    static String dateLabel(LocalDate now,LocalDate day){
        if(now.equals(day))return "Today";
        if(now.plusDays(1).equals(day))return "Tomorrow";
        return day.format(DateTimeFormatter.ofPattern("EEE d MMM",Locale.ENGLISH));
    }
    static void refresh(Context c){
        AppWidgetManager mgr=AppWidgetManager.getInstance(c);if(mgr==null)return;
        int[] ids=mgr.getAppWidgetIds(new ComponentName(c,TimetableWidget.class));
        if(ids.length==0)return;
        SharedPreferences pref=prefs(c);
        Agenda book;
        try{
            String saved=pref.getString("current",null);
            book=new Agenda(new JSONObject(saved==null?asset(c,"starter.json"):saved));
        }catch(Exception e){return;}
        LocalDateTime now=LocalDateTime.now();
        LocalDate today=now.toLocalDate();
        int minute=now.getHour()*60+now.getMinute(), boundary=1440;
        for(int id:ids){
            int mode=pref.getInt("mode-"+id,0);
            RemoteViews view=new RemoteViews(c.getPackageName(),R.layout.widget);
            view.setTextViewText(R.id.mode,Agenda.MODES[mode]+"  ›");
            view.setContentDescription(R.id.mode,Agenda.MODES[mode]+". Tap to switch timetable mode.");
            view.setOnClickPendingIntent(R.id.mode,signal(c,MODE,id));
            List<Agenda.Event> list=book.next(today,minute,mode);
            String label="TIMETABLE",title=mode==2?"No upcoming exams":"No events scheduled";
            String timing="Tap to open your timetable",next=mode==2?"Switch to Lessons for your classes":"Plan your week";
            boolean openExams=mode==2;
            if(!list.isEmpty()){
                Agenda.Event first=list.get(0);
                boolean ongoing=first.live(today,minute);
                openExams=first.exam;
                label=(ongoing?"NOW":"NEXT")+"   ·   "+dateLabel(today,first.day).toUpperCase(Locale.ENGLISH);
                if(first.exam)label+="   ·   EXAM";
                title=first.name;
                timing=first.range()+(first.room.isEmpty()?"":"   ·   "+first.room);
                next="Open full timetable  ›";
                if(list.size()>1){
                    Agenda.Event second=list.get(1);
                    boolean overlap=first.day.equals(second.day)&&second.start<first.end;
                    String when=first.day.equals(second.day)?"":dateLabel(today,second.day)+"  ";
                    next=(overlap?"Overlaps  ·  ":"Then  ·  ")+when+Agenda.Event.format(second.start)+"  "+second.name;
                }
                for(Agenda.Event e:list)if(e.day.equals(today)){
                    if(e.start>minute)boundary=Math.min(boundary,e.start);
                    if(e.end>minute)boundary=Math.min(boundary,e.end);
                }
            }
            view.setTextViewText(R.id.context,label);view.setTextViewText(R.id.subject,title);
            view.setTextViewText(R.id.timing,timing);view.setTextViewText(R.id.following,next);
            Intent open=new Intent(c,PlannerActivity.class).setAction("com.timetable.school.OPEN")
                .putExtra("exams",openExams).addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP|Intent.FLAG_ACTIVITY_SINGLE_TOP);
            view.setOnClickPendingIntent(R.id.widget,PendingIntent.getActivity(c,id,open,
                PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE));
            mgr.updateAppWidget(id,view);
        }
        long at=today.atStartOfDay().plusMinutes(boundary).atZone(ZoneId.systemDefault()).toInstant().toEpochMilli();
        AlarmManager alarm=(AlarmManager)c.getSystemService(Context.ALARM_SERVICE);
        if(alarm!=null)alarm.set(AlarmManager.RTC,Math.max(at,System.currentTimeMillis()+1500),signal(c,REFRESH,0));
    }
}
