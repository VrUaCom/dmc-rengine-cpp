package com.vruacom.rengine.lsg;
import android.app.*;
import android.content.Intent;
import android.webkit.*;
import android.util.Base64;
public final class InspectorActivity extends Activity {
    private WebView web;
    private static native byte[] project(byte[] values, byte[] spacing, byte[] faces, float skin, int level);
    private static boolean ready;
    static {
        try { System.loadLibrary("rengine_lsg"); ready=true; }
        catch(UnsatisfiedLinkError unavailable){ ready=false; }
    }
    public final class Bridge {
        private byte[] spacing,faces;
        @JavascriptInterface public boolean configure(String h, String t){
            if(!ready||h==null||t==null||h.length()>90000||t.length()>530000)return false;
            try {
                spacing=Base64.decode(h,Base64.NO_WRAP);
                faces=Base64.decode(t,Base64.NO_WRAP);
                return true;
            }catch(IllegalArgumentException ex){return false;}
        }
        @JavascriptInterface public String fascia(String input, float skin, int level){
            if(!ready||input==null||input.length()>270000||spacing==null||faces==null)return "";
            try {
                byte[] result=project(Base64.decode(input,Base64.NO_WRAP),spacing,faces,skin,level);
                return result==null?"":Base64.encodeToString(result,Base64.NO_WRAP);
            }catch(IllegalArgumentException | UnsatisfiedLinkError ex){return "";}
        }
        @JavascriptInterface public void openViewer() {
            runOnUiThread(new Runnable(){ public void run(){
                startActivity(new Intent(InspectorActivity.this,NativeActivity.class));
            }});
        }
    }
    @Override public void onCreate(android.os.Bundle state){
        super.onCreate(state);
        web=new WebView(this);
        web.setBackgroundColor(0xff0c1926);
        web.setFitsSystemWindows(true);
        WebSettings settings=web.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setAllowContentAccess(false);
        settings.setAllowFileAccess(false);
        settings.setBlockNetworkLoads(true);
        web.setWebViewClient(new WebViewClient(){
            @Override public boolean shouldOverrideUrlLoading(WebView w,WebResourceRequest r){ return true; }
        });
        web.addJavascriptInterface(new Bridge(),"Rengine");
        setContentView(web);
        web.loadUrl("file:///android_asset/asg.html");
    }
    @Override protected void onPause(){web.onPause();super.onPause();}
    @Override protected void onResume(){super.onResume();web.onResume();}
    @Override protected void onDestroy(){web.destroy();super.onDestroy();}
}
