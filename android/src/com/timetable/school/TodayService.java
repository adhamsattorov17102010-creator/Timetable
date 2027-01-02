package com.timetable.school;

import android.content.Intent;
import android.widget.RemoteViews;
import android.widget.RemoteViewsService;
import java.time.*;
import java.util.*;

/** API 26–30 and long lists use a factory to avoid truncating the schedule or IPC limits. */
public final class TodayService extends RemoteViewsService {
    @Override public RemoteViewsFactory onGetViewFactory(Intent intent){
        return new RemoteViewsFactory(){
            private List<Agenda.Event> rows=Collections.emptyList();
            private boolean uz;
            private LocalDate date;
            @Override public void onCreate(){onDataSetChanged();}
            @Override public void onDataSetChanged(){
                date=LocalDate.now();
                try{
                    Agenda book=TodayWidget.read(TodayService.this);
                    uz="uz".equals(book.options().optString("lang"));
                    rows=book.day(date,0);
                }catch(Exception e){rows=Collections.emptyList();}
            }
            @Override public int getCount(){return rows.size();}
            @Override public RemoteViews getViewAt(int i){
                if(i<0||i>=rows.size())return null;
                LocalTime t=LocalTime.now();
                return TodayWidget.row(TodayService.this,rows.get(i),date,t.getHour()*60+t.getMinute(),uz);
            }
            @Override public int getViewTypeCount(){return 1;}
            @Override public RemoteViews getLoadingView(){return null;}
            @Override public long getItemId(int i){return i;}
            @Override public boolean hasStableIds(){return false;}
            @Override public void onDestroy(){rows=Collections.emptyList();}
        };
    }
}
