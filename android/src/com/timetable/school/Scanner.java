package com.timetable.school;
import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.hardware.Camera;
import android.view.*;
import android.widget.*;
import com.google.zxing.*;
import com.google.zxing.common.HybridBinarizer;
import com.google.zxing.qrcode.QRCodeReader;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicBoolean;

/** Offline, permission-on-use QR scanner. Frames are processed in memory only. */
@SuppressWarnings("deprecation")
public final class Scanner extends Activity implements SurfaceHolder.Callback {
    private Camera camera;
    private SurfaceView view;
    private final AtomicBoolean working=new AtomicBoolean();
    private final ExecutorService process=Executors.newSingleThreadExecutor();
    private boolean active;
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        FrameLayout layout=new FrameLayout(this);
        layout.setBackgroundColor(0xff071410);view=new SurfaceView(this);view.getHolder().addCallback(this);layout.addView(view);
        TextView caption=new TextView(this);caption.setText("Timetable   ·   Scan the code on Windows\nBack to cancel");
        caption.setGravity(Gravity.CENTER);caption.setTextSize(17);caption.setPadding(16,34,16,34);
        caption.setTextColor(0xffffffff);caption.setBackgroundColor(0xc0102320);
        layout.addView(caption,new FrameLayout.LayoutParams(-1,-2,Gravity.BOTTOM));setContentView(layout);
    }
    @Override public void onResume(){super.onResume();active=true;start();}
    @Override public void onPause(){active=false;stop();super.onPause();}
    @Override public void onDestroy(){process.shutdownNow();super.onDestroy();}
    public void surfaceCreated(SurfaceHolder h){start();}
    public void surfaceChanged(SurfaceHolder h,int f,int w,int height){}
    public void surfaceDestroyed(SurfaceHolder h){stop();}
    private void stop(){
        if(camera!=null){try{camera.setPreviewCallback(null);camera.stopPreview();}catch(Exception ignore){}camera.release();camera=null;}
    }
    private void start(){
        if(!active||camera!=null||!view.getHolder().getSurface().isValid())return;
        try{
            camera=Camera.open();Camera.Parameters opts=camera.getParameters();
            if(opts.getSupportedFocusModes().contains(Camera.Parameters.FOCUS_MODE_CONTINUOUS_PICTURE))opts.setFocusMode(Camera.Parameters.FOCUS_MODE_CONTINUOUS_PICTURE);
            camera.setParameters(opts);camera.setDisplayOrientation(90);camera.setPreviewDisplay(view.getHolder());
            Camera.Size sz=camera.getParameters().getPreviewSize();
            camera.setPreviewCallback((data,c)->{
                if(data==null||!working.compareAndSet(false,true))return;
                byte[] y=java.util.Arrays.copyOf(data,sz.width*sz.height);
                process.execute(()->{
                    try{
                        LuminanceSource src=new PlanarYUVLuminanceSource(y,sz.width,sz.height,0,0,sz.width,sz.height,false);
                        String code=new QRCodeReader().decode(new BinaryBitmap(new HybridBinarizer(src))).getText();
                        if(code.matches("TT2:I:[0-9]{8}|TT2:L:[0-9.]{7,15}"))runOnUiThread(()->{
                            if(active&&!isFinishing()){setResult(RESULT_OK,new Intent().putExtra("qr",code));finish();}
                        });
                    }catch(Exception ignored){}finally{working.set(false);}
                });
            });camera.startPreview();
        }catch(Exception noCamera){stop();Toast.makeText(this,"Camera unavailable. Enter the code manually.",Toast.LENGTH_LONG).show();finish();}
    }
}