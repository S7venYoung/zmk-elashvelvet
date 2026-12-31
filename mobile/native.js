import {syncDays, historyKeyFor} from './sync.js';
import {
  acquireLink,
  devicesKeyFor,
  forgetDevices,
  hasRememberedDevices,
  rememberDevice,
  shouldAutoSync,
} from './link.js';
import {BleClient} from '@capacitor-community/bluetooth-le';
import {Filesystem, Directory} from '@capacitor/filesystem';
import {Share} from '@capacitor/share';

const service = 'ae760000-6699-4a8c-857a-8d186f950d64';
const characteristic = 'ae760001-6699-4a8c-857a-8d186f950d64';
const autoCooldownMs = 30000;
const modelKey = 'velvet.model.v1';

let initialized;
let active = false;
const lastAutoByModel = {velvet: 0, offsetkey: 0, sofle: 0};

const currentModel = () => {
  const m = localStorage.getItem(modelKey);
  return m === 'offsetkey' || m === 'sofle' ? m : 'velvet';
};
const modelConfig = (model = currentModel()) => {
  if (model === 'offsetkey') {
    return {
      model: 'offsetkey',
      label: 'Offsetkey Link',
      keyCount: 85,
      devicesKey: devicesKeyFor('offsetkey'),
      statsKey: historyKeyFor('offsetkey'),
    };
  }
  if (model === 'sofle') {
    return {
      model: 'sofle',
      label: 'Sofle Link',
      keyCount: 64,
      devicesKey: devicesKeyFor('sofle'),
      statsKey: historyKeyFor('sofle'),
    };
  }
  return {
    model: 'velvet',
    label: 'Velvet Link',
    keyCount: 61,
    devicesKey: devicesKeyFor('velvet'),
    statsKey: historyKeyFor('velvet'),
  };
};

const report = message => window.dispatchEvent(new CustomEvent('linkstatus', {detail: message}));
const autoEnabled = () => localStorage.getItem('velvet.auto') !== '0';

async function ensureInit() {
  if (!initialized) {
    initialized = BleClient.initialize({androidNeverForLocation: true}).catch(e => {
      initialized = undefined;
      throw e;
    });
  }
  await initialized;
}

function formatError(e) {
  const msg = e?.message || String(e);
  if (/encrypt|auth|pair|bond|removed/i.test(msg)) {
    return '需要重新配对（' + msg + '）· 长按双 Shift 4 秒后点「重新选择」';
  }
  return '连接失败 · ' + msg;
}

window.forgetLinks = () => {
  const cfg = modelConfig();
  forgetDevices(localStorage, cfg.devicesKey);
  lastAutoByModel[cfg.model] = 0;
  report('已清除记住的设备，下次连接需重新选择');
};

window.syncKeyboard = async ({silent = false, forcePick = false} = {}) => {
  if (!localStorage.getItem(modelKey)) return;
  const cfg = modelConfig();
  if (silent) {
    const now = Date.now();
    if (!shouldAutoSync({
      active,
      autoEnabled: autoEnabled(),
      hasSaved: hasRememberedDevices(localStorage, cfg.devicesKey),
      now,
      lastAutoAt: lastAutoByModel[cfg.model],
      cooldownMs: autoCooldownMs,
    })) {
      return;
    }
    lastAutoByModel[cfg.model] = now;
  } else if (active) {
    report('正在连接或同步，请稍候…');
    return;
  }
  active = true;
  let connectedId = null;
  try {
    await ensureInit();
    const link = await acquireLink(BleClient, localStorage, service, {
      storageKey: cfg.devicesKey,
      label: cfg.label,
      silent,
      forcePick,
      deferRemember: true,
      connectTimeout: silent ? 7000 : 8000,
      onDisconnect: id => {
        if (connectedId === id) connectedId = null;
      },
      report: silent ? () => {} : report,
    });
    if (!link) return;
    connectedId = link.deviceId;
    if (!silent) {
      report(link.remembered ? '已连接，正在同步…' : '已连接，如弹出系统配对请点「配对」…');
    }
    const summary = await syncDays(
      BleClient,
      link.deviceId,
      service,
      localStorage,
      silent ? () => {} : report,
      {keyCount: cfg.keyCount, storageKey: cfg.statsKey},
    );
    // Remember the host only after encrypted sync succeeds.
    rememberDevice(localStorage, link.deviceId, cfg.devicesKey);
    lastAutoByModel[cfg.model] = Date.now();
    report(summary);
  } catch (e) {
    if (!silent) {
      report(formatError(e));
    } else if (/encrypt|auth|pair|bond|removed/i.test(e?.message || '')) {
      report('需要重新配对 · 长按双 Shift 4 秒后点「重新选择」');
    }
  } finally {
    if (connectedId) {
      const id = connectedId;
      connectedId = null;
      await BleClient.disconnect(id).catch(() => {});
    }
    active = false;
    report(null);
  }
};

window.pickLink = async (manual = false) => {
  const cfg = modelConfig();
  let activeId = null;
  let owned = false;
  const server = {
    connected: false,
    async connect() {
      if (active) throw Error('正在同步，请稍后重试。');
      active = true;
      owned = true;
      try {
        await ensureInit();
        const link = await acquireLink(BleClient, localStorage, service, {
          storageKey: cfg.devicesKey,
          label: cfg.label,
          silent: false,
          forcePick: false,
          connectTimeout: 8000,
          onDisconnect: id => {
            if (activeId === id) {
              server.connected = false;
              activeId = null;
            }
          },
          report,
        });
        activeId = link.deviceId;
        server.connected = true;
        const needSync =
          manual || (autoEnabled() && Date.now() - lastAutoByModel[cfg.model] >= 60000);
        if (needSync) {
          try {
            report(
              await syncDays(BleClient, activeId, service, localStorage, report, {
                keyCount: cfg.keyCount,
                storageKey: cfg.statsKey,
              }),
            );
            lastAutoByModel[cfg.model] = Date.now();
          } catch (e) {
            report('统计同步失败 · ' + e.message);
          }
        }
        return server;
      } catch (e) {
        server.connected = false;
        activeId = null;
        if (owned) {
          owned = false;
          active = false;
        }
        throw e;
      }
    },
    async disconnect() {
      const id = activeId;
      server.connected = false;
      activeId = null;
      try {
        if (id) await BleClient.disconnect(id).catch(() => {});
      } finally {
        if (owned) {
          owned = false;
          active = false;
        }
      }
    },
    async getPrimaryService(uuid) {
      if (uuid !== service) throw Error('主题服务不匹配');
      return server;
    },
    async getCharacteristic(uuid) {
      if (uuid !== characteristic) throw Error('主题通道不匹配');
      return {
        writeValueWithResponse: bytes =>
          BleClient.write(
            activeId,
            service,
            characteristic,
            new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength),
            {timeout: 28000},
          ),
        readValue: () => BleClient.read(activeId, service, characteristic, {timeout: 4800}),
      };
    },
  };
  return {gatt: server};
};

window.shareTheme = async (blob, filename) => {
  try {
    const bytes = new Uint8Array(await blob.arrayBuffer());
    let binary = '';
    for (let i = 0; i < bytes.length; i += 8192) {
      binary += String.fromCharCode(...bytes.subarray(i, i + 8192));
    }
    const {uri} = await Filesystem.writeFile({
      path: filename,
      directory: Directory.Cache,
      data: btoa(binary),
    });
    await Share.share({files: [uri], dialogTitle: '导出主题'});
  } catch (e) {
    if (!/cancel/i.test(e.message)) alert('导出失败 · ' + e.message);
  }
};
