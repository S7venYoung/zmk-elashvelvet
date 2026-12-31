import assert from 'node:assert/strict';
import {
  acquireLink,
  connectSaved,
  devicesKey,
  forgetDevices,
  hasRememberedDevices,
  loadDevices,
  rememberDevice,
  shouldAutoSync,
} from './link.js';

function makeStorage() {
  const map = new Map();
  return {
    getItem: k => map.get(k) ?? null,
    setItem: (k, v) => map.set(k, String(v)),
    removeItem: k => map.delete(k),
  };
}

const storage = makeStorage();
const svc = 'ae760000-6699-4a8c-857a-8d186f950d64';

// Corrupt / empty storage handling
storage.setItem(devicesKey, '{bad json');
assert.deepEqual(loadDevices(storage), []);
assert.equal(hasRememberedDevices(storage), false);

// MRU ordering, dedup, max cap (4)
for (const id of ['nano', 'solo', 'nano', 'h3', 'h4', 'h5']) rememberDevice(storage, id);
assert.deepEqual(loadDevices(storage), ['h5', 'h4', 'h3', 'nano']);
assert.equal(hasRememberedDevices(storage), true);

forgetDevices(storage);
assert.deepEqual(loadDevices(storage), []);
assert.equal(hasRememberedDevices(storage), false);

// 1) Silent auto-sync with no saved devices MUST NEVER call requestDevice
let pickerCalls = 0;
let connectCalls = [];
let getDevicesCalls = [];
let disconnectCalls = [];
let reachable = new Set();
const ble = {
  getDevices: async ids => { getDevicesCalls.push(ids); return ids.map(deviceId => ({deviceId})); },
  connect: async (id, _onDisc, opts) => {
    connectCalls.push({id, timeout: opts?.timeout});
    if (!reachable.has(id)) throw Error('unreachable');
  },
  disconnect: async id => { disconnectCalls.push(id); },
  requestDevice: async () => { pickerCalls++; return {deviceId: 'picked-nano'}; },
  setDisplayStrings: async () => {},
};

assert.equal(await acquireLink(ble, storage, svc, {silent: true}), null);
assert.equal(pickerCalls, 0);
assert.equal(connectCalls.length, 0);

// 2) Manual first pairing opens picker and saves ID only after connect succeeds
await assert.rejects(() => acquireLink(ble, storage, svc, {silent: false}), /unreachable/);
assert.equal(pickerCalls, 1);
assert.deepEqual(loadDevices(storage), []);

reachable.add('picked-nano');
const first = await acquireLink(ble, storage, svc, {silent: false});
assert.deepEqual(first, {deviceId: 'picked-nano', remembered: false});
assert.deepEqual(loadDevices(storage), ['picked-nano']);

// 3) Subsequent silent connect uses getDevices + connect WITHOUT opening picker
pickerCalls = 0;
connectCalls = [];
getDevicesCalls = [];
const second = await acquireLink(ble, storage, svc, {silent: true, connectTimeout: 7000});
assert.deepEqual(second, {deviceId: 'picked-nano', remembered: true});
assert.equal(pickerCalls, 0);
assert.deepEqual(getDevicesCalls, [['picked-nano']]);
assert.deepEqual(connectCalls, [{id: 'picked-nano', timeout: 7000}]);

// 4) Silent connect when device unreachable returns null and NEVER opens picker
reachable.clear();
pickerCalls = 0;
disconnectCalls = [];
assert.equal(await acquireLink(ble, storage, svc, {silent: true}), null);
assert.equal(pickerCalls, 0);
assert.deepEqual(disconnectCalls, ['picked-nano']);

// 5) Multi-host (Nano + standalone right half): falls back to second remembered host and promotes it
rememberDevice(storage, 'picked-solo');
assert.deepEqual(loadDevices(storage), ['picked-solo', 'picked-nano']);
reachable.add('picked-nano');
const promoted = await connectSaved(ble, storage, {timeout: 6000});
assert.deepEqual(promoted, {deviceId: 'picked-nano', remembered: true});
assert.deepEqual(loadDevices(storage), ['picked-nano', 'picked-solo']);

// 6) forcePick skips saved devices and remembers the newly selected device at front
ble.requestDevice = async () => { pickerCalls++; return {deviceId: 'picked-new'}; };
reachable.add('picked-new');
pickerCalls = 0;
connectCalls = [];
const repicked = await acquireLink(ble, storage, svc, {forcePick: true});
assert.deepEqual(repicked, {deviceId: 'picked-new', remembered: false});
assert.equal(pickerCalls, 1);
assert.deepEqual(connectCalls, [{id: 'picked-new', timeout: 20000}]);
assert.equal(loadDevices(storage)[0], 'picked-new');

// 7) Auto-sync gate checks (active, autoEnabled, hasSaved, cooldown)
assert.equal(shouldAutoSync({active: false, autoEnabled: true, hasSaved: true, now: 1000, lastAutoAt: 0}), true);
assert.equal(shouldAutoSync({active: true, autoEnabled: true, hasSaved: true, now: 1000, lastAutoAt: 0}), false);
assert.equal(shouldAutoSync({active: false, autoEnabled: false, hasSaved: true, now: 1000, lastAutoAt: 0}), false);
assert.equal(shouldAutoSync({active: false, autoEnabled: true, hasSaved: false, now: 1000, lastAutoAt: 0}), false);
assert.equal(shouldAutoSync({active: false, autoEnabled: true, hasSaved: true, now: 20000, lastAutoAt: 1000, cooldownMs: 30000}), false);
assert.equal(shouldAutoSync({active: false, autoEnabled: true, hasSaved: true, now: 31000, lastAutoAt: 1000, cooldownMs: 30000}), true);

console.log('Link silent reconnect, multi-host MRU, forcePick, cooldown OK');
