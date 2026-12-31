// Remembered Velvet Link host IDs (MRU order). Each host (Nano / standalone right)
// keeps its own persistent BLE bond and identity, so keep up to 4 IDs.
export const devicesKey = 'velvet.link.devices.v1';
const maxDevices = 4;

export function loadDevices(storage) {
  try {
    const raw = storage.getItem(devicesKey);
    const parsed = raw ? JSON.parse(raw) : [];
    if (!Array.isArray(parsed)) return [];
    const seen = new Set();
    const out = [];
    for (const id of parsed) {
      if (typeof id === 'string' && id && !seen.has(id)) {
        seen.add(id);
        out.push(id);
        if (out.length >= maxDevices) break;
      }
    }
    return out;
  } catch {
    return [];
  }
}

export function rememberDevice(storage, deviceId) {
  if (typeof deviceId !== 'string' || !deviceId) return [];
  const next = [deviceId, ...loadDevices(storage).filter(id => id !== deviceId)].slice(0, maxDevices);
  storage.setItem(devicesKey, JSON.stringify(next));
  return next;
}

export function forgetDevices(storage) {
  storage.removeItem(devicesKey);
}

export function hasRememberedDevices(storage) {
  return loadDevices(storage).length > 0;
}

export async function connectSaved(ble, storage, {
  timeout = 8000,
  onDisconnect = () => {},
  report = () => {},
} = {}) {
  const saved = loadDevices(storage);
  for (const deviceId of saved) {
    try {
      // Populate iOS CoreBluetooth peripheral cache from known UUID without scanning/prompting.
      if (typeof ble.getDevices === 'function') {
        await ble.getDevices([deviceId]).catch(() => {});
      }
      report('正在连接已配对键盘…');
      await ble.connect(deviceId, () => onDisconnect(deviceId), {timeout});
      rememberDevice(storage, deviceId);
      return {deviceId, remembered: true};
    } catch {
      await ble.disconnect(deviceId).catch(() => {});
    }
  }
  return null;
}

export async function acquireLink(ble, storage, service, {
  silent = false,
  forcePick = false,
  connectTimeout = 8000,
  pickTimeout = 20000,
  onDisconnect = () => {},
  report = () => {},
} = {}) {
  if (!forcePick) {
    const saved = await connectSaved(ble, storage, {timeout: connectTimeout, onDisconnect, report});
    if (saved) return saved;
  }
  // Silent background sync must never open the OS Bluetooth picker.
  if (silent) return null;
  report('请选择 Velvet Link…');
  if (typeof ble.setDisplayStrings === 'function') {
    await ble.setDisplayStrings({
      scanning: '正在寻找 Velvet Link…',
      cancel: '取消',
      availableDevices: '选择键盘',
      noDeviceFound: '未发现设备，首次请长按双 Shift 4 秒',
    });
  }
  const {deviceId} = await ble.requestDevice({services: [service]});
  report('正在连接 Velvet Link…');
  try {
    await ble.connect(deviceId, () => onDisconnect(deviceId), {timeout: pickTimeout});
    rememberDevice(storage, deviceId);
    return {deviceId, remembered: false};
  } catch (e) {
    await ble.disconnect(deviceId).catch(() => {});
    throw e;
  }
}

export function shouldAutoSync({
  active = false,
  autoEnabled = true,
  hasSaved = false,
  now = Date.now(),
  lastAutoAt = 0,
  cooldownMs = 30000,
} = {}) {
  return !active && autoEnabled && hasSaved && (lastAutoAt === 0 || now - lastAutoAt >= cooldownMs);
}
