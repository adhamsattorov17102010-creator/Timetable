package com.timetable.school;
import android.app.job.*;
public final class SyncJob extends JobService {
    @Override public boolean onStartJob(JobParameters p){
        WifiSync.dispatch(this,"background","{}",json->jobFinished(p,false));return true;
    }
    @Override public boolean onStopJob(JobParameters p){return false;}
}
