'use strict';
const $=id=>document.getElementById(id), each=(sel,fn)=>document.querySelectorAll(sel).forEach(fn), on=(id,fn)=>$(id).onclick=fn;
const paths={folder:'M2 6q0-2 2-2h6l3 3h7q2 0 2 2v9q0 2-2 2H4q-2 0-2-2z',in:'M4 15v5h16v-5M12 16V3m-5 5 5-5 5 5',out:'M4 15v5h16v-5M12 3v13m-5-5 5 5 5-5',save:'M4 3h13l4 4v14H3V3zM8 3v6h8V3M7 21v-8h10v8',pen:'M4 16 16 4q2-2 4 0t0 4L8 20l-5 1zM14 6l4 4',undo:'M8 4 3 9l5 5M3 9h11q7 0 7 6t-7 6',redo:'M16 4l5 5-5 5m5-5H10q-7 0-7 6t7 6',screens:'M2 6h9v12H2zM14 6h8v12h-8z',play:'M6 3v18l14-9z',pause:'M7 4v16M17 4v16',expand:'M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6',move:'M3 12h18M12 3v18M9 6l3-3 3 3m0 12-3 3-3-3M6 9l-3 3 3 3m12-6 3 3-3 3',close:'M5 5l14 14M5 19 19 5',spark:'M10 3Q10 12 1 13q9 1 9 10 1-9 10-10-9-1-10-10ZM19 1v7m-3.5-3.5h7',gear:'M9 3h6l1 3 3 1 2 4-2 2 1 4-4 3-3-1-3 2-5-3v-4l-3-2 2-5 4-1zM15 12a3 3 0 1 0-6 0 3 3 0 1 0 6 0',sliders:'M3 6h5m4 0h9M3 17h11m4 0h3M8 3h4v6H8zM14 14h4v6h-4z',swap:'M3 7h18l-4-4M21 17H3l4 4'};
function icon(id){return '<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="'+paths[id]+'"/></svg>'}
each('[data-i]',e=>e.insertAdjacentHTML('afterbegin',icon(e.dataset.i)));each('.close',e=>e.onclick=()=>e.closest('dialog').close());
let side='L',mode='NANO',ai=false,playing=!matchMedia('(prefers-reduced-motion: reduce)').matches,drag,toastTimer,request=null;
const copy=structuredClone.bind(window),sides=['L','R'],limit=(v,min,max)=>Math.max(min,Math.min(max,Math.round(v)));
function notify(msg){$('toast').textContent=msg;$('toast').hidden=false;clearTimeout(toastTimer);toastTimer=setTimeout(()=>$('toast').hidden=true,2800)}
function arrange(a,right){
 a.right=right;let x=right?3:97;
 for(const [k,dx,y] of [['mode',0,5],['layer',37,5],['output',0,25],['battery',0,50]])a[k]={x:x+dx,y,show:a[k]?.show??true};
 a.art={x:(right?64:0)+Math.round(.48*(100-a.scale)),y:Math.round(.34*(100-a.scale))};return a;
}
const make=(id,r)=>arrange({id,dark:false,motion:'auto',scale:100},r);
let theme={name:'黑猫电台',L:make('cat',false),R:make('tape',true)},historyBack=[],historyNext=[],lastSaved='';
const current=()=>theme[side],serialize=()=>JSON.stringify(theme);
function position(k,a){return k==='art'?[Math.round(a.scale*.96),Math.round(a.scale*.68)]:fields[k].slice(1)}
function move(a,k,x,y){const [w,h]=position(k,a);a[k].x=limit(x,0,160-w);a[k].y=limit(y,0,68-h)}
function resize(a,n){let diff=a.scale-n;a.scale=n;move(a,'art',a.art.x+.48*diff,a.art.y+.34*diff)}
function artwork(a,id,bits){a.id=id;delete a.bits;if(id==='custom')a.bits=bits}
function commit(prev){if(serialize()!==prev){historyBack.push(prev);if(historyBack.length>60)historyBack.shift();historyNext=[]}sync()}
function edit(fn){const prev=serialize();fn(current());commit(prev)}
function travel(src,dest){if(src.length){dest.push(serialize());theme=JSON.parse(src.pop());sync()}}
on('undo',()=>travel(historyBack,historyNext));on('redo',()=>travel(historyNext,historyBack));
function select(group,i){[...$(group).children].forEach((e,j)=>e.setAttribute('aria-pressed',i===j))}
function group(id,fn){[...$(id).children].forEach((e,i)=>e.onclick=()=>fn(i))}
function state(s){return {bat:+$('bat'+s).value,conn:$('conn').value.replace(' ',''),layer:limit(+$('layer').value,0,31),mode}}
function paint(){for(let s of sides)render($(s),theme[s],state(s),t)}
function nameSize(){$('name').style.width=Math.min(25,[...$('name').value].reduce((sum,c)=>sum+(c.charCodeAt(0)>255?1:.61),.28)+.1)+'em'}
function sync(){let a=current();$('name').value=theme.name;nameSize();$('dirty').textContent=lastSaved===serialize()?'已保存到本机':'未保存';$('undo').disabled=!historyBack.length;$('redo').disabled=!historyNext.length;
 select('side',+ (side==='R'));select('mode',+(mode==='SOLO'));select('colors',+a.dark);select('align',+a.right);select('method',+ai);
 for(let s of sides)$(s).closest('.unit').classList.toggle('active',side===s);
 $('scale').value=a.scale;$('scale').nextElementSibling.value=a.scale+'%';$('motion').value=a.motion;
 for(let k in fields)$('field-'+k).checked=a[k].show;
 each('#tiles button',e=>e.setAttribute('aria-pressed',e.dataset.id===a.id));$('upload').lastChild.textContent=a.id==='custom'?'替换自定义图':'上传图片';paint();
}
function changeSide(s){side=s;sync()}
group('side',i=>changeSide(sides[i]));group('mode',i=>{mode=i?'SOLO':'NANO';sync()});group('colors',i=>edit(a=>a.dark=!!i));group('align',i=>edit(a=>arrange(a,!!i)));
on('reset',()=>edit(a=>arrange(a,side==='R')));on('swap',()=>edit(()=>{[theme.L,theme.R]=[theme.R,theme.L]}));
$('name').oninput=nameSize;$('name').onchange=e=>edit(()=>theme.name=e.target.value.trim()||'未命名主题');$('name').onkeydown=e=>{if(e.key==='Enter'&&!e.isComposing)e.target.blur()};on('rename',()=>$('name').select());
for(let [id,title] of Object.entries(assets)){
 let btn=document.createElement('button');btn.dataset.id=id;btn.append(drawArt({id},0,'#222520','#f8f8f6'),title);btn.onclick=()=>edit(a=>artwork(a,id));$('tiles').append(btn);
}
for(let [k,[title]] of Object.entries(fields)){
 let el=document.createElement('label'),cb=document.createElement('input');cb.id='field-'+k;cb.type='checkbox';el.append(cb,title);cb.onchange=()=>edit(a=>a[k].show=cb.checked);$('fields').append(el);
}
let scaleBefore;$('scale').oninput=e=>{scaleBefore??=serialize();resize(current(),+e.target.value);$('scale').nextElementSibling.value=current().scale+'%';paint()};$('scale').onchange=()=>{commit(scaleBefore??serialize());scaleBefore=null};$('motion').onchange=e=>edit(a=>a.motion=e.target.value);
for(let id of ['batL','batR','conn','layer']){let el=$(id);el.oninput=()=>{if(id.startsWith('bat'))el.nextElementSibling.value=el.value+'%';paint()};el.oninput()}
$('layer').onchange=()=>$('layer').value=state(side).layer;
function updatePlay(){$('play').innerHTML=icon(playing?'pause':'play');$('play').title=playing?'暂停动画':'播放动画'}
on('play',()=>{playing=!playing;updatePlay()});updatePlay();setInterval(()=>{if(playing&&!drag&&!document.hidden){t++;paint()}},1000);
on('zoom',e=>{e.currentTarget.textContent=$('stage').classList.toggle('actual')?'适应宽度':'1× 原大'});on('expand',()=>{$('stage').classList.remove('actual');$('zoom').textContent='1× 原大';$('stage').classList.add('wide')});on('collapse',()=>$('stage').classList.remove('wide'));
document.addEventListener('keydown',e=>{if(e.key==='Escape')$('collapse').click();if(!document.querySelector('dialog[open]')&&!e.target.matches('input,textarea')&&(e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='z'){e.preventDefault();$(e.shiftKey?'redo':'undo').click()}});
for(let s of sides){const el=$(s);const point=e=>{let b=el.getBoundingClientRect();return [(e.clientX-b.x)*160/b.width,(e.clientY-b.y)*68/b.height]};
 el.onpointerdown=e=>{if(drag||e.button!==0)return;changeSide(s);const a=current(),[x,y]=point(e);for(let k of [...Object.keys(fields).reverse(),'art']){let p=a[k],[w,h]=position(k,a);if(p.show!==false&&x>=p.x&&x<p.x+w&&y>=p.y&&y<p.y+h){drag={a,k,dx:x-p.x,dy:y-p.y,before:serialize(),id:e.pointerId};el.setPointerCapture(e.pointerId);break}}};
 el.onpointermove=e=>{if(drag?.id!==e.pointerId)return;let [x,y]=point(e);move(drag.a,drag.k,x-drag.dx,y-drag.dy);paint()};el.onlostpointercapture=e=>{if(drag?.id===e.pointerId){commit(drag.before);drag=null}};
 el.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();changeSide(s)}};
}
sync();

