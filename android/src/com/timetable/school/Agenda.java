package com.timetable.school;

import java.time.*;
import java.time.temporal.ChronoUnit;
import java.util.*;
import java.util.regex.*;
import org.json.*;

// The home screen uses local dates. A week starts on Monday. Each event
// retains both minute endpoints even when its storage cell is earlier.
final class Agenda {
    static final String[] MODES={"Auto","Lessons","Exams"};
    private final JSONObject data;
    private final TreeMap<LocalDate,List<Event>> exams=new TreeMap<>();
    private final HashSet<LocalDate> examWeeks=new HashSet<>();
    private static final Pattern clock=Pattern.compile("([0-9]{1,2}):([0-9]{2})");
    static final class Event {
        final LocalDate day;
        final String name,room;
        final int start,end;
        final boolean exam,study;
        Event(LocalDate day, String name, String room, int start, int end, boolean exam){
            this(day,name,room,start,end,exam,false);
        }
        Event(LocalDate day,String name,String room,int start,int end,boolean exam,boolean study){
            this.study=study;
            this.day=day;this.name=name;this.room=room;this.start=start;this.end=end;this.exam=exam;
        }
        boolean valid(){return !name.trim().isEmpty()&&start>=0&&start<end&&end<=1440;}
        boolean live(LocalDate date,int time){return day.equals(date)&&start<=time&&time<end;}
        String range(){return format(start)+" – "+format(end);}
        static String format(int mins){return String.format(Locale.ROOT,"%02d:%02d",mins/60,mins%60);}
    }
    static LocalDate monday(LocalDate d){return d.minusDays(d.getDayOfWeek().getValue()-1);}
    static LocalDate parse(String text){
        try{return LocalDate.parse(text);}catch(DateTimeException e){return null;}
    }
    static JSONObject obj(JSONObject parent,String name){
        JSONObject o=parent.optJSONObject(name);return o==null?new JSONObject():o;
    }
    static JSONArray arr(JSONObject parent,String name){
        JSONArray a=parent.optJSONArray(name);return a==null?new JSONArray():a;
    }
    static int minutes(String s, int fallback, boolean second){
        Matcher m=clock.matcher(s);
        if(!m.find()||(second&&!m.find()))return fallback;
        int h=Integer.parseInt(m.group(1)),min=Integer.parseInt(m.group(2));
        return h>23||min>59?fallback:60*h+min;
    }
    static String value(JSONObject change,JSONObject old,String key,String def){
        return change.optString(key,old.optString(key,def));
    }
    Agenda(JSONObject snapshot){
        data=snapshot;
        JSONArray sets=arr(obj(data,"examState"),"sets");
        for(int i=0;i<sets.length();i++){
            JSONObject set=sets.optJSONObject(i);if(set==null)continue;
            JSONArray rows=arr(set,"rows"),cols=arr(set,"cols");
            JSONObject cells=obj(set,"cells");
            Map<String,LocalDate> dates=new HashMap<>();
            Map<String,Integer> positions=new HashMap<>();
            for(int j=0;j<rows.length();j++){
                JSONObject r=rows.optJSONObject(j);
                if(r!=null)dates.put(r.optString("id"),parse(r.optString("date")));
            }
            for(int j=0;j<cols.length();j++){
                JSONObject c=cols.optJSONObject(j);
                if(c!=null)positions.put(c.optString("id"),j);
            }
            for(Iterator<String> keys=cells.keys();keys.hasNext();){
                String k=keys.next();String[] ids=k.split("\\|",2);
                if(ids.length!=2)continue;
                LocalDate date=dates.get(ids[0]);Integer pos=positions.get(ids[1]);
                JSONObject cell=cells.optJSONObject(k);
                if(cell==null||date==null||pos==null)continue;
                JSONObject first=cols.optJSONObject(pos);
                JSONObject last=cols.optJSONObject(Math.min(cols.length()-1,pos+Math.max(1,cell.optInt("span",1))-1));
                if(first==null||last==null)continue;
                int start=minutes(cell.optString("start"),minutes(first.optString("start"),-1,false),false);
                int end=minutes(cell.optString("end"),minutes(last.optString("end"),-1,false),false);
                Event e=new Event(date,cell.optString("subject"),cell.optString("room"),start,end,true);
                if(e.valid()){
                    List<Event> day=exams.computeIfAbsent(date,x->new ArrayList<>());
                    boolean duplicate=false;
                    for(Event v:day)if(v.start==start&&v.end==end&&v.name.equals(e.name)&&v.room.equals(e.room))duplicate=true;
                    if(!duplicate)day.add(e);
                    examWeeks.add(monday(date));
                }
            }
        }
        for(List<Event> day:exams.values())day.sort(Comparator.comparingInt(x->x.start));
    }
    String holiday(LocalDate date){
        String iso=date.toString();JSONArray list=arr(data,"holidays");
        for(int i=0;i<list.length();i++){
            JSONObject h=list.optJSONObject(i);
            if(h!=null&&h.optString("start").compareTo(iso)<=0&&h.optString("end").compareTo(iso)>=0){
                String name=h.optString("name").trim();
                return name.isEmpty()?"Holiday":name;
            }
        }
        return "";
    }
    JSONObject options(){return obj(obj(data,"prefs"),"tt2");}
    boolean examOnly(LocalDate date){
        LocalDate first=parse(options().optString("from")),last=parse(options().optString("until"));
        return first!=null&&last!=null&&!date.isBefore(first)&&!date.isAfter(last);
    }
    boolean weekB(LocalDate date){
        JSONObject ab=obj(data,"abState");
        if(!ab.optBoolean("enabled")||data.optJSONObject("templateB")==null)return false;
        String override=obj(ab,"types").optString(date.toString());
        if(!override.isEmpty())return override.equals("B");
        LocalDate anchor=parse(ab.optString("start"));
        return anchor!=null&&Math.round(ChronoUnit.DAYS.between(anchor,date)/7.0)%2!=0;
    }
    List<Event> day(LocalDate date,int mode){
        if(mode==2)
            return exams.getOrDefault(date,Collections.emptyList());
        List<Event> events=new ArrayList<>();
        if(mode==0)events.addAll(exams.getOrDefault(date,Collections.emptyList()));
        int weekday=date.getDayOfWeek().getValue();
        
        String iso=date.toString();
        JSONArray holidays=arr(data,"holidays");
        for(int i=0;i<holidays.length();i++){
            JSONObject h=holidays.optJSONObject(i);
            if(h!=null&&h.optString("start").compareTo(iso)<=0&&h.optString("end").compareTo(iso)>=0){
                JSONArray slots=arr(h,"study");
                for(int j=0;j<slots.length();j++){
                    JSONObject v=slots.optJSONObject(j);if(v==null||v.optInt("day")!=weekday)continue;
                    Event study=new Event(date,v.optString("subject"),v.optString("room"),minutes(v.optString("start"),-1,false),minutes(v.optString("end"),-1,false),false,true);
                    if(study.valid())events.add(study);
                }
                events.sort(Comparator.comparingInt(x->x.start));return events;
            }
        }
        if((mode==0&&examOnly(date))||(weekday==6&&!data.optBoolean("showSaturday")))return events;
        JSONObject d=obj(data,weekB(monday(date))?"templateB":"templateA");
        JSONArray periods=arr(data,"periods"),rows=arr(d,"scheduleLayout");
        JSONObject changes=obj(obj(obj(data,"weekOverrides"),iso),"cells"),entries=obj(d,"cellData");
        for(int i=0;i<rows.length();i++){
            JSONObject row=rows.optJSONObject(i);
            if(row==null||row.optInt("weekdayIndex")!=weekday)continue;
            int p=0;
            JSONArray cells=arr(row,"cells");
            for(int j=0;j<cells.length();j++){
                JSONObject block=cells.optJSONObject(j);if(block==null)continue;
                int first=p;p+=Math.max(1,block.optInt("span",1));
                JSONObject one=obj(changes,String.valueOf(j));
                if(one.optBoolean("cancelled"))continue;
                JSONObject base=obj(entries,i+"-"+j),change=obj(one,"data");
                String name=value(change,base,"customName",block.optString("name")).trim();
                if(name.isEmpty())continue;
                JSONObject a=periods.optJSONObject(first),z=periods.optJSONObject(p-1);
                if(a==null||z==null)continue;
                String last=z.optString("time");
                int defStart=minutes(a.optString("time"),510+55*first,false);
                int defEnd=minutes(last,minutes(last,defStart,false)+45,true);
                int start=minutes(value(change,base,"customStart",""),defStart,false);
                int end=minutes(value(change,base,"customEnd",""),defEnd,false);
                if(end<=start)end=Math.min(start+45,1439);
                Event e=new Event(date,name,value(change,base,"room",""),start,end,false);
                if(e.valid())events.add(e);
            }
        }
        events.sort(Comparator.comparingInt(x->x.start));
        return events;
    }
    List<Event> next(LocalDate date,int minute,int mode){
        List<Event> result=new ArrayList<>(2);
        if(mode==2){
            for(List<Event> list:exams.tailMap(date,true).values()){
                for(Event e:list)if(!e.day.equals(date)||e.end>minute){result.add(e);if(result.size()==2)return result;}
            }
        }else{
            for(int i=0;i<370&&result.size()<2;i++){
                for(Event e:day(date.plusDays(i),mode)){
                    if(i==0&&e.end<=minute)continue;
                    result.add(e);if(result.size()==2)break;
                }
            }
        }
        return result;
    }
}
