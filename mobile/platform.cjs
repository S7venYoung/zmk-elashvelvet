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
