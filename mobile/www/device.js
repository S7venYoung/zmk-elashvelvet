/* SPDX-License-Identifier: MIT */
'use strict';
(() => {
 const dialog=$('device'), write=$('write-device'), close=$('end-device');
 const status=$('device-result'), bar=$('transfer');
 let busy=false, snapshot, cancelled=false;
 function panel(a,side){
  const [w,h]=position('art',a), frames=[];
  const count=a.motion==='off'?1:(a.bits?.length||sprites[a.id]?.length||4);
  if(count>4)throw Error('图案最多支持四帧');
  for(let i=0;i<count;i++){
   const c=document.createElement('canvas');c.width=96;c.height=68;
   const g=c.getContext('2d');g.fillStyle='white';g.fillRect(0,0,96,68);g.imageSmoothingEnabled=false;
   g.drawImage(drawArt(a,i,'black','white'),0,0,w,h);
   frames.push(bitmap(c,(d,j)=>d[j]<128));
  }
  const n=[1,2,3,4].find(n=>!(count%n)&&frames.every((f,i)=>f.every((v,j)=>frames[i%n][j]===v)));
  const body=new Uint8Array(16+n*816);
  body.set([1,side,+a.dark+(a.motion==='bounce'?2:0),n,a.art.x,a.art.y,w,h]);
  ['battery','mode','layer','output'].forEach((k,i)=>body.set(a[k].show?[a[k].x,a[k].y]:[255,0],8+i*2));
  for(let i=0;i<n;i++)body.set(frames[i],16+i*816);
  let crc=-1;
  for(const b of body){crc^=b;for(let i=0;i<8;i++)crc=(crc>>>1)^((crc&1)?0xedb88320:0)}
  return {body,side,crc:(~crc)>>>0,name:side?'右手':'左手'};
 }
 // ZMK Studio protobuf fields and byte-stuffed serial frames.
 function vi(n){const a=[];while(n>=128){a.push((n&127)|128);n>>>=7}return [...a,n]}
 const num=(k,v)=>[...vi(8*k),...vi(v)],msg=(k,v)=>[...vi(8*k+2),...vi(v.length),...v];
 function decode(b){
  if(!b)throw Error('设备未返回预期数据，请核对两手固件版本和 DYA 解锁状态。');
  const fields={};let i=0;
  function read(){let v=0;for(let j=0;j<10&&i<b.length;j++){const x=b[i++];v+=(x&127)*2**(7*j);if(x<128)return v}throw Error('串口数据不完整')}
  while(i<b.length){const tag=read(),k=Math.floor(tag/8),w=tag%8;let v;
   if(!w)v=read();else{const n=w===2?read():w===1?8:w===5?4:-1;
    if(n<0||i+n>b.length)throw Error('无法解析串口数据');v=b.slice(i,i+=n)}
   (fields[k]??=[]).push(v);
  }return fields;
 }
 function serialRPC(reader,writer){
  let seq=1000,active=false,escaped=false,frame=[];
  return async payload=>{
   const id=++seq, bytes=[171];
   for(const x of [...num(1,id),...msg(100,payload)]){if(x>=171&&x<=173)bytes.push(172);bytes.push(x)}
   bytes.push(173);
   let timer,expired=false;
   const timeout=new Promise((_,reject)=>{timer=setTimeout(()=>{expired=true;reject(Error('键盘应答超时。请检查是否选对了右手、两手是否在线，关闭 DYA 后重试。'))},5500)});
   try{
    await Promise.race([writer.write(Uint8Array.from(bytes)),timeout]);
    while(!expired){const {value,done}=await Promise.race([reader.read(),timeout]);
     if(done)throw Error('串口已断开');
     for(const x of value){
      if(escaped){frame.push(x);escaped=false}
      else if(x===171){active=true;frame=[]}
      else if(!active)continue;
      else if(x===172)escaped=true;
      else if(x===173){active=false;const raw=decode(Uint8Array.from(frame))[1]?.[0];
       if(!raw)continue;
       const reply=decode(raw);if(reply[1]?.[0]===id)return decode(reply[100]?.[0]);
      }else frame.push(x);
      if(frame.length>8192)throw Error('串口数据超出限制');
     }
    }
   }finally{clearTimeout(timer)}
  };
 }
 const errors=['','设备拒绝请求，请确认固件版本和图案','分块顺序错误，请重新写入','图案或布局校验失败','闪存写入或回读失败','无线应答超时，请确认两手已唤醒并连接','请检查 USB 数据线和当前输出','保存选择失败，请用双 Shift 切换','正在等待空闲','请先给两手写入自定义主题'];
 const service='ae760000-6699-4a8c-857a-8d186f950d64', characteristic='ae760001-6699-4a8c-857a-8d186f950d64';
 const action=$('device-action'), cancel=$('cancel-device');
 let wireless=false;
 const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
 async function bounded(task,ms=12000){
  let t;
  try{return await Promise.race([task,new Promise((_,reject)=>{t=setTimeout(()=>reject(Error('蓝牙等待超时，请长按双 Shift 后重试。')),ms)})])}
  finally{clearTimeout(t)}
 }
 function bluetoothRPC(io,server){
  return async req=>{
   for(let offset=0,i=0;offset<req.length;offset+=19,i++){
    if(cancelled)throw Error('已取消操作');
    if(!server.connected)throw Error('蓝牙已断开，请重新开启 Velvet Link。');
    const bytes=req.subarray(offset,offset+19),part=new Uint8Array(1+bytes.length);
    part[0]=i|(offset?0:128)|(offset+bytes.length===req.length?64:0);part.set(bytes,1);
    await bounded(io.writeValueWithResponse(part),30000);
   }
   const until=Date.now()+7000;
   for(let wait=40;Date.now()<until;wait=Math.min(200,wait+40)){
    await delay(wait);
    if(!server.connected)throw Error('蓝牙已断开，请重新开启 Velvet Link。');
    const raw=await bounded(io.readValue(),5000),ack=new Uint8Array(raw.buffer,raw.byteOffset,raw.byteLength);
    if(ack.length!==20)throw Error('蓝牙应答长度有误，请检查固件。');
    if(ack.some(Boolean))return ack;
    if(cancelled)throw Error('已取消操作');
   }
   throw Error('未收到设备应答，请保持两手唤醒后重试。');
  };
 }
 async function discover(rpc){
  const reply=await rpc(msg(1,[])),items=decode(reply[1]?.[0])[1]||[],ids=new Map();
  for(const item of items){const m=decode(item);ids.set(new TextDecoder().decode(m[2]?.[0]),m[1]?.[0]??0)}
  if(!ids.has('velvet_display'))throw Error('请选择 Velvet46 Nano 或独立模式的 Velvet Pro 右手串口。');
  const nano=!ids.has('velvet_dual_mode'),idx=ids.get('velvet_display');
  return makeConnection(nano,async req=>{
   const reply=await rpc(msg(2,[...num(1,idx),...msg(2,req)]));
   return decode(decode(reply[2]?.[0])[2]?.[0])[1]?.[0];
  });
 }
 function makeConnection(nano,send){
  const link=nano===null,connection={nano,chunk:nano?12:40};
  connection.call=async ({side,crc,name},op,pos=0,data=[])=>{
   const req=new Uint8Array(11+data.length),view=new DataView(req.buffer);
   req.set([86,84,1,op,side]);view.setUint32(5,op&&op!==6?crc:0,true);view.setUint16(9,pos,true);req.set(data,11);
   const until=Date.now()+120000;let failures=0;
   while(Date.now()<until){
    if(cancelled)throw Error('已取消上传');
    const ack=await send(req);
    if(!ack||ack.length<16||!req.subarray(0,11).every((x,i)=>x===ack[i]))throw Error('设备未识别主题协议，请更新左右手和 Nano 固件。');
    if(link){
     const isNano=ack[17]===12&&ack[18]===0,isSolo=ack[17]===40&&ack[18]===1;
     if(ack[19]!==3||ack[16]!==1||!(isNano||isSolo)||(connection.nano!==null&&connection.nano!==isNano))throw Error('请检查 Velvet Link 的固件版本。');
     connection.nano=isNano;connection.chunk=ack[17];
    }else if(op===0&&action.value!=='upload'&&ack[19]!==1)throw Error('切换已有主题需更新支持 Velvet Link 的固件。');
    const code=ack[11];
    if(code===8){status.textContent='设备忙，已暂停。松键后自动继续，请勿同时使用另一连接。';await new Promise(r=>setTimeout(r,300));continue}
    if(code===5&&++failures<3){await new Promise(r=>setTimeout(r,200));continue}
    if(code)throw Error(name+' · '+(errors[code]||'未知错误'));
    if(op===0&&nano&&!(ack[16]===1&&ack[17]===12&&ack[18]===0))throw Error('请更新 Nano 固件后再通过 Dongle 写入。');
    if((op===4||op===5)&&new DataView(ack.buffer,ack.byteOffset).getUint32(12,true)!==crc)throw Error(name+' · 回读校验失败');
    return;
   }
   throw Error('等待空闲超时，请松开按键后重新上传。');
  };
  return connection;
 }
 function refresh(){
  const uploading=action.value==='upload',supported=wireless?!!window.pickLink:!!navigator.serial;
  $('link-ble').setAttribute('aria-pressed',String(wireless));$('link-usb').setAttribute('aria-pressed',String(!wireless));
  $('steps-usb').hidden=wireless;$('steps-ble').hidden=!wireless;$('device-project').hidden=!uploading;
  $('device-warning').textContent=uploading?'仅替换自定义主题 7，保留内置主题、键位和配对。建议先导出 JSON。':'只切换当前模式的主题，已保存的自定义图案会保留。';
  write.textContent=(wireless?'连接蓝牙':'选择串口')+(uploading?'并写入':'并切换');
  bar.value=0;status.className='';write.disabled=!supported||!!request||(!snapshot&&uploading);
  status.textContent=!supported?(wireless?'原生蓝牙模块加载失败，请重启应用。':'此浏览器不支持 Web Serial，请用电脑 Chrome 或 Edge 打开 HTTPS 页面。'):request?'请等生成完成，再重新打开写入窗口。':!snapshot&&uploading?'请检查主题名称和图案，再重新打开写入窗口。':wireless?'请先更新支持 Velvet Link 的固件。':uploading?'等待选择串口 · '+snapshot.map(x=>x.name+' '+x.body[3]+' 帧').join(' / '):'请确认已更新支持切换主题的固件。';
 }
 on('link-usb',()=>{wireless=false;refresh()});on('link-ble',()=>{wireless=true;refresh()});
 action.onchange=refresh;
 on('cancel-device',()=>{cancelled=true;cancel.disabled=true;status.textContent='正在结束当前数据包…'});
 dialog.oncancel=e=>{if(busy)e.preventDefault()};
 on('install',()=>{
  snapshot=null;action.value='upload';wireless=true;
  try{
   const src=parseProject(project());$('device-name').textContent=src.name;
   for(const s of ['L','R'])render($('send-'+s),src[s],state(s),0);
   snapshot=[panel(src.L,0),panel(src.R,1)];
  }catch{$('device-name').textContent='当前项目无法写入'}
  refresh();dialog.showModal();dialog.scrollTop=0;
 });
 on('write-device',async()=>{
  if(busy||write.disabled)return;
  busy=write.disabled=close.disabled=action.disabled=$('link-ble').disabled=$('link-usb').disabled=true;
  cancelled=cancel.disabled=false;bar.value=0;status.className='';
  let port,reader,writer,opened=false,phase=0,device,connection;
  const [left,right]=snapshot||[{side:0,name:'左手'},{side:1,name:'右手'}];
  const message=(s,v)=>{status.textContent=s;bar.value=v};
  try{
   if(wireless){
    message('请选择 Velvet Link…',0);
    device=await window.pickLink();
    if(cancelled)throw Error('已取消操作');
    message('正在连接 Velvet Link，等待加密确认…',1);
    const server=await bounded(device.gatt.connect(),25000);
    const svc=await bounded(server.getPrimaryService(service)),io=await bounded(svc.getCharacteristic(characteristic));
    connection=makeConnection(null,bluetoothRPC(io,server));
   }else{
    message('请选择 Nano 或独立模式右手的串口…',0);
    port=await navigator.serial.requestPort({filters:[{usbVendorId:0x1d50,usbProductId:0x615e}]});
    await port.open({baudRate:9600,bufferSize:8192});opened=true;
    reader=port.readable.getReader();writer=port.writable.getWriter();
    message('正在识别设备和主题协议…',1);await delay(220);
    connection=await discover(serialRPC(reader,writer));
   }
   const call=connection.call;
   await call(right,0);message('正在检查左手分体连接…',3);await call(left,0);
   const chunkSize=connection.chunk;
   if(action.value!=='upload'){
    await call(right,6,Number(action.value));
    message((connection.nano?'Nano':'独立模式')+' 已选择 '+action.selectedOptions[0].textContent,100);return;
   }
   let sent=0;const total=left.body.length+right.body.length;
   for(const side of snapshot){const {body,name}=side;
    await call(side,1,body.length);
    for(let i=0;i<body.length;i+=chunkSize){
     const chunk=body.subarray(i,i+chunkSize);await call(side,2,i,chunk);sent+=chunk.length;
     message(name+' · 已传输 '+(i+chunk.length)+' / '+body.length+' 字节',5+85*sent/total);
    }
    await call(side,3,body.length);
   }
   phase=1;message('两手校验通过，正在写入左手…',91);await call(left,4,left.body.length);
   message('左手回读通过，正在写入右手…',95);await call(right,4,right.body.length);
   phase=2;message('两手回读通过，正在选择主题 7…',99);await call(right,5);
   message(connection.nano?'左右手图案已保存并通过校验，Nano 已选择自定义主题。':'左右手图案已保存并通过校验，独立模式已选择自定义主题。插回 Nano 后可用双 Shift 切换。',100);
  }catch(e){
   status.className='fail';
   const err=wireless?(e.name==='NotFoundError'?(device?'未找到主题服务，请更新固件后重试。':'未选择设备，请长按双 Shift 开启 Velvet Link。'):e.name==='NetworkError'||e.name==='InvalidStateError'||e.name==='SecurityError'?'蓝牙连接或加密失败，请检查权限并重新开启 Velvet Link。':e.message):e.name==='NotFoundError'?'已取消选择串口。':e.name==='NetworkError'||e.name==='InvalidStateError'?'串口断开或被占用，请关闭 DYA 后重试。':e.message;
   status.textContent=err+(phase===1?' 两手可能只写入了一侧，请重传整套主题。':phase===2?' 两手已保存，可用双 Shift 选择主题 7。':'');
  }finally{
   if(device?.gatt)try{await device.gatt.disconnect()}catch{}
   if(reader){try{await reader.cancel()}catch{}reader.releaseLock()}
   if(writer){try{await writer.abort()}catch{}writer.releaseLock()}
   if(opened)try{await port.close()}catch{}
   busy=write.disabled=close.disabled=action.disabled=$('link-ble').disabled=$('link-usb').disabled=false;cancel.disabled=true;
  }
 });
})();
