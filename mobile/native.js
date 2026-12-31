import {BleClient} from '@capacitor-community/bluetooth-le';
import {Filesystem, Directory} from '@capacitor/filesystem';
import {Share} from '@capacitor/share';

const service = 'ae760000-6699-4a8c-857a-8d186f950d64';
const characteristic = 'ae760001-6699-4a8c-857a-8d186f950d64';

window.pickLink = async () => {
  await BleClient.initialize({androidNeverForLocation:true});
  await BleClient.setDisplayStrings({
    scanning:'正在寻找 Velvet Link…', cancel:'取消',
    availableDevices:'选择键盘', noDeviceFound:'未发现设备，请重新长按双 Shift'
  });
  const {deviceId} = await BleClient.requestDevice({services:[service]});
  const server = {
    connected:false,
    async connect(){
      await BleClient.connect(deviceId, () => {server.connected=false}, {timeout:20000});
      server.connected=true;
      return server;
    },
    async disconnect(){
      server.connected=false;
      await BleClient.disconnect(deviceId);
    },
    async getPrimaryService(uuid){
      if(uuid!==service) throw Error('主题服务不匹配');
      return server;
    },
    async getCharacteristic(uuid){
      if(uuid!==characteristic) throw Error('主题通道不匹配');
      return {
        writeValueWithResponse: bytes => BleClient.write(deviceId,service,characteristic,
          new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),{timeout:28000}),
        readValue: () => BleClient.read(deviceId,service,characteristic,{timeout:4800})
      };
    }
  };
  return {gatt:server};
};

window.shareTheme = async (blob,filename) => {
  try {
    const bytes = new Uint8Array(await blob.arrayBuffer());
    let binary='';
    for(let i=0;i<bytes.length;i+=8192) binary+=String.fromCharCode(...bytes.subarray(i,i+8192));
    const {uri}=await Filesystem.writeFile({path:filename,directory:Directory.Cache,data:btoa(binary)});
    await Share.share({files:[uri],dialogTitle:'导出主题'});
  } catch(e) {
    if(!/cancel/i.test(e.message)) alert('导出失败 · '+e.message);
  }
};
