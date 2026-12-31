// Read-only daily snapshots. Never send statistics commands on the theme channel.
export const statsUUID='ae760002-6699-4a8c-857a-8d186f950d64';
export const historyKey='velvet.stats.v1';
export function historyKeyFor(model='velvet'){
  if(model==='offsetkey')return 'offsetkey.stats.v1';
  if(model==='sofle')return 'sofle.stats.v1';
  return historyKey;
}
export async function syncDays(ble,id,service,storage,progress,options={}){
  const keyCount=options.keyCount||61;
  const storeKey=options.storageKey||historyKey;
  const services=await ble.getServices(id);
  if(!services.some(s=>s.uuid.toLowerCase()===service &&
      s.characteristics.some(c=>c.uuid.toLowerCase()===statsUUID))){
    return '当前固件不支持统计同步，主题功能可正常使用。';
  }
  const raw=storage.getItem(storeKey);
  const state=JSON.parse(raw||'{"days":{}}');
  const now=new Date();
  const today=Math.floor(Date.UTC(now.getFullYear(),now.getMonth(),now.getDate())/86400000);
  const localSeconds=now.getHours()*3600+now.getMinutes()*60+now.getSeconds();
  let firstWrite=true;
  const get=async index=>{
    const command=new DataView(new ArrayBuffer(9));
    command.setUint8(0,1);command.setUint16(1,index,true);
    command.setUint16(3,today,true);command.setUint32(5,localSeconds,true);
    // The first encrypted GATT write triggers the OS Bluetooth pairing prompt on initial setup.
    const writeTimeout=firstWrite?30000:10000;
    firstWrite=false;
    await ble.write(id,service,statsUUID,command,{timeout:writeTimeout});
    // The host retrieves each row over the split radio on a worker.
    // Read only after a complete row is ready; never reissue a pending write.
    const deadline=Date.now()+30000;
    let data;
    for(let wait=55;;wait=Math.min(250,wait+45)){
      await new Promise(resolve=>setTimeout(resolve,wait));
      data=await ble.read(id,service,statsUUID,{timeout:10000});
      if(data.byteLength<12||data.getUint8(0)!==1||data.getUint16(1,true)!==index)throw Error('统计数据版本或序号不符');
      const status=data.getUint8(3);
      if(status===0)break;
      if(status===1)throw Error('请断开后长按双 Shift 4 秒，重新连接以授权读取统计');
      if(status!==126||Date.now()>=deadline)throw Error('两手统计未就绪，请唤醒两手并松键后重试');
    }
    const source=data.getUint32(4,true);
    if(!source||state.source&&state.source!==source)throw Error('键盘与本机记录不匹配，请先备份');
    state.source=source;
    return data;
  };
  const header=await get(65535);
  if(header.byteLength!==12&&header.byteLength!==36&&header.byteLength!==60)throw Error('状态头长度异常');
  state.versions=header.byteLength===60?[36,44,52].map(offset=>{
    const label=String.fromCharCode(...new Uint8Array(header.buffer,header.byteOffset+offset,8)).replace(/\x00+$/,'');
    return /^[0-9a-f]{7,8}$/i.test(label)?label:null;
  }):null;
  state.power=header.byteLength===12?null:[12,24].map(offset=>{
    const flags=header.getUint8(offset);
    if(!(flags&1))return null;
    const level=header.getUint8(offset+1),drop=header.getUint8(offset+2);
    if((level>100&&level!==255)||drop>100)throw Error('电池样本无效');
    const uptime=header.getUint32(offset+4,true),elapsed=header.getUint32(offset+8,true);
    return {level:level===255?null:level,charging:!!(flags&2),drop,
      uptime:uptime===0xffffffff?null:uptime,elapsed:flags&4?elapsed:null};
  });
  const estimateMask=header.byteLength>=36?header.getUint8(15)|(header.getUint8(27)<<8):0;
  state.estimated??={};
  const count=header.getUint16(8,true);
  if(count>181||header.getUint16(10,true)!==keyCount)throw Error('键盘型号与统计布局不符，请确认已选择正确的键盘型号');
  const expectedRowBytes=12+keyCount*4;
  const received=new Set();
  for(let i=0;i<count;i++){
    progress('同步按键统计 '+(i+1)+' / '+count);
    const data=await get(i);
    const day=data.getUint16(8,true);
    if(data.byteLength!==expectedRowBytes||day>today||day<today-180||received.has(day)||data.getUint16(10,true)!==keyCount)throw Error('统计记录不完整');
    received.add(day);
    const date=new Date(day*86400000).toISOString().slice(0,10);
    const values=Array.from({length:keyCount},(_,k)=>data.getUint32(12+4*k,true));
    if(state.days[date]?.some((n,k)=>values[k]<n))throw Error('计数回退，已保留原记录');
    if(today-day<14&&(estimateMask&(1<<(today-day))))state.estimated[date]=true;
    state.days[date]=values;
  }
  if(storage.getItem(storeKey)!==raw)throw Error('本机记录已变动，请重新同步');
  state.last=now.getTime();
  storage.setItem(storeKey,JSON.stringify(state));
  return count?'已同步 '+count+' 天记录':'键盘暂无可同步记录';
}
