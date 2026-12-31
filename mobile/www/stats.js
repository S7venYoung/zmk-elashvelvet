'use strict';
const $=id=>document.getElementById(id);
const reduce=matchMedia('(prefers-reduced-motion: reduce)');
window.setMotion=enabled=>{
 document.documentElement.classList.toggle('quiet',!enabled||reduce.matches);
 const frame=$('studio');
 try{frame.contentDocument?.documentElement.classList.toggle('quiet',!enabled||reduce.matches)}catch{}
};
function refreshMotion(){window.setMotion(window.VelvetTabs?.motionEnabled?.()??true)}
reduce.addEventListener?.('change',refreshMotion);
$('studio').addEventListener('load',refreshMotion);
refreshMotion();
function pulse(el){
 if(document.documentElement.classList.contains('quiet')||!el.animate)return;
 el.getAnimations().forEach(a=>a.cancel());
 el.animate([{opacity:.25,transform:'translateY(4px)'},{opacity:1,transform:'translateY(0)'}],{duration:170,easing:'ease-out'});
}
const layout=[
 'Esc 1 2 3 4 5 _ 6 7 8 9 0 ]',
 'Tab Q W E R T · Y U I O P ⌫',
 '⌘ A S D F G · H J K L ； ↵',
 '⇧ Z X C V B · N M , . / ⇧',
 '_ ⇪ ⌃ ⌥ L2 ␣ _ ␣ L1 Del - = _'
];
const positions=[];
layout.forEach((row,y)=>row.split(' ').forEach((name,x)=>{
 if(name==='_')return;
 const i=positions.length,b=document.createElement('button');
 b.style.gridArea=(y+1)+' / '+(x+1);
 b.style.transform='translateY('+[6,6,2,0,2,2,6,2,2,0,2,6,6][x]+'px)';
 b.textContent=name;b.onclick=()=>{select(i);pulse($('detail'))};$('map').append(b);
 positions.push({name,left:x<=6,b});
}));
const fmt=n=>n.toLocaleString('en-US');
function day(n){
 const d=new Date();d.setDate(d.getDate()-n);
 return [d.getFullYear(),String(d.getMonth()+1).padStart(2,'0'),String(d.getDate()).padStart(2,'0')].join('-');
}
const store='velvet.stats.v1';
let days=7,sample=false,counts=[],sum=0;
const samples={};
for(let n=0;n<=180;n++){
 samples[day(n)]=positions.map(({name},i)=>{
 const weight=['·'].includes(name)?0:['␣','E','A','T','I','N','S'].includes(name)?9:1+(i*13%7)/3;
 return Math.round(weight*(0.5+Math.sin(i*4+n)*0.38)*[142,189,212,76,51,101,165,82,110,141,91,78,159,83][n%14]);
 });
}
function select(i){
 positions.forEach(({b},idx)=>b.classList.toggle('selected',idx===i));
 const p=positions[i];
 $('detail').textContent=sum?(p.left?'左':'右')+'手 '+p.name+'　位置 #'+i+'　'+fmt(counts[i])+' 次 · 占 '+(100*counts[i]/sum).toFixed(1)+'%':'暂无按键记录';
}
function render(){
 const state=JSON.parse(localStorage.getItem(store)||'{"days":{}}');
 const records=sample?samples:state.days;
 $('sync').hidden=sample; $('pair').disabled=sample||$('connect').disabled; $('repick').disabled=sample||$('connect').disabled; $('pair').textContent=sample?'演示中':'连接键盘';
 const shown=sample?{last:Date.now(),versions:['54669ba','54669ba','54669ba'],power:[{level:78,uptime:109620,elapsed:97740,drop:22},{level:64,uptime:108720,elapsed:95520,drop:36}]}:state;
 showPower(shown);
 $('mode').textContent=sample?'Nano 模式　·　演示数据':state.last?'上次同步 '+stamp(state.last):'尚未同步 · 首次长按双 Shift 4 秒配对';
 $('firmware').replaceChildren();
 ['左手','右手','Nano'].forEach((name,i)=>{
   const r=document.createElement('section'),v=document.createElement('kbd');
   r.textContent=name;v.textContent=shown.versions?.[i]||'未读取';r.append(v);$('firmware').append(r);
 });
 $('version').textContent='固件版本';
 const ver=document.createElement('small');
 ver.textContent=(shown.versions?.filter(Boolean).length?[...new Set(shown.versions.filter(Boolean))].join(' / '):'未读取')+'　›';
 $('version').append(ver);
 $('last').textContent=state.last?new Date(state.last).toLocaleString():'尚未同步';
 $('backup').disabled=sample||!Object.keys(state.days).length;
 $('load').disabled=sample;
 const range=Array.from({length:days*2},(_,i)=>day(2*days-i));
 const total=d=>records[d]?.reduce((a,b)=>a+b,0);
 const prev=range.slice(0,days).map(total),dates=range.slice(days),values=dates.map(total);
 const valid=values.filter(Number.isFinite).length,full=valid===days&&prev.every(Number.isFinite);
 const before=prev.reduce((n,x)=>n+(x||0),0);
 const span=Number($('window').value);
 const heatDays=Array.from({length:span},(_,i)=>day(i));
 const aggregate=list=>positions.map((_,i)=>list.reduce((n,d)=>n+(records[d]?.[i]||0),0));
 const stage=aggregate(dates),stageSum=stage.reduce((n,v)=>n+v,0);
 counts=aggregate(heatDays);
 sum=counts.reduce((a,b)=>a+b,0);
 const peak=Math.max(0,...values.filter(Number.isFinite));
 const hot=Math.max(...counts);
 const left=counts.reduce((n,c,i)=>n+(positions[i].left?c:0),0);
 const share=sum?Math.round(100*left/sum):0;
 const change=full&&before?Math.round((stageSum/before-1)*100):null;
 const estimated=sample?{}:(state.estimated||{});
 $('approx').textContent=heatDays.some(d=>estimated[d])?'含未校时按键，按首次同步日归档。':'';
 $('stageEstimate').textContent=range.some(d=>estimated[d])?'本期或上期含估算日期，跨日对比仅供参考。':'';
 $('period').textContent=(span===1?'今日':'近 '+span+' 天')+'按键次数';
 $('today').textContent=heatDays.some(d=>records[d])?fmt(sum):'—';
 $('mini').replaceChildren();
 const trend=Array.from({length:7},(_,i)=>total(day(6-i)));
 const max=Math.max(1,...trend.filter(Number.isFinite));
 trend.forEach(n=>{const i=document.createElement('i');i.style.height=n?100*n/max+'%':'2px';$('mini').append(i)});
 $('demo').classList.toggle('on',sample);
 $('demo').textContent=sample?'演示数据  ×':'查看演示';
 $('clear').disabled=sample||!localStorage.getItem(store);
 $('span').textContent=dates[0]+' — '+dates.at(-1);
 $('coverage').textContent='已记录 '+valid+' / '+days+' 天';
 $('total').textContent=valid?fmt(stageSum):'—';
 $('delta').textContent=change===null?'暂无可比数据':'较上期 '+(change>0?'+':'')+change+'%';
 $('bars').replaceChildren();$('labels').replaceChildren();
 $('bars').style.gap=days===7?'5%':'2px';
 values.forEach((v,i)=>{
   const bar=document.createElement('i');bar.style.height=v?100*v/peak+'%':'2px';
   bar.style.animationDelay=Math.round(i/days*105)+'ms';
   bar.className=v==null?'missing':peak&&v===peak?'peak':'';
   bar.title=dates[i]+' '+(v??'未记录');$('bars').append(bar);
   if(days===7||i===0||i===days-1||i===Math.floor(days/2)){
     const label=document.createElement('span');label.textContent=dates[i].slice(5).replace('-','/');$('labels').append(label);
   }
 });
 positions.forEach(({b},i)=>{
   const level=counts[i]/(hot||1);
   b.style.background=level?'hsl(18 98% '+(96-level*42)+'%)':'#eeeee9';
   b.style.color=level>.7?'#fff':'#292923';b.disabled=!sum;
 });
 $('left').textContent='左手　'+fmt(left)+(sum?' · '+share+'%':'');
 $('right').textContent='右手　'+fmt(sum-left)+(sum?' · '+(100-share)+'%':'');
 $('balance').children[0].style.width=share+'%';
 $('balance').children[1].style.width=(sum?100-share:0)+'%';
 select(counts.indexOf(hot));
 const keyName=i=>(positions[i].left?'左':'右')+(positions[i].name==='␣'?'空格':positions[i].name);
 const top=stage.map((c,i)=>({c,i})).filter(x=>x.c).sort((a,b)=>b.c-a.c).slice(0,3);
 $('rank').replaceChildren();
 if(!top.length)$('rank').textContent='暂无记录';
 top.forEach(({i,c})=>{
   const row=document.createElement('section'),key=document.createElement('kbd'),track=document.createElement('div'),fill=document.createElement('i');
   key.textContent=keyName(i);track.className='track';fill.style.width=100*c/top[0].c+'%';track.append(fill);row.append(key,track,fmt(c)+' 次');$('rank').append(row);
 });
 $('summary').textContent=!valid?'还没有这一阶段的记录。可先查看演示，了解热区和趋势。':!stageSum?'已记录的日期内没有按键。':
 '有记录的 '+valid+' 天，日均 '+fmt(Math.round(stageSum/valid))+' 次。'+dates[values.indexOf(peak)].slice(5).replace('-',' 月 ')+' 日最活跃，共 '+fmt(peak)+' 次。使用最多的位置为 '+top.map(({i})=>keyName(i)).join('、')+'，合计占 '+Math.round(top.reduce((a,x)=>a+x.c,0)/stageSum*100)+'%。'+(change===null?'两期数据不足，暂不比较。':change===0?'与上期基本持平。':'比前 '+days+' 天'+(change>0?'增加':'减少')+Math.abs(change)+'%。');
 document.querySelectorAll('nav button').forEach((b,i)=>{b.classList.toggle('active',days===[7,30,90][i]);b.onclick=()=>{days=[7,30,90][i];render()}});
}
$('demo').onclick=()=>{sample=!sample;render()};
$('clear').onclick=()=>{if(confirm('清除本机全部按键统计？')){localStorage.removeItem(store);render()}};
$('load').onclick=()=>$('file').click();
$('file').onchange=async e=>{
 const file=e.target.files[0];e.target.value='';if(!file)return;
 try{
  if(file.size>2000000)throw Error();
  const data=JSON.parse(await file.text());
  if(data.source!==undefined&&(!Number.isInteger(data.source)||data.source<1||data.source>4294967295))throw Error();
  if(data.layout!=='velvet61-v1'||!data.days||!Object.keys(data.days).length)throw Error();
  for(const [d,a] of Object.entries(data.days)){
   if(!/^20\d\d-\d\d-\d\d$/.test(d)||new Date(d).toISOString().slice(0,10)!==d||d>day(0)||!Array.isArray(a)||a.length!==61||!a.every(n=>Number.isInteger(n)&&n>=0&&n<=4294967295))throw Error();
  }
  if(!confirm('恢复 '+Object.keys(data.days).length+' 天记录？将替换全部本机记录。'))return;
  localStorage.setItem(store,JSON.stringify({days:data.days,source:data.source,estimated:Object.fromEntries(Object.keys(data.days).filter(d=>data.estimated?.[d]===true).map(d=>[d,true]))}));
  sample=false;render();
 }catch{alert('无法恢复，请检查 Velvet 统计文件格式和可用空间。')}
};
render();

