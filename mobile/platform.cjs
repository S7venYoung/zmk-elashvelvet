const fs=require('node:fs');
const {Resvg}=require('@resvg/resvg-js');
const svg=fs.readFileSync('www/cat.svg','utf8').replace('rx="9"','');
function icon(path,width,pad=0){
  const source=pad ? svg.replace('0 0 36 36',[-pad,-pad,36+2*pad,36+2*pad].join(' ')) : svg;
  fs.writeFileSync(path,new Resvg(source,{background:'#ff632e',fitTo:{mode:'width',value:width}}).render().asPng());
}
if(process.argv[2]==='ios'){
  const assets='ios/App/App/Assets.xcassets/';
  icon(assets+'AppIcon.appiconset/AppIcon-512@2x.png',1024);
  for(const name of fs.readdirSync(assets+'Splash.imageset')){
    if(name.endsWith('.png'))icon(assets+'Splash.imageset/'+name,2732,100);
  }
}else{
  const root='android/app/src/main/';
  const manifest=root+'AndroidManifest.xml';
  fs.writeFileSync(manifest,fs.readFileSync(manifest,'utf8').replace('</manifest>',`
    <uses-permission android:name="android.permission.ACCESS_COARSE_LOCATION" android:maxSdkVersion="30"/>
    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" android:maxSdkVersion="30"/>
    <uses-permission android:name="android.permission.BLUETOOTH_SCAN" android:usesPermissionFlags="neverForLocation"/>
</manifest>`));
  for(const [density,size] of Object.entries({mdpi:48,hdpi:72,xhdpi:96,xxhdpi:144,xxxhdpi:192})){
    const base=root+'res/mipmap-'+density+'/ic_launcher';
    icon(base+'.png',size);
    icon(base+'_round.png',size);
    icon(base+'_foreground.png',size*2.25,11);
  }
  for(const file of fs.globSync(root+'res/drawable*/splash.png'))icon(file,960,88);
}

