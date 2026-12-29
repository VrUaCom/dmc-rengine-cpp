package com.vruacom.rengine.lsg;
import android.app.*;
import android.content.Intent;
import android.webkit.*;
import android.util.Base64;
public final class InspectorActivity extends Activity {
    private static final int OPEN=1, SAVE=2, MOST=96<<20;
    private WebView web;
    private ValueCallback<android.net.Uri[]> chosen;
    private byte[] pending;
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
        /** Asks where to keep a file made in the page: a WebView has no downloads of its own. */
        @JavascriptInterface public boolean save(final String name, String data){
            if(name==null||data==null||data.length()>MOST)return false;
            final byte[] bytes;
            try { bytes=Base64.decode(data,Base64.NO_WRAP); }catch(IllegalArgumentException ex){return false;}
            runOnUiThread(new Runnable(){ public void run(){
                if(pending!=null)return;
                pending=bytes;
                try {
                    startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                        .setType(name.endsWith(".png")?"image/png":"application/octet-stream").putExtra(Intent.EXTRA_TITLE,name),SAVE);
                }catch(android.content.ActivityNotFoundException ex){pending=null;tell("Немає програми для вибору місця");}
            }});
            return true;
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
        web.setWebChromeClient(new WebChromeClient(){
            @Override public boolean onShowFileChooser(WebView w,ValueCallback<android.net.Uri[]> back,FileChooserParams how){
                if(chosen!=null)chosen.onReceiveValue(null);
                chosen=back;
                String[] types=how.getAcceptTypes();
                boolean picture=types!=null&&types.length>0&&types[0].startsWith("image/");
                try {
                    startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType(picture?"image/*":"*/*"),OPEN);
                }catch(android.content.ActivityNotFoundException ex){chosen=null;return false;}
                return true;
            }
        });
        web.addJavascriptInterface(new Bridge(),"Rengine");
        setContentView(web);
        web.loadUrl("file:///android_asset/asg.html");
    }
    private void tell(String words){android.widget.Toast.makeText(this,words,android.widget.Toast.LENGTH_LONG).show();}
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        android.net.Uri uri=result==RESULT_OK&&data!=null?data.getData():null;
        if(request==OPEN&&chosen!=null){
            chosen.onReceiveValue(uri==null?null:new android.net.Uri[]{uri});chosen=null;
        }else if(request==SAVE&&pending!=null){
            final byte[] bytes=pending;pending=null;
            if(uri==null)return;
            try(java.io.OutputStream out=getContentResolver().openOutputStream(uri,"wt")){
                if(out==null)throw new java.io.IOException("no stream");
                out.write(bytes);out.flush();
            }catch(java.io.IOException|SecurityException ex){tell("Не вдалося зберегти файл");return;}
            tell("Файл збережено");
        }
    }
    @Override protected void onPause(){web.onPause();super.onPause();}
    @Override protected void onResume(){super.onResume();web.onResume();}
    @Override protected void onDestroy(){web.destroy();super.onDestroy();}
}