$('auto').checked=localStorage.getItem('velvet.auto')!=='0';
$('auto').onchange=()=>localStorage.setItem('velvet.auto',$('auto').checked?'1':'0');
async function connectKeyboard(options){
 $('connect').disabled=$('repick').disabled=$('pair').disabled=true;
 try{await window.syncKeyboard(options)}finally{$('connect').disabled=$('repick').disabled=false;render()}
}
$('connect').onclick=()=>connectKeyboard();
$('repick').onclick=()=>connectKeyboard({forcePick:true});
$('backup').onclick=()=>{
 const state=JSON.parse(localStorage.getItem(store));
 window.shareTheme(new Blob([JSON.stringify({...state,layout:'velvet61-v1'})],{type:'application/json'}),'Velvet-'+day(0)+'.json');
};
window.addEventListener('pageshow',render);
document.addEventListener('visibilitychange',()=>{
 if(!document.hidden){render();window.syncKeyboard?.({silent:true})}
});
setTimeout(()=>window.syncKeyboard?.({silent:true}),400);
window.addEventListener('linkstatus',e=>{
 if(e.detail)$('feedback').textContent=$('status').textContent=e.detail;
 render();
});
$('window').onchange=render;
$('pair').onclick=()=>$('connect').click();
function page(name){
 const changed=document.body.dataset.page!==name;
 document.body.dataset.page=name;
 if(changed&&!document.body.classList.contains('native'))pulse($(name));
 document.querySelectorAll('#tabs button').forEach(b=>b.classList.toggle('active',b.dataset.id===name));
 window.scrollTo(0,0);
}
document.querySelectorAll('#tabs button').forEach(b=>b.onclick=()=>page(b.dataset.id));
$('version').onclick=()=>navigate('device');
$('quick').onclick=()=>navigate('stats');
page('home');
function duration(sec){
 if(sec==null)return '暂无数据';
 return Math.floor(sec/3600)+' 小时 '+Math.floor(sec%3600/60)+' 分';
}
function stamp(t){
 const d=new Date(t),f=n=>String(n).padStart(2,'0');
 return f(d.getMonth()+1)+'/'+f(d.getDate())+' '+f(d.getHours())+':'+f(d.getMinutes());
}
function showPower(state){
 $('stamp').textContent=sample?'演示数据':state.power?'同步于 '+stamp(state.last):'等待同步';
 $('power').replaceChildren();$('cells').replaceChildren();
 ['左手','右手'].forEach((name,i)=>{
   const data=state.power?.[i],cell=document.createElement('div');
   cell.className='cell';$('power').append(cell);
   const add=(tag,str)=>{const el=document.createElement(tag);el.textContent=str;cell.append(el)};
   const card=document.createElement('button');
   card.onclick=()=>navigate('device');$('cells').append(card);
   const level=data?.level;
   card.innerHTML='<section><b>'+name+'</b><strong>'+(level==null?'—':level+'%')+'</strong></section><div class="gauge"><i style="width:'+(level||0)+'%"></i></div><small></small>';
   card.querySelector('small').textContent=data?.charging?'USB 供电':data?.elapsed>=7200&&data.drop>=5&&level!=null&&level+data.drop<=100?'预计剩余 '+Math.round(data.elapsed*level/data.drop/3600)+' 小时':'暂无续航估算';
   add('b',name);
   if(!data){add('small','暂无开机和续航记录');return}
   add('strong',data.level==null?'—':data.level+'%');
   if(data.level!=null){
     const m=document.createElement('meter');m.max=100;m.value=data.level;cell.append(m);
   }
   add('small','上次开机');
   add('b',data.uptime==null?'未知':stamp(state.last-data.uptime*1000));
   add('small','连续运行');add('b',duration(data.uptime));
   add('small','本轮电池已用');add('b',data.charging?'USB 供电':duration(data.elapsed));
   add('small','预计剩余');
   const valid=!data.charging&&data.level!=null&&data.drop>=5&&data.elapsed>=7200&&data.level+data.drop<=100;
   add('b',data.charging?'USB 供电':valid?'约 '+Math.round(data.elapsed*data.level/data.drop/3600)+' 小时':'样本不足');
 });
}
const routes=['home','stats','studio','device'];
function navigate(name){
 const i=routes.indexOf(name);
 if(window.webkit?.messageHandlers?.velvetPage)return window.webkit.messageHandlers.velvetPage.postMessage(i);
 if(window.VelvetTabs)return window.VelvetTabs.navigate(i);
 page(name);
}
window.nativePage=(index,period)=>{
 if(index===1){days=[7,30,90][period]||7;render()}
 page(routes[index]);
};
if(window.Capacitor?.isNativePlatform?.()){
 document.body.dataset.os=window.Capacitor.getPlatform();
 document.body.classList.add('native');
}