// Strict project format. Only whitelisted drawing data crosses the import boundary.
const project=()=>({format:'velvet-studio',version:1,theme:copy(theme)});
function check(ok){if(!ok)throw new Error('invalid')}
function parseProject(obj){
 check(obj.format==='velvet-studio'&&obj.version===1);const src=obj.theme;
 check(typeof src.name==='string'&&src.name.trim()&&src.name.length<=32);let result={name:src.name};
 for(let s of sides){const a=src[s];check(typeof a.id==='string'&&(Object.hasOwn(assets,a.id)||a.id==='custom'));
  check(typeof a.dark==='boolean'&&typeof a.right==='boolean'&&Number.isInteger(a.scale)&&a.scale>=40&&a.scale<=100&&['auto','off','bounce'].includes(a.motion));
  let b=result[s]={id:a.id,right:a.right,dark:a.dark,motion:a.motion,scale:a.scale};
  if(a.id==='custom'){check(Array.isArray(a.bits)&&a.bits.length>0&&a.bits.length<=4&&a.bits.every(v=>typeof v==='string'&&v.length===1088&&atob(v).length===816));b.bits=[...a.bits]}
  for(let k of ['art',...Object.keys(fields)]){const p=a[k],[w,h]=position(k,b);check(Number.isInteger(p.x)&&Number.isInteger(p.y)&&p.x>=0&&p.y>=0&&p.x+w<=160&&p.y+h<=68);b[k]={x:p.x,y:p.y};if(k!=='art'){check(typeof p.show==='boolean');b[k].show=p.show}}
 }return result;
}
const storeKey='velvet-studio.themes.v1';
function savedThemes(){let items=JSON.parse(localStorage.getItem(storeKey)||'[]');check(Array.isArray(items));return items.map(x=>({format:'velvet-studio',version:1,theme:parseProject(x)}))}
function restore(item){const data=parseProject(item);edit(()=>theme=data);$('feedback').textContent=''}
on('save',()=>{try{const items=savedThemes(),prev=items.find(x=>x.theme.name===theme.name);if(prev&&!confirm('覆盖本机的同名主题「'+theme.name+'」？'))return;
 localStorage.setItem(storeKey,JSON.stringify([project(),...items.filter(x=>x!==prev)]));lastSaved=serialize();sync();notify('已保存到我的主题')
}catch{notify('浏览器无法保存，请导出 JSON 备份')}});
function showLibrary(){let list=$('saved');list.replaceChildren();try{
 let items=savedThemes();if(!items.length)list.textContent='暂无主题，点击「保存」即可在这里找到作品。';
 for(const item of items){let row=document.createElement('div'),load=document.createElement('button'),del=document.createElement('button');row.className='row';load.textContent=item.theme.name;del.textContent='删除';
 load.onclick=()=>{restore(item);lastSaved=serialize();sync();$('files').close()};del.onclick=()=>{if(!confirm('删除本机的「'+item.theme.name+'」？'))return;try{localStorage.setItem(storeKey,JSON.stringify(savedThemes().filter(x=>x.theme.name!==item.theme.name)));lastSaved='';sync();showLibrary()}catch{list.textContent='本地存储不可用'}};row.append(load,del);list.append(row)}
 }catch{list.textContent='无法读取本地存储，请检查浏览器权限。'}if(!$('files').open)$('files').showModal()}
