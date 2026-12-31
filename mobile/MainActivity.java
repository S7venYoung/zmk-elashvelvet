package xyz.velvetstudio.link;

import android.os.Bundle;
import android.animation.Animator;
import android.animation.ValueAnimator;
import android.os.Build;
import com.google.android.material.transition.MaterialFadeThrough;
import android.view.View;
import android.view.ViewGroup;
import android.widget.LinearLayout;
import android.webkit.JavascriptInterface;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowInsetsCompat;
import com.getcapacitor.BridgeActivity;
import com.google.android.material.bottomnavigation.BottomNavigationView;
import com.google.android.material.button.MaterialButton;
import com.google.android.material.button.MaterialButtonToggleGroup;
import com.google.android.material.navigation.NavigationBarView;

public class MainActivity extends BridgeActivity {
    private BottomNavigationView tabs;
    private MaterialButtonToggleGroup periods;
    private int period, current, revision;
    private Animator entering;
    private boolean motionAllowed() {
        return Build.VERSION.SDK_INT>=26 ? ValueAnimator.areAnimatorsEnabled() :
            android.provider.Settings.Global.getFloat(getContentResolver(),
                android.provider.Settings.Global.ANIMATOR_DURATION_SCALE,1f)>0;
    }
    private void updateMotion(){
        bridge.getWebView().evaluateJavascript("window.setMotion?.("+motionAllowed()+")",null);
    }
    @Override public void onResume(){
        super.onResume();
        if(bridge!=null)updateMotion();
    }
    private void select(int index) {
        periods.setVisibility(index==1?View.VISIBLE:View.GONE);
        View page=bridge.getWebView();
        boolean animate=current!=index && motionAllowed();
        current=index;
        int ticket=++revision;
        if(entering!=null)entering.cancel();
        page.setAlpha(1f);page.setScaleX(1f);page.setScaleY(1f);
        updateMotion();
        bridge.getWebView().evaluateJavascript("window.nativePage?.("+index+","+period+")",ignored->{
            if(!animate || ticket!=revision || !page.isAttachedToWindow())return;
            MaterialFadeThrough transition=new MaterialFadeThrough();
            entering=transition.onAppear((ViewGroup)page.getParent(),page,null,null);
            if(entering!=null){
                entering.setDuration(210);
                entering.setInterpolator(new android.view.animation.PathInterpolator(.2f,0f,0f,1f));
                entering.start();
            }
        });
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        if(bridge==null)return;
        ViewGroup content=findViewById(android.R.id.content);
        View pane=content.getChildAt(0);
        content.removeView(pane);
        LinearLayout root=new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        periods=new MaterialButtonToggleGroup(this);
        periods.setSingleSelection(true);
        periods.setSelectionRequired(true);
        String[] durations={"7 天","30 天","90 天"};
        int dp=Math.round(getResources().getDisplayMetrics().density);
        for(int i=0;i<3;i++){
            MaterialButton item=new MaterialButton(this,null,com.google.android.material.R.attr.materialButtonOutlinedStyle);
            item.setId(100+i);
            item.setText(durations[i]);
            periods.addView(item,new LinearLayout.LayoutParams(0,-2,1));
        }
        periods.check(100);
        periods.setVisibility(View.GONE);
        periods.addOnButtonCheckedListener((group,id,checked)->{if(checked){period=id-100;select(1);}});
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);
        lp.setMargins(16*dp,4*dp,16*dp,0);
        root.addView(periods,lp);
        root.addView(pane,new LinearLayout.LayoutParams(-1,0,1));
        tabs=new BottomNavigationView(this);
        int[] icons={R.drawable.v_keyboard,R.drawable.v_chart,R.drawable.v_studio,R.drawable.v_settings};
        String[] labels={"键盘","统计","Studio","设备"};
        for(int i=0;i<4;i++)tabs.getMenu().add(0,i+1,i,labels[i]).setIcon(icons[i]);
        tabs.setLabelVisibilityMode(NavigationBarView.LABEL_VISIBILITY_LABELED);
        tabs.setOnItemSelectedListener(item->{select(item.getItemId()-1);return true;});
        root.addView(tabs,new LinearLayout.LayoutParams(-1,-2));
        content.addView(root,new ViewGroup.LayoutParams(-1,-1));
        ViewCompat.setOnApplyWindowInsetsListener(root,(view,insets)->{
            androidx.core.graphics.Insets pad=insets.getInsets(WindowInsetsCompat.Type.systemBars()|WindowInsetsCompat.Type.displayCutout()|WindowInsetsCompat.Type.ime());
            view.setPadding(pad.left,pad.top,pad.right,pad.bottom);
            return WindowInsetsCompat.CONSUMED;
        });
        bridge.getWebView().addJavascriptInterface(new Object(){
            @JavascriptInterface public boolean motionEnabled(){return motionAllowed();}
            @JavascriptInterface public void navigate(int index) {
                if(index>=0&&index<4)runOnUiThread(()->tabs.setSelectedItemId(index+1));
            }
            @JavascriptInterface public void updateWidget(String json) {
                if(json==null)return;
                getSharedPreferences(VelvetWidgetProvider.PREFS, MODE_PRIVATE)
                    .edit().putString(VelvetWidgetProvider.KEY_SNAPSHOT, json).apply();
                VelvetWidgetProvider.refreshAll(MainActivity.this);
            }
        },"VelvetTabs");
        bridge.getWebView().reload();
    }
}
