let ctx,ink,paper,t=0;
// Same 5x7 characters as src/display/common/pixels.h
const glyphs={"0":[14,17,19,21,25,17,14],"1":[4,12,4,4,4,4,14],"2":[14,17,1,2,4,8,31],"3":[31,2,4,2,1,17,14],"4":[2,6,10,18,31,2,2],"5":[31,16,30,1,1,17,14],"6":[6,8,16,30,17,17,14],"7":[31,1,2,4,8,8,8],"8":[14,17,17,14,17,17,14],"9":[14,17,17,15,1,2,12],"A":[14,17,17,17,31,17,17],"B":[30,17,17,30,17,17,30],"C":[14,17,16,16,16,17,14],"D":[28,18,17,17,17,18,28],"E":[31,16,16,30,16,16,31],"F":[31,16,16,30,16,16,16],"G":[14,17,16,23,17,17,15],"H":[17,17,17,31,17,17,17],"I":[14,4,4,4,4,4,14],"J":[7,2,2,2,2,18,12],"K":[17,18,20,24,20,18,17],"L":[16,16,16,16,16,16,31],"M":[17,27,21,21,17,17,17],"N":[17,17,25,21,19,17,17],"O":[14,17,17,17,17,17,14],"P":[30,17,17,30,16,16,16],"Q":[14,17,17,17,21,18,13],"R":[30,17,17,30,20,18,17],"S":[15,16,16,14,1,1,30],"T":[31,4,4,4,4,4,4],"U":[17,17,17,17,17,17,14],"V":[17,17,17,17,17,10,4],"W":[17,17,17,21,21,21,10],"X":[17,17,10,4,10,17,17],"Y":[17,17,17,10,4,4,4],"Z":[31,1,2,4,8,16,31],"-":[0,0,0,31,0,0,0],"%":[25,25,2,4,8,19,19]};
function box(x,y,w,h,c=ink){ctx.fillStyle=c;ctx.fillRect(x,y,w,h)}
function label(x,y,str,z=1,c=ink){for(let ch of str){glyphs[ch].forEach((row,j)=>{for(let i=0;i<5;i++)if(row&(16>>i))box(x+i*z,y+j*z,z,z,c)});x+=6*z}}
function oval(x,y,w,h,c=ink){for(let i=-h;i<=h;i++){let a=Math.round(w*Math.sqrt(1-i*i/(h*h)));box(x-a,y+i,2*a+1,1,c)}}
function star(x,y,r){box(x-r,y,2*r+1,1);box(x,y-r,1,2*r+1);if(r>2)box(x-1,y-1,3,3)}
function cat(on){star(8,15,3);star(69,7,2);star(12,55,2);star(70,51,3);oval(39,32,27,27);oval(39,33,24,25,paper);box(10,33,59,28,paper);
for(let j=0;j<19;j++){box(18,12+j,j+1,1);box(60-j,12+j,j+1,1)}oval(39,39,23,19);
for(let i=0;i<8;i++){box(21,19+i,i+1,1,paper);box(57-i,19+i,i+1,1,paper)}
for(let x of [10,59]){box(x,30,10,17);box(x+2,28,6,21);box(x+4,31,2,15,paper)}
for(let x of [29,49]){if(on&&t%4!==3){oval(x,37,3,5,paper);box(x,35,2,5)}else{box(x-4,38,9,2,paper);box(x-5,36,2,2,paper);box(x+4,36,2,2,paper)}}
box(37,42,5,2,paper);box(39,44,1,2,paper);box(35,46,4,1,paper);box(40,46,4,1,paper);
for(let x of [23,49]){oval(x+2,55,7,5);oval(x+2,55,5,3,paper);box(x,55,1,3);box(x+3,55,1,3)}box(17,60,45,2);
if(on){const y=14-t%2*2;box(70,y,2,9);box(71,y,5,2);oval(68,y+8,2,1)}}
function tape(on){box(84,12,69,45);box(86,10,65,49);box(87,14,63,40,paper);box(89,13,59,43,paper);box(90,16,57,2);box(90,20,38,1);box(133,20,14,1);box(90,24,57,19);box(111,30,15,7,paper);box(113,32,11,3);box(119,32,1,3,paper);
for(let x of [101,136]){oval(x,33,8,8,paper);oval(x,33,6,6);for(let i=0;i<4;i++){let a=(i*2+(on?t%2:0))*Math.PI/4;box(x+Math.round(4*Math.cos(a))-1,32+Math.round(4*Math.sin(a)),2,2,paper)}box(x-1,32,3,3,paper)}
for(let i=0;i<10;i++)box(100-(i>>1),46+i,37+2*(i>>1),1);for(let x of [103,134])oval(x,52,2,2,paper);box(113,50,11,3,paper);box(90,50,3,3);box(144,50,3,3);
for(let i=0;i<14;i++){let h=on?1+(i*7+t*3)%5:1;box(92+4*i,66-h,2,h)}}
const assets={cat:'耳机猫',tape:'磁带',kitty0:'白猫',kitty1:'黑猫',orbit0:'宇航员',orbit1:'土星',music0:'唱机',coffee:'咖啡',ghost:'幽灵',heart:'爱心',plant:'盆栽',game:'掌机'};
function sprite(id,f){
 const src=sprites[id], raw=atob(src[f%src.length]), right=id.endsWith('1'), neg=id.startsWith('orbit');
 const w=id==='music0'?85:96;
 for(let y=0;y<68;y++)for(let x=0;x<w;x++){
  let i=x+(right?64:0); if(!!(raw.charCodeAt(y*20+(i>>3))&(128>>(i%8)))!==neg)box(x+(w===85?5:0),y,1,1);
 }
}
function drawArt(a,f,fg,bg){
 const canvas=document.createElement('canvas');canvas.width=96;canvas.height=68;ctx=canvas.getContext('2d');ink=fg;paper=bg;
 const prev=t;t=f;const id=a.id,step=f%2;
 if(Object.hasOwn(sprites,id))sprite(id,f);
 else if(id==='cat'){ctx.translate(8,0);cat(true)}
 else if(id==='tape'){ctx.translate(-70,-2);tape(true)}
 else if(id==='coffee'){
  oval(69,36,13,12);oval(69,36,9,8,paper);box(19,22,48,23);oval(43,44,23,12);box(22,25,42,17,paper);oval(43,41,20,11,paper);box(22,27,42,4);box(13,56,65,3);box(18,59,55,2);
  for(let x of [31,43,55])for(let j=0;j<4;j++)box(x+((j+step)%2)*2,5+j*4,3,4);
  for(let x of [36,51])box(x,36,3,5);box(41,43,8,2);star(10,20,3);star(78,12,2);
 }else if(id==='ghost'){
  ctx.translate(0,step*3);oval(47,30,24,24);box(23,30,49,23);for(let i=0;i<4;i++)oval(29+12*i,52,6,6);for(let x of [36,54]){oval(x,29,6,8,paper);box(x-3+step*3,28,4,6)}star(10,32,4);star(83,13,3);star(79,52,2);
 }else if(id==='heart'){
  ['01110001110','11111011111','11111111111','11111111111','01111111110','00111111100','00011111000','00001110000','00000100000'].forEach((row,y)=>[...row].forEach((v,x)=>{if(+v)box(15+x*6,7+y*6,6,6)}));box(27,14,12,4,paper);box(23,18,4,7,paper);star(8,40,3+step);star(79,49,4-step);
 }else if(id==='plant'){
  box(46,15,4,31);for(const [x,y,d] of [[31,25,1],[62,16,-1]])for(let i=0;i<18;i++)box(x-6*d+i*d,y-8+i,(i<9?i+1:18-i)*d*2,2);
  box(25,38,45,6);for(let i=0;i<18;i++)box(28+(i>>2),44+i,39-2*(i>>2),1);box(36,49,3,4,paper);box(55,49,3,4,paper);box(44,55,6,2,paper);star(16,14,3-step);star(77,29,2+step);
 }else if(id==='game'){
  box(24,4,48,60);box(27,7,42,54,paper);box(30,10,36,26);box(33,13,30,19,paper);box(34,29,28,2);box(38+step*7,21,6,8);box(55,15,3,4);box(35,40,5,13);box(31,44,13,5);oval(55,48,3,3);oval(63,44,3,3);box(43,56,10,2);star(13,22,3);star(83,45,3);
 }else if(id==='custom'){
  const raw=atob(a.bits[f%a.bits.length]);for(let i=0;i<6528;i++)if(raw.charCodeAt(i>>3)&(128>>(i%8)))box(i%96,Math.floor(i/96),1,1);
 }
 t=prev;return canvas;
}
const fields={battery:['电量',60,14],mode:['工作模式',34,13],layer:['层级',23,13],output:['输出状态',60,18]};
function render(canvas,a,state,f){
 const fg=a.dark?'#d9e1cb':'#191f1b',bg=a.dark?'#191f1b':'#d9e1cb';
 if(a.motion==='off')f=0;
 const tile=drawArt(a,f,fg,bg);ctx=canvas.getContext('2d');ink=fg;paper=bg;ctx.imageSmoothingEnabled=false;box(0,0,160,68,bg);
 const w=Math.round(.96*a.scale),h=Math.round(.68*a.scale),dy=a.motion==='bounce'?[0,-2,0,2][f%4]:0;
 ctx.drawImage(tile,a.art.x,a.art.y+dy,w,h);
 const meter=state.bat;
 for(const k of Object.keys(fields)){
  let {x,y,show}=a[k];if(!show)continue;
  box(x,y,fields[k][1],fields[k][2],bg);
  if(k==='battery'){
   box(x,y+1,27,12);box(x+27,y+4,2,6);box(x+2,y+3,23,8,bg);box(x+3,y+4,Math.round(21*meter/100),6);label(x+36,y+4,meter+'%');
  }else if(k==='mode'){box(x,y,34,13);label(x+6,y+3,state.mode,1,bg)}
  else if(k==='layer'){label(x+3,y+3,'L'+state.layer)}
  else {label(x+1,y+2,state.conn,2);if(state.conn.startsWith('BLE'))for(let i=0;i<3;i++)box(x+49+4*i,y+12-4*i,3,4+i*4)}
 }
}
function bitmap(canvas,condition){const c=canvas.getContext('2d'),data=c.getImageData(0,0,canvas.width,canvas.height).data,arr=new Uint8Array(data.length/32);for(let i=0;i<data.length;i+=4)if(condition(data,i))arr[i>>5]|=128>>((i>>2)&7);return arr}
function b64(arr){return btoa(String.fromCharCode(...arr))}