on('library',showLibrary);on('import',()=>$('jsonFile').click());on('upload',()=>$('imageFile').click());
$('jsonFile').onchange=async e=>{const file=e.target.files[0];if(!file)return;e.target.value='';try{check(file.size<=65536);restore(JSON.parse(await file.text()));notify('已导入主题')}catch{notify('请选择有效的 Velvet Studio v1 项目文件')}};
$('imageFile').onchange=async e=>{const file=e.target.files[0];if(!file)return;e.target.value='';const s=side;try{
 check(['image/jpeg','image/png','image/webp'].includes(file.type)&&file.size<=8*1024*1024);
 const src=await createImageBitmap(file);const c=document.createElement('canvas');c.width=96;c.height=68;let g=c.getContext('2d'),z=Math.min(94/src.width,66/src.height),w=Math.max(1,Math.round(z*src.width)),h=Math.max(1,Math.round(z*src.height));
 g.fillStyle='white';g.fillRect(0,0,96,68);g.imageSmoothingEnabled=z<1;g.imageSmoothingQuality='high';g.drawImage(src,Math.round((96-w)/2),Math.round((68-h)/2),w,h);src.close();
 let bits=bitmap(c,(d,i)=>d[i]*.299+d[i+1]*.587+d[i+2]*.114<150);check(bits.some(Boolean));edit(()=>artwork(theme[s],'custom',[b64(bits)]));notify('已转换为单色图案')
 }catch{notify('请使用 8 MB 以内、有深色图案的 PNG、JPG 或 WebP')}};