function replace(path,from,to){
  const s=fs.readFileSync(path,'utf8');
  if(!s.includes(from))throw new Error('Template mismatch: '+path+' '+from);
  fs.writeFileSync(path,s.replace(from,to));
}
if(process.argv[2]==='ios'){
  const delegate='ios/App/App/AppDelegate.swift';
  replace(delegate,'// Override point for customization after application launch.', 'window?.rootViewController = VelvetTabs()');
  fs.appendFileSync(delegate,fs.readFileSync('VelvetTabs.swift'));
}else{
  const main='android/app/src/main/';
  fs.copyFileSync('MainActivity.java',main+'java/xyz/velvetstudio/link/MainActivity.java');
  fs.copyFileSync('VelvetWidgetProvider.java',main+'java/xyz/velvetstudio/link/VelvetWidgetProvider.java');
  fs.mkdirSync(main+'res/layout',{recursive:true});
  fs.mkdirSync(main+'res/xml',{recursive:true});
  fs.writeFileSync(main+'res/drawable/velvet_widget_bg.xml',`<?xml version="1.0" encoding="utf-8"?>
<shape xmlns:android="http://schemas.android.com/apk/res/android" android:shape="rectangle">
  <solid android:color="#FAF9F6"/>
  <corners android:radius="20dp"/>
  <stroke android:width="1dp" android:color="#E7E5DE"/>
</shape>`);
  fs.writeFileSync(main+'res/layout/velvet_widget.xml',`<?xml version="1.0" encoding="utf-8"?>
<LinearLayout xmlns:android="http://schemas.android.com/apk/res/android"
    android:id="@+id/w_root"
    android:layout_width="match_parent"
    android:layout_height="match_parent"
    android:orientation="vertical"
    android:padding="14dp"
    android:background="@drawable/velvet_widget_bg">
  <LinearLayout android:layout_width="match_parent" android:layout_height="wrap_content" android:orientation="horizontal" android:gravity="center_vertical">
    <TextView android:id="@+id/w_model" android:layout_width="0dp" android:layout_height="wrap_content" android:layout_weight="1" android:text="Velvet Link" android:textSize="12sp" android:textStyle="bold" android:textColor="#252620" android:singleLine="true"/>
    <TextView android:id="@+id/w_updated" android:layout_width="wrap_content" android:layout_height="wrap_content" android:text="打开 App 同步" android:textSize="10sp" android:textColor="#8C8B84"/>
  </LinearLayout>
  <LinearLayout android:layout_width="match_parent" android:layout_height="wrap_content" android:orientation="horizontal" android:gravity="bottom" android:layout_marginTop="2dp">
    <TextView android:id="@+id/w_today" android:layout_width="wrap_content" android:layout_height="wrap_content" android:text="0" android:textSize="26sp" android:textStyle="bold" android:textColor="#FC602A"/>
    <TextView android:layout_width="wrap_content" android:layout_height="wrap_content" android:text=" 今日按键" android:textSize="11sp" android:textColor="#8C8B84" android:layout_marginBottom="3dp"/>
  </LinearLayout>
  <ImageView android:id="@+id/w_chart" android:layout_width="match_parent" android:layout_height="0dp" android:layout_weight="1" android:scaleType="fitCenter" android:layout_marginTop="4dp" android:contentDescription="7 day chart"/>
  <TextView android:id="@+id/w_lr" android:layout_width="match_parent" android:layout_height="wrap_content" android:text="左手 50% · 右手 50%" android:textSize="10sp" android:textStyle="bold" android:textColor="#252620" android:gravity="center" android:layout_marginTop="2dp"/>
</LinearLayout>`);
  fs.writeFileSync(main+'res/xml/velvet_widget_info.xml',`<?xml version="1.0" encoding="utf-8"?>
<appwidget-provider xmlns:android="http://schemas.android.com/apk/res/android"
    android:minWidth="250dp"
    android:minHeight="110dp"
    android:targetCellWidth="4"
    android:targetCellHeight="2"
    android:updatePeriodMillis="1800000"
    android:initialLayout="@layout/velvet_widget"
    android:resizeMode="horizontal|vertical"
    android:widgetCategory="home_screen"/>`);
  replace(main+'AndroidManifest.xml','</application>',`
        <receiver android:name=".VelvetWidgetProvider" android:exported="true" android:label="Velvet 按键统计">
            <intent-filter>
                <action android:name="android.appwidget.action.APPWIDGET_UPDATE"/>
            </intent-filter>
            <meta-data android:name="android.appwidget.provider" android:resource="@xml/velvet_widget_info"/>
        </receiver>
    </application>`);
  replace('android/variables.gradle','compileSdkVersion = 35','compileSdkVersion = 36');
  replace('android/variables.gradle','targetSdkVersion = 35','targetSdkVersion = 36');
  replace('android/build.gradle','gradle:8.7.2','gradle:8.11.1');
  replace('android/gradle/wrapper/gradle-wrapper.properties','gradle-8.11.1-all','gradle-8.14.3-bin');
  fs.appendFileSync('android/app/build.gradle',"\ndependencies { implementation 'com.google.android.material:material:1.14.0' }\n");
  replace(main+'res/values/styles.xml','Theme.AppCompat.DayNight.NoActionBar','Theme.Material3.Light.NoActionBar');
  replace(main+'res/values/styles.xml','<item name="windowActionBar">','<item name="colorPrimary">#99421A</item><item name="colorSecondaryContainer">#FFDBCA</item><item name="colorOnSecondaryContainer">#592000</item><item name="windowActionBar">');
  const icons={
    keyboard:'M2,5H22V19H2Z M6,9h.1 M10,9h.1 M14,9h.1 M18,9h.1 M6,12h.1 M10,12h.1 M14,12h.1 M18,12h.1 M8,15h8',
    chart:'M5,20V11 M12,20V4 M19,20V8',
    studio:'M3,8V4H7 M17,4H21V8 M3,16V20H7 M17,20H21V16 M12,6Q12,12 6,12Q12,12 12,18Q12,12 18,12Q12,12 12,6Z',
    settings:'M3,7H8 M14,7H21 M3,17H12 M18,17H21 M8,7a3,3 0,1 0,6 0a3,3 0,1 0,-6 0 M12,17a3,3 0,1 0,6 0a3,3 0,1 0,-6 0'
  };
  for(const [name,d] of Object.entries(icons)){
    fs.writeFileSync(main+'res/drawable/v_'+name+'.xml','<vector xmlns:android="http://schemas.android.com/apk/res/android" android:width="24dp" android:height="24dp" android:viewportWidth="24" android:viewportHeight="24"><path android:strokeColor="#222222" android:strokeWidth="2" android:strokeLineCap="round" android:pathData="'+d+'"/></vector>');
  }
}
