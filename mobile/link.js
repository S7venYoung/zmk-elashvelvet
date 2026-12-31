// Remembered Link host IDs (MRU order), scoped per keyboard model (Velvet / Offsetkey / Sofle).
export const devicesKey = 'velvet.link.devices.v1';
const maxDevices = 4;

export function devicesKeyFor(model = 'velvet') {
  if (model === 'offsetkey') return 'offsetkey.link.devices.v1';
  if (model === 'sofle') return 'sofle.link.devices.v1';
  return devicesKey;
}

export function loadDevices(storage, key = devicesKey) {
  try {
    const raw = storage.getItem(key);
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

export function rememberDevice(storage, deviceId, key = devicesKey) {
  if (typeof deviceId !== 'string' || !deviceId) return [];
  const next = [deviceId, ...loadDevices(storage, key).filter(id => id !== deviceId)].slice(0, maxDevices);
  storage.setItem(key, JSON.stringify(next));
  return next;
}

export function forgetDevices(storage, key = devicesKey) {
  storage.removeItem(key);
}

export function hasRememberedDevices(storage, key = devicesKey) {
  return loadDevices(storage, key).length > 0;
}

export async function connectSaved(ble, storage, {
  storageKey = devicesKey,
  timeout = 8000,
  onDisconnect = () => {},
  report = () => {},
} = {}) {
  const saved = loadDevices(storage, storageKey);
  for (const deviceId of saved) {
    try {
      if (typeof ble.getDevices === 'function') {
        await ble.getDevices([deviceId]).catch(() => {});
      }
      report('正在连接已配对键盘…');
      await ble.connect(deviceId, () => onDisconnect(deviceId), {timeout});
      rememberDevice(storage, deviceId, storageKey);
      return {deviceId, remembered: true};
    } catch {
      await ble.disconnect(deviceId).catch(() => {});
    }
  }
  return null;
}

export async function acquireLink(ble, storage, service, {
  storageKey = devicesKey,
  label = 'Velvet Link',
  silent = false,
  forcePick = false,
  deferRemember = false,
  connectTimeout = 8000,
  pickTimeout = 20000,
  onDisconnect = () => {},
  report = () => {},
} = {}) {
  if (!forcePick) {
    const saved = await connectSaved(ble, storage, {
      storageKey,
      timeout: connectTimeout,
      onDisconnect,
      report,
    });
    if (saved) return saved;
  }
  if (silent) return null;
  report(`请选择 ${label}…`);
  if (typeof ble.setDisplayStrings === 'function') {
    await ble.setDisplayStrings({
      scanning: `正在寻找 ${label}…`,
      cancel: '取消',
      availableDevices: '选择键盘',
      noDeviceFound: '未发现设备，首次请长按双 Shift 4 秒',
    });
  }
  const {deviceId} = await ble.requestDevice({services: [service]});
  report(`正在连接 ${label}…`);
  try {
    await ble.connect(deviceId, () => onDisconnect(deviceId), {timeout: pickTimeout});
    if (!deferRemember) rememberDevice(storage, deviceId, storageKey);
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