function download(blob,suffix){return window.shareTheme(blob,theme.name.replace(/[\\/:*?"<>|]/g,'_')+suffix)}
on('export',()=>$('downloads').showModal());on('json',()=>download(new Blob([JSON.stringify(project(),null,2)],{type:'application/json'}),'.json'));
on('png',()=>{const c=document.createElement('canvas');c.width=1320;c.height=272;const g=c.getContext('2d');g.imageSmoothingEnabled=false;for(let [i,s] of sides.entries())g.drawImage($(s),680*i,0,640,272);c.toBlob(blob=>download(blob,'.png'))});
on('pixels',()=>download(new Blob(sides.map(s=>bitmap($(s),(d,i)=>d[i]<128)),{type:'application/octet-stream'}),'.bin'));

// The local composer applies only recognized changes, preserving the remaining layout.
const dictionary={'耳机猫':'cat','黑猫电台':'cat','猫咪':'cat','猫':'cat','cat':'cat','磁带':'tape','卡带':'tape','tape':'tape','打字猫':'kitty0','白猫':'kitty0','黑猫':'kitty1','太空人':'orbit0','宇航员':'orbit0','土星':'orbit1','星球':'orbit1','行星':'orbit1','黑胶唱机':'music0','唱机':'music0','唱片':'music0','黑胶':'music0','咖啡':'coffee','幽灵':'ghost','小鬼':'ghost','心形':'heart','爱心':'heart','盆栽':'plant','绿植':'plant','掌机':'game','游戏机':'game'};
const matchArt=new RegExp(Object.keys(dictionary).sort((a,b)=>b.length-a.length).join('|'),'g');
function localDesign(prompt){
 const draft=copy(theme),str=prompt.toLowerCase().replace(/左右(两|各|都)?/g,'双屏$1');let recognized=false;
 const hits=[...str.matchAll(matchArt)];const targets=new Set();
 const scope=txt=>{let s=[...txt.matchAll(/左|右|双屏|两边|全部|全局|两屏/g)].pop()?.[0];return s==='左'?['L']:s==='右'?['R']:sides};
 hits.forEach((hit,i)=>{
  let before=str.slice(0,hit.index).replace(/靠[左右]/g,''),dest=scope(before),id=dictionary[hit[0]];
  if(dest.length===2&&hits.length>1)dest=[i===0?'L':'R'];
  if(dest.length===2&&hits.length===1&&!/两|双|各|都|全/.test(str))dest=[side];
  for(let s of dest){artwork(draft[s],hit[0]==='打字猫'&&s==='R'?'kitty1':id);targets.add(s)}recognized=true;
 });
 if(targets.size===2){draft.name=({orbit0orbit1:'星际漫游',kitty0kitty1:'双猫键社',cattape:'黑猫电台',coffeetape:'咖啡随身听'})[draft.L.id+draft.R.id]||assets[draft.L.id]+'和'+assets[draft.R.id]}
 for(let part of str.split(/[，。；,;\n]/)){
  if(!part)continue;let dest=scope(part.replace(/靠[左右]|向[左右]/g,''));if(/左.*右|右.*左/.test(part.replace(/靠[左右]/g,'')))dest=sides;
  for(const s of dest){const a=draft[s];
   function rule(re,fn){if(re.test(part)){fn();recognized=true}}
   rule(/反色|黑底|深色|暗色|夜间|白字/,()=>a.dark=true);rule(/浅色|白底|黑字|亮色/,()=>a.dark=false);
   rule(/静止|静态|关闭动画|不要动画/,()=>a.motion='off');rule(/浮动|跳动/,()=>a.motion='bounce');rule(/默认动画|恢复动画|开启动画/,()=>a.motion='auto');
   rule(/放大|变大|缩小|变小|图案大小/,()=>{const n=part.match(/(\d{2,3})\s*%/);resize(a,n?limit(+n[1],40,100):limit(a.scale+(/小/.test(part)?-15:15),40,100))});
   rule(/靠左|靠右/,()=>arrange(a,part.includes('靠右')));
   const keys={battery:/电量|电池/,mode:/工作模式|模式/,layer:/层级|层数|图层/,output:/输出|连接|蓝牙/};
   for(const [key,re] of Object.entries(keys))if(re.test(part)||/状态栏|所有状态/.test(part)){
    rule(/去掉|隐藏|不要|关闭/,()=>a[key].show=false);rule(/显示|恢复|打开/,()=>a[key].show=true);
   }
   rule(/(电量|电池).*(顶部|上方|上面|底部|下方|下面)/,()=>{const up=/顶部|上方|上面/.test(part);a.battery.y=up?4:50;a.mode.y=a.layer.y=up?50:5});
  }
 }
 if(!recognized)throw new Error('local');return draft;
}


let apiConfig=null;
function method(useAI){ai=useAI;select('method',+ai);$('note').textContent=ai?(apiConfig?'直连 '+new URL(apiConfig.url).hostname:'请先设置模型'):'免密钥 · 使用本地素材';$('feedback').textContent=''}
function settings(){if(request)return;$('api').value=apiConfig?.url||'';$('model').value=apiConfig?.model||'';$('key').value=apiConfig?.key||'';$('error').textContent='';$('settings').showModal()}
group('method',i=>{if(request)return;method(!!i);if(ai&&!apiConfig)settings()});on('config',settings);
function eraseInputs(){for(const k of ['key','model','api'])$(k).value=''}
$('settings').onclose=eraseInputs;
function forget(){request?.abort();apiConfig=null;eraseInputs();method(false)}
on('clear',()=>{forget();$('settings').close();notify('已清除接口和密钥')});window.addEventListener('pagehide',forget);
on('apply',()=>{try{
 const url=new URL($('api').value.trim()),model=$('model').value.trim(),key=$('key').value.trim();
 check(url.protocol==='https:'&&!url.username&&!url.password&&!url.search&&!url.hash&&url.origin!==location.origin&&model);
 url.pathname=url.pathname.replace(/\/+$/,'');if(!url.pathname.endsWith('/chat/completions'))url.pathname=(url.pathname==='/'?'/v1':url.pathname)+'/chat/completions';
 apiConfig={url:url.href,model,key};method(true);$('settings').close();
 }catch{$('error').textContent='请填写模型名和独立的 HTTPS 接口地址，不含账号、查询参数或片段。'}});
const instructions='你是 Velvet 键盘双屏像素主题设计师。只输出 JSON 对象，禁止代码或解释。结构 {"name":"短标题","L":{"id":"cat","dark":false,"motion":"auto","scale":100,"right":false,"show":{"mode":true,"layer":true,"battery":true,"output":true}},"R":{"id":"tape","right":true}}。这是对当前配置的增量修改，只写需要改变的字段，保持其他字段不变。L 左屏、R 右屏。right 是图案靠右，dark 表示黑底，motion 是 auto/bounce/off，scale 整数40到100。可选素材 '+JSON.stringify(assets)+'。若需要素材库之外的新图案，给对应屏设置 id 为 custom 并提供 frames，每帧为绘图指令数组。举例 "frames":[[["oval",48,34,26,25,1],["rect",32,24,6,8,0],["line",42,45,54,45,0]]]。1到4帧，每帧最多120条。坐标系96×68，左上原点。每条六项，整数。rect为左上x,y,宽,高；oval为中心x,y,水平半径,垂直半径；line为两端点x1,y1,x2,y2。末项1前景、0擦除。图形完整居中，轮廓清晰，留2像素边距，不要画文字或状态栏。';
function customFrame(commands){check(Array.isArray(commands)&&commands.length&&commands.length<=120);const c=document.createElement('canvas');c.width=96;c.height=68;ctx=c.getContext('2d');box(0,0,96,68,'white');
 for(const cmd of commands){check(Array.isArray(cmd)&&cmd.length===6&&cmd.slice(1).every(n=>Number.isInteger(n)&&n>=0&&n<=96));let [op,x,y,w,h,v]=cmd;check(x<96&&y<68&&v<=1);let col=v?'black':'white';
  if(op==='line'){check(w<96&&h<68);let n=Math.max(Math.abs(w-x),Math.abs(h-y),1);for(let j=0;j<=n;j++)box(Math.round(x+(w-x)*j/n),Math.round(y+(h-y)*j/n),1,1,col)}
  else{check(w>0&&h>0);if(op==='rect')box(x,y,w,h,col);else{check(op==='oval');oval(x,y,w,h,col)}}
 }let bits=bitmap(c,(d,i)=>d[i]<128);check(bits.some(Boolean));return b64(bits);
}
function applyModel(data){let draft=copy(theme),changed=false;check(data&&typeof data==='object');
 for(let s of sides){let b=data[s],a=draft[s];if(!b)continue;check(typeof b==='object'&&!Array.isArray(b));
  if(b.frames!==undefined){check(Array.isArray(b.frames)&&b.frames.length>=1&&b.frames.length<=4);artwork(a,'custom',b.frames.map(customFrame));changed=true}
  else if(b.id!==undefined){check(typeof b.id==='string');if(b.id!=='custom'){check(Object.hasOwn(assets,b.id));artwork(a,b.id)}else check(a.id==='custom');changed=true}
  if(b.dark!==undefined){check(typeof b.dark==='boolean');a.dark=b.dark;changed=true}
  if(b.motion!==undefined){check(['off','auto','bounce'].includes(b.motion));a.motion=b.motion;changed=true}
  if(b.scale!==undefined){check(Number.isInteger(b.scale)&&b.scale>=40&&b.scale<=100);resize(a,b.scale);changed=true}
  if(b.right!==undefined){check(typeof b.right==='boolean');if(b.right!==a.right)arrange(a,b.right);changed=true}
  for(const k of Object.keys(fields))if(b.show?.[k]!==undefined){check(typeof b.show[k]==='boolean');a[k].show=b.show[k];changed=true}
 }check(changed);if(typeof data.name==='string'&&data.name.trim())draft.name=data.name.trim().slice(0,32);return draft;
}
async function modelDesign(prompt,signal){const {url,model,key}=apiConfig;const layout=copy(theme);for(let s of sides)delete layout[s].bits;
 const headers={'Content-Type':'application/json'};if(key)headers.Authorization='Bearer '+key;
 const response=await fetch(url,{method:'POST',signal,headers,redirect:'error',credentials:'omit',cache:'no-store',referrerPolicy:'no-referrer',body:JSON.stringify({model,messages:[{role:'system',content:instructions},{role:'user',content:JSON.stringify({layout,selected:side,prompt})}]})});
 if(!response.ok)throw new Error('HTTP '+response.status);
 const raw=await response.text();check(raw.length<=256000&&(!key||!raw.includes(key)||key.length<8));const msg=JSON.parse(raw).choices?.[0]?.message?.content;check(typeof msg==='string');return applyModel(JSON.parse(msg.trim().replace(/^`{3}(json)?\s*/i,'').replace(/\s*`{3}$/,'')));
}
each('.examples button',btn=>btn.onclick=()=>{$('prompt').value=btn.textContent;$('prompt').focus()});
$('prompt').onkeydown=e=>{if((e.metaKey||e.ctrlKey)&&e.key==='Enter'&&!request)$('generate').click()};
on('generate',async()=>{
 if(request){request.abort();return}
 const prompt=$('prompt').value.trim();const report=msg=>$('feedback').textContent=msg;
 if(!prompt){$('prompt').focus();return report('先描述想要的主题，或选择一条示例。')}
 if(ai&&!apiConfig)return settings();let timer;const before=serialize();
 try{let draft;if(ai){request=new AbortController();timer=setTimeout(()=>request?.abort(),60000);$('generate').textContent='取消生成';report('正在请求模型…');draft=await modelDesign(prompt,request.signal);if(request.signal.aborted)return;
 if(before!==serialize())return report('生成时主题已被修改，保留了你的编辑，请重新生成。')}
 else draft=localDesign(prompt);
 edit(()=>theme=draft);report('');notify(ai?'已生成双屏主题':'已应用本地组合，可继续修改');
 }catch(err){report(err.message==='local'?'未识别到素材或排版指令。试试「右屏换成磁带」或「双屏反色」，新图案可用 AI 生成。':err.name==='AbortError'?'已取消或请求超时。':/^HTTP \d{3}$/.test(err.message)?err.message+' · 请核对接口、模型名、权限与额度。':err instanceof TypeError?'请求失败，请检查网络、HTTPS 地址和接口的跨域授权（CORS）。':'模型返回的主题格式无效，已保留原设计。')}
 finally{clearTimeout(timer);request=null;$('generate').innerHTML=icon('spark')+'生成主题'}
});

