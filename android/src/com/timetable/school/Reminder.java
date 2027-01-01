package com.timetable.school;
import android.app.*;
import android.content.*;
import android.os.Build;
import android.content.pm.PackageManager;
import java.time.*;
import java.util.List;
import org.json.JSONObject;

final class Reminder {
    static long time(LocalDate date,int minute){
        return date.atStartOfDay().plusMinutes(minute).atZone(ZoneId.systemDefault()).toInstant().toEpochMilli();
    }
    static String line(Agenda.Event e){return Agenda.Event.format(e.start)+"  "+e.name+(e.room.isEmpty()?"":" · "+e.room);}
    static void show(Context c,NotificationManager nm,String title,String body,int id,boolean pin){
        String ch=pin?"next":"classes";
        NotificationChannel channel=new NotificationChannel(ch,pin?"Next class":"Lessons and exams",pin?NotificationManager.IMPORTANCE_LOW:NotificationManager.IMPORTANCE_DEFAULT);
        if(pin)channel.setLockscreenVisibility(Notification.VISIBILITY_PUBLIC);
        nm.createNotificationChannel(channel);
        Intent i=new Intent(c,PlannerActivity.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP|Intent.FLAG_ACTIVITY_CLEAR_TOP);
        Notification n=new Notification.Builder(c,ch).setContentTitle(title).setContentText(body)
            .setStyle(new Notification.BigTextStyle().bigText(body)).setSmallIcon(R.drawable.alert)
            .setVisibility(pin?Notification.VISIBILITY_PUBLIC:Notification.VISIBILITY_PRIVATE)
            .setColor(0xff0f8661).setOnlyAlertOnce(pin).setOngoing(pin).setAutoCancel(!pin)
            .setContentIntent(PendingIntent.getActivity(c,640,i,PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT)).build();
        try{nm.notify(id,n);}catch(SecurityException denied){}
    }
    static long refresh(Context c,Agenda book,LocalDateTime now){
        NotificationManager nm=c.getSystemService(NotificationManager.class);
        if(nm==null||!nm.areNotificationsEnabled()||Build.VERSION.SDK_INT>=33&&c.checkSelfPermission("android.permission.POST_NOTIFICATIONS")!=PackageManager.PERMISSION_GRANTED)return Long.MAX_VALUE;
        SharedPreferences store=TimetableWidget.prefs(c);
        JSONObject opt=book.options();
        boolean uz="uz".equals(opt.optString("lang"));
        LocalDate day=now.toLocalDate();
        int minute=now.getHour()*60+now.getMinute();
        int lesson=Math.min(180,opt.optInt("lead",5)),exam=Math.min(180,opt.optInt("examLead",30));
        boolean lock=opt.optBoolean("lock"),summary=opt.optBoolean("morning");
        if(!lock)nm.cancel(901);
        if(!lock&&!summary&&lesson<=0&&exam<=0)return Long.MAX_VALUE;
        long current=System.currentTimeMillis(),next=time(day,1440);
        if(lock){
            List<Agenda.Event> soon=book.next(day,minute,0);
            if(soon.isEmpty())nm.cancel(901);
            else{
                Agenda.Event e=soon.get(0);
                String label=e.live(day,minute)?(uz?"Hozir":"Now"):day.equals(e.day)?(uz?"Keyingi":"Up next"):day.plusDays(1).equals(e.day)?(uz?"Ertaga":"Tomorrow"):e.day.toString();
                String body=line(e)+(soon.size()<2?"":"\n"+(uz?"Keyin · ":"Then · ")+line(soon.get(1)));
                show(c,nm,"Timetable · "+label,body,901,true);
                next=Math.min(next,time(e.day,e.live(day,minute)?e.end:e.start));
            }
        }
        if(summary){
            int m=Agenda.minutes(opt.optString("hour"),420,false);
            if(m>minute)next=Math.min(next,time(day,m));
            else if(minute-m<45&&!day.toString().equals(store.getString("summary",""))){
                List<Agenda.Event> events=book.day(day,0);StringBuilder msg=new StringBuilder();
                for(Agenda.Event e:events){if(msg.length()>0)msg.append('\n');msg.append(line(e));}
                show(c,nm,(uz?"Bugun · ":"Today · ")+events.size(),events.isEmpty()?(uz?"Bo‘sh kun":"Free day"):msg.toString(),902,false);
                store.edit().putString("summary",day.toString()).apply();
            }
        }
        for(int offset=0;offset<=1;offset++)for(Agenda.Event e:book.day(day.plusDays(offset),0)){
            int advance=e.exam?exam:lesson;if(advance<=0)continue;
            long instant=time(e.day,e.start-advance),start=time(e.day,e.start);
            if(instant>current){next=Math.min(next,instant);continue;}
            int id=(e.name+e.start+e.exam).hashCode()&0x3fffffff;
            if(current>=start||current-instant>30*60000L||store.getLong("notice"+id,0)==start)continue;
            show(c,nm,e.exam?(uz?"Imtihon":"Upcoming exam"):(uz?"Keyingi dars":"Upcoming lesson"),line(e),id+2000,false);
            store.edit().putLong("notice"+id,start).apply();
        }
        return next;
    }
}