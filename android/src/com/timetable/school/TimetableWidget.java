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
                 ||Intent.ACTION_BOOT_COMPLETED.equals(action)||Intent.ACTION_DATE_CHANGED.equals(action)||Intent.ACTION_MY_PACKAGE_REPLACED.equals(action)){
            refresh(c);
        }else super.onReceive(c,intent);
    }
    @Override public void onDeleted(Context c,int[] ids){
        SharedPreferences.Editor e=prefs(c).edit();
        for(int id:ids)e.remove("mode-"+id);
        e.apply();
    }
    @Override public void onAppWidgetOptionsChanged(Context c,AppWidgetManager m,int id,android.os.Bundle options){refresh(c);}
    @Override public void onDisabled(Context c){
        AlarmManager manager=(AlarmManager)c.getSystemService(Context.ALARM_SERVICE);
        refresh(c);
    }
    static String dateLabel(LocalDate now,LocalDate day){
        if(now.equals(day))return "Today";
        if(now.plusDays(1).equals(day))return "Tomorrow";
        return day.format(DateTimeFormatter.ofPattern("EEE d MMM",Locale.ENGLISH));
    }
    static void refresh(Context c){
        AppWidgetManager mgr=AppWidgetManager.getInstance(c);if(mgr==null)return;
        int[] ids=mgr.getAppWidgetIds(new ComponentName(c,TimetableWidget.class));
        
        SharedPreferences pref=prefs(c);
        Agenda book;
        try{
            String saved=pref.getString("current",null);
            book=new Agenda(new JSONObject(saved==null?asset(c,"starter.json"):saved));
        }catch(Exception e){return;}
        LocalDateTime now=LocalDateTime.now();
        LocalDate today=now.toLocalDate();
        int minute=now.getHour()*60+now.getMinute();
        int[] todayIds=mgr.getAppWidgetIds(new ComponentName(c,TodayWidget.class));
        boolean noWidgets=ids.length==0&&todayIds.length==0;
        int boundary=TodayWidget.render(c,mgr,todayIds,book,today,minute);
        JSONObject opt=book.options();
        boolean uz="uz".equals(opt.optString("lang"));
        long alertAt=Reminder.refresh(c,book,now);
        for(int id:ids){
            int mode=pref.getInt("mode-"+id,0);
            RemoteViews view=new RemoteViews(c.getPackageName(),R.layout.widget);
            view.setTextViewText(R.id.mode,(uz?new String[]{"Avto","Dars","Imtihon"}[mode]:Agenda.MODES[mode])+"  ›");
            view.setContentDescription(R.id.mode,Agenda.MODES[mode]+". Tap to switch timetable mode.");
            view.setOnClickPendingIntent(R.id.mode,signal(c,MODE,id));
            String pause=mode==2?"":book.holiday(today);
            List<Agenda.Event> list=book.next(today,minute,mode);
            if(!pause.isEmpty()&&!list.isEmpty()&&!today.equals(list.get(0).day))list=Collections.emptyList();
            String label="TIMETABLE",title=mode==2?"No upcoming exams":"No events scheduled";
            String timing="Tap to open your timetable",next=mode==2?"Switch to Lessons for your classes":"Plan your week";
            boolean openExams=mode==2;
            android.os.Bundle size=mgr.getAppWidgetOptions(id);
            int width=size.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH,250);
            int height=size.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_HEIGHT,150);
            String layout=opt.optString("layout","auto");
            boolean mini="mini".equals(layout)||("auto".equals(layout)&&(width<230||height<128));
            int alpha=Math.max(0,Math.min(100,opt.optInt("alpha",0)));
            if(alpha!=0||opt.optBoolean("amoled"))view.setInt(R.id.widget,"setBackgroundColor",((100-alpha)*255/100<<24)|(opt.optBoolean("amoled")?0:0x102A27));
            view.setTextViewTextSize(R.id.subject,android.util.TypedValue.COMPLEX_UNIT_SP,mini?16:width>320?25:20);
            view.setViewVisibility(R.id.following,mini?8:0);
            view.setViewVisibility(R.id.progress,8);
            if(uz){title=mode==2?"Imtihonlar yo‘q":"Darslar yo‘q";timing="Jadvalni ochish";next="Timetable";}
            if(!pause.isEmpty()&&list.isEmpty()){
                title=pause;label=uz?"BUGUN":"TODAY";
                timing=uz?"Darslar to‘xtatilgan":"Regular lessons paused";
                next=uz?"Jadvalni ochish  ›":"Open full timetable  ›";
            }
            if(!list.isEmpty()){
                Agenda.Event first=list.get(0);
                boolean ongoing=first.live(today,minute);
                openExams=first.exam;
                label=(ongoing?"NOW":"NEXT")+"   ·   "+dateLabel(today,first.day).toUpperCase(Locale.ENGLISH);
                if(first.exam)label+="   ·   EXAM";
                if(uz)label=(ongoing?"HOZIR":"KEYINGI")+" · "+(first.day.equals(today)?"BUGUN":first.day.equals(today.plusDays(1))?"ERTAGA":first.day.toString())+(first.exam?" · IMTIHON":"");
                if(ongoing){
                    view.setViewVisibility(R.id.progress,0);
                    view.setProgressBar(R.id.progress,100,(minute-first.start)*100/Math.max(1,first.end-first.start),false);
                    boundary=Math.min(boundary,minute+1);
                }
                title=first.name;
                timing=first.range()+(first.room.isEmpty()?"":"   ·   "+first.room);
                next=uz?"Jadvalni ochish  ›":"Open full timetable  ›";
                if(list.size()>1){
                    Agenda.Event second=list.get(1);
                    boolean overlap=first.day.equals(second.day)&&second.start<first.end;
                    String when=first.day.equals(second.day)?"":dateLabel(today,second.day)+"  ";
                    next=(uz?(overlap?"Bir vaqtda · ":"Keyin · "):(overlap?"Overlaps  ·  ":"Then  ·  "))+when+Agenda.Event.format(second.start)+"  "+second.name;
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
        if(alarm!=null){
            PendingIntent event=signal(c,REFRESH,0);
            if(noWidgets&&alertAt==Long.MAX_VALUE){alarm.cancel(event);return;}
            if(alertAt<=at||noWidgets)alarm.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP,Math.max(alertAt,System.currentTimeMillis()+1500),event);
            else alarm.set(AlarmManager.RTC,Math.max(at,System.currentTimeMillis()+1500),event);
        }
    }
}
