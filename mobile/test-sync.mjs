import assert from 'node:assert/strict';
import {syncDays,statsUUID,historyKey} from './sync.js';
const memory=new Map();
const storage={getItem:k=>memory.get(k),setItem:(k,v)=>memory.set(k,v)};
let index,today,status=0,pending=false,reads=0,available=false,amount=51,writeTimeouts=[];
const radio={
 getServices:async()=>available?[{uuid:'svc',characteristics:[{uuid:statsUUID}]}]:[],
 write:async(id,s,c,v,opts)=>{
   assert.equal(v.byteLength,9);assert.equal(c,statsUUID);assert.equal(v.getUint8(0),1);
   writeTimeouts.push(opts?.timeout);
   index=v.getUint16(1,true);today=v.getUint16(3,true);pending=true;
 },
 read:async()=>{
   reads++;
   const header=index===65535;
   const d=new DataView(new ArrayBuffer(pending?12:header?60:256));
   d.setUint8(0,1);d.setUint16(1,index,true);
   d.setUint8(3,pending?126:status);
   if(pending){pending=false;return d}
   d.setUint32(4,0x1234,true);d.setUint16(8,header?2:today-index,true);d.setUint16(10,61,true);
   if(header){
     d.setUint8(12,5);d.setUint8(13,60);d.setUint8(14,40);d.setUint8(15,2);
     d.setUint32(16,45000,true);d.setUint32(20,36000,true);
     new Uint8Array(d.buffer).set(new TextEncoder().encode('4d63f0d4'),36);
   }else if(index===65534){
     d.setUint8(12,1);d.setUint16(14,4,true); // pos 0 -> 'A'
     d.setUint8(16,2);d.setUint16(18,2,true); // pos 1 -> 'L2'
   }else d.setUint32(12,amount,true);
   return d;
 }
};
const run=()=>syncDays(radio,'mock','svc',storage,()=>{});
assert.match(await run(),/不支持/);
available=true;
await run();await run();
const v=JSON.parse(memory.get(historyKey));
assert.equal(reads,16);assert.equal(Object.keys(v.days).length,2);
assert.equal(v.labels[0],'A');assert.equal(v.labels[1],'L2');
assert.equal(writeTimeouts[0],30000);assert.equal(writeTimeouts[1],10000);
assert.equal(Object.values(v.days)[1][0],51);
assert.equal(v.power[0].uptime,45000);
assert.equal(v.versions[0],'4d63f0d4');
assert.deepEqual(Object.keys(v.estimated),[new Date((today-1)*86400000).toISOString().slice(0,10)]);
amount=50;await assert.rejects(run(),/回退/);
status=1;await assert.rejects(run(),/4 秒/);
status=2;await assert.rejects(run(),/就绪/);
assert.deepEqual(JSON.parse(memory.get(historyKey)),v);
console.log('Link stats polling, permission, dropout, atomic merge, dedup, metadata OK');
