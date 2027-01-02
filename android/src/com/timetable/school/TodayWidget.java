package com.timetable.school;

import android.app.PendingIntent;
import android.appwidget.*;
import android.content.*;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.widget.RemoteViews;
import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.*;
import org.json.JSONObject;

/** A full, scrollable local day. This is independent of the compact widget's mode. */
public final class TodayWidget extends AppWidgetProvider {
    @Override public void onUpdate(Context c,AppWidgetManager mgr,int[] ids){TimetableWidget.refresh(c);}
    @Override public void onDisabled(Context c){TimetableWidget.refresh(c);}
    @Override public void onAppWidgetOptionsChanged(Context c,AppWidgetManager mgr,int id,Bundle options){TimetableWidget.refresh(c);}

    static Agenda read(Context c) throws Exception {
        String data=TimetableWidget.prefs(c).getString("current",null);
        return new Agenda(new JSONObject(data==null?TimetableWidget.asset(c,"starter.json"):data));
    }
    static int render(Context c,AppWidgetManager mgr,int[] ids,Agenda book,LocalDate today,int minute){
        if(ids.length==0)return 1440;
        List<Agenda.Event> rows=book.day(today,0);
        int change=1440;
        for(Agenda.Event e:rows){
            if(e.start>minute)change=Math.min(change,e.start);
            if(e.end>minute)change=Math.min(change,e.end);
        }
        JSONObject opts=book.options();
        boolean uz="uz".equals(opts.optString("lang"));
        String holiday=book.holiday(today);
        String date=today.format(DateTimeFormatter.ofPattern("EEE, d MMM",Locale.forLanguageTag(uz?"uz-UZ":"en-GB")));
        boolean inline=Build.VERSION.SDK_INT>=31&&rows.size()<=36;
        int chars=0;
        for(Agenda.Event e:rows)chars+=e.name.length()+e.room.length();
        inline=inline&&chars<=12000;
        for(int id:ids){
            RemoteViews v=new RemoteViews(c.getPackageName(),R.layout.today);
            int alpha=Math.max(0,Math.min(100,opts.optInt("alpha",0)));
            if(alpha>0||opts.optBoolean("amoled"))
                v.setInt(R.id.agenda_root,"setBackgroundColor",((100-alpha)*255/100<<24)|(opts.optBoolean("amoled")?0:0x102A27));
            v.setTextViewText(R.id.agenda_date,(uz?"Bugun":"Today")+"  ·  "+date);
            v.setTextViewText(R.id.agenda_count,Integer.toString(rows.size()));
            v.setContentDescription(R.id.agenda_count,rows.size()+(uz?" ta mashg‘ulot":" events today"));
            v.setViewVisibility(R.id.agenda_break,holiday.isEmpty()?View.GONE:View.VISIBLE);
            v.setTextViewText(R.id.agenda_break,holiday.isEmpty()?"":holiday+(uz?"  ·  Darslar to‘xtatilgan":"  ·  Lessons paused"));
            v.setTextViewText(R.id.agenda_empty,holiday.isEmpty()?
                    (uz?"Bugun mashg‘ulotlar yo‘q":"No lessons or exams today"):
                    (uz?"Bugun dam olish kuni":"Enjoy your day off"));
            Intent open=new Intent(c,PlannerActivity.class).setAction(c.getPackageName()+".OPEN_TODAY")
                .putExtra("exams",false).addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP|Intent.FLAG_ACTIVITY_SINGLE_TOP);
            PendingIntent tap=PendingIntent.getActivity(c,id,open,PendingIntent.FLAG_UPDATE_CURRENT|PendingIntent.FLAG_IMMUTABLE);
            v.setOnClickPendingIntent(R.id.agenda_head,tap);
            v.setOnClickPendingIntent(R.id.agenda_empty,tap);
            v.setOnClickPendingIntent(R.id.agenda_break,tap);
            v.setPendingIntentTemplate(R.id.agenda_list,tap);
            v.setEmptyView(R.id.agenda_list,R.id.agenda_empty);
            if(inline)fill(c,v,rows,today,minute,uz);
            else {
                Intent adapter=new Intent(c,TodayService.class).setData(Uri.parse("timetable://today/"+id));
                v.setRemoteAdapter(R.id.agenda_list,adapter);
            }
            mgr.updateAppWidget(id,v);
        }
        if(!inline)mgr.notifyAppWidgetViewDataChanged(ids,R.id.agenda_list);
        return change;
    }
    @android.annotation.TargetApi(31)
    private static void fill(Context c,RemoteViews parent,List<Agenda.Event> events,LocalDate date,int minute,boolean uz){
        RemoteViews.RemoteCollectionItems.Builder items=new RemoteViews.RemoteCollectionItems.Builder();
        items.setViewTypeCount(1).setHasStableIds(false);
        for(int i=0;i<events.size();i++)items.addItem(i,row(c,events.get(i),date,minute,uz));
        parent.setRemoteAdapter(R.id.agenda_list,items.build());
    }
    static RemoteViews row(Context c,Agenda.Event e,LocalDate date,int minute,boolean uz){
        RemoteViews r=new RemoteViews(c.getPackageName(),R.layout.today_row);
        boolean active=e.live(date,minute),past=e.end<=minute;
        int color=active?0xff8ce4bc:past?0xffa0b7af:e.exam?0xffffc781:e.study?0xffafc9ff:0xffc6e6d7;
        String kind=e.exam?(uz?"Imtihon":"Exam"):e.study?(uz?"Mustaqil ta’lim":"Self-study"):(uz?"Dars":"Lesson");
        String meta=(active?(uz?"Hozir  ·  ":"Now  ·  "):past?"✓  ":"")+kind+(e.room.trim().isEmpty()?"":"  ·  "+e.room);
        r.setTextViewText(R.id.agenda_time,Agenda.Event.format(e.start)+"\n"+Agenda.Event.format(e.end));
        r.setTextViewText(R.id.agenda_name,e.name);
        r.setTextViewText(R.id.agenda_meta,meta);
        r.setTextColor(R.id.agenda_name,past?0xffb4c7bf:0xfffbfffe);
        r.setTextColor(R.id.agenda_meta,color);r.setTextColor(R.id.agenda_time,color);
        r.setInt(R.id.agenda_stripe,"setBackgroundColor",color);
        r.setContentDescription(R.id.agenda_entry,e.range()+", "+e.name+", "+meta);
        r.setOnClickFillInIntent(R.id.agenda_entry,new Intent());
        return r;
    }
}
