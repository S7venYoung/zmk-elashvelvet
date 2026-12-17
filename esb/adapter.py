from pathlib import Path
import hashlib
import shutil
import urllib.request

HOST_ADDRESS = bytes.fromhex('CA 75 2E 91')
HERE = Path(__file__).resolve().parent

def swap(path, anchor, replacement):
    text = path.read_text()
    if text.count(anchor) != 1:
        raise ValueError(f'{path}: expected one {anchor!r}')
    path.write_text(text.replace(anchor, replacement))

def slots(src, cache):
    # Only the MPSL session helper, no split protocol or hop code.
    base = ('https://raw.githubusercontent.com/badjeff/zmk-feature-split-esb/'
            '63800890d4e739fc6462fdc18ae1352ff0db20d6/src/split/esb/')
    for name, digest in (
        ('timeslot.c', '5d0e4ed34dd706a47224569322727f8bacf2bb733302daf05bb188d865cf6edf'),
        ('timeslot.h', '3c8316cd893c435044219af45f75757f00929e074e5594b2bd7b98d205b28c7f')):
        data = (cache / name).read_bytes() if cache else urllib.request.urlopen(base + name, timeout=30).read()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(name)
        (src / name).write_bytes(data)
    for key, value in [('REQUEST_TIMEOUT_US',1000000),('LENGTH_US',10000),
                       ('EXT_MARGIN_MARGIN',4000),('REQ_EARLIEST_MARGIN',2000)]:
        swap(src/'timeslot.c', 'CONFIG_ZMK_SPLIT_ESB_TIMESLOT_'+key, str(value))
    shutil.copyfile(HERE/'slot.inc', src/'velvet_slot.inc')
    (src.parent/'modules/modules.cmake').write_text('# SDK already patched for SDC\n')
    with (src.parent/'CMakeLists.txt').open('a') as f:
        f.write('\nif(CONFIG_ZMK_SPLIT_ESB)\n  target_sources(app PRIVATE $'+'{CMAKE_CURRENT_LIST_DIR}/src/timeslot.c)\nendif()\n')
    swap(src.parent/'Kconfig', '    select ESB\n', '''    select ESB
    select ESB_DYNAMIC_INTERRUPTS
    select DYNAMIC_INTERRUPTS
    select DYNAMIC_DIRECT_INTERRUPTS
    select MPSL_DYNAMIC_INTERRUPTS
    select MPSL_ASSERT_HANDLER
''')
    link = src/'esb_link.c'
    anchor = 'int esb_link_init(esb_link_rx_callback_t callback) {'
    swap(link,anchor,'#include "velvet_slot.inc"\n\n'+anchor)
    text = link.read_text()
    for start, end, body in [
        ('    error = esb_init(&config);','    hop_start();','''    saved_radio = config;
    zmk_split_esb_timeslot_init(ownership);
    zmk_split_esb_timeslot_open_session();
'''),
        ('        int stop_error = esb_stop_rx();','        esb_stat_tx_cleared();','        zmk_split_esb_timeslot_close_session();\n'),
        ('    int start_error = esb_link_role_start();','    hop_start();','    zmk_split_esb_timeslot_open_session();\n')]:
        pos=text.index(start)
        text=text[:pos]+body+text[text.index(end,pos):]
    link.write_text(text)
    swap(src/'hop.c', '    unsigned int key = irq_lock();', '''    extern bool velvet_slot_active(void);
    unsigned int key = irq_lock();
    if (!velvet_slot_active()) {
        irq_unlock(key);
        return;
    }''')
    # No exclusive RADIO boot survey while BLE is active.
    path = src/'hop_central.c'
    text = path.read_text()
    i = text.index('    uint8_t channels[HOP_COUNT];',text.index('void hop_boot_mask(void)'))
    j = text.index('    /* Pre-traffic:',i)
    path.write_text(text[:i]+"""    /* Restore the persisted mask without touching BLE-owned RADIO. */
    (void)survey_threshold_dbm;
    if (hop_policy_mask_active_count(pending_mask, HOP_COUNT) == HOP_COUNT) return;
""" + text[j:])
    path = src/'esb_link_peripheral.c'
    text = path.read_text().replace('esb_write_payload(payload)', 'velvet_slot_send(payload)')
    text = text.replace('struct radio_setting {','''extern int velvet_slot_send(const struct esb_payload *payload);
extern bool velvet_slot_active(void);

struct radio_setting {''')
    text = text.replace('int error = setting->apply(value);','int error = velvet_slot_active() ? setting->apply(value) : -EBUSY;')
    text = text.replace('int error = esb_start_tx();','int error = velvet_slot_active() ? esb_start_tx() : -EBUSY;')
    text = text.replace('    (void)esb_flush_tx();', '    if (velvet_slot_active()) (void)esb_flush_tx();')
    path.write_text(text)

def adapt(mode, module, app, cache=None):
    src = module/'src'
    # Cormoran relay events are larger than upstream events. Retain stack checks.
    swap(module/'CMakeLists.txt', '-Wstack-usage=256', '-Wstack-usage=768')
    swap(src/'esb_keepalive.h', '#define ESB_KEEPALIVE_BITMAP_BYTES 8',
         '#define ESB_KEEPALIVE_BITMAP_BYTES 10')
    anchor = '    [ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_BATTERY_EVENT] = WIRE_PAYLOAD(battery_event),'
    swap(src/'esb_wire.c', anchor, anchor+'''
    [ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_RELAY_EVENT] = WIRE_PAYLOAD(relay_event),''')
    swap(src/'esb_wire.c','        memcpy(&event->data, &in[WIRE_PAYLOAD_OFFSET], size);',
        '''        memcpy(&event->data, &in[WIRE_PAYLOAD_OFFSET], size);
        if (type == ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_RELAY_EVENT) {
            if (event->data.relay_event.header.event_data_size > CONFIG_ZMK_SPLIT_RELAY_EVENT_DATA_LEN ||
                !memchr(event->data.relay_event.event_type, 0, sizeof(event->data.relay_event.event_type)))
                return 0;
        }''')
    swap(src/'peripheral.c','    memcpy(&command, bytes, sizeof(command));','''    memcpy(&command, bytes, sizeof(command));
    if (command.type == ZMK_SPLIT_TRANSPORT_CENTRAL_CMD_TYPE_RELAY_EVENT &&
        (command.data.relay_event.header.event_data_size > CONFIG_ZMK_SPLIT_RELAY_EVENT_DATA_LEN ||
         !memchr(command.data.relay_event.event_type, 0, sizeof(command.data.relay_event.event_type))))
        return;
    if (command.type == ZMK_SPLIT_TRANSPORT_CENTRAL_CMD_TYPE_INVOKE_BEHAVIOR)
        command.data.invoke_behavior.behavior_dev[sizeof(command.data.invoke_behavior.behavior_dev)-1] = 0;''')
    if mode in ('nano','left','host'):
        slots(src, cache)
    if mode == 'host':
        # Keep three wire entries (unused entries zero-filled), one actual receiver pipe.
        swap(src/'hop_internal.h', '#define ESB_BEACON_PEER_COUNT DT_CHILD_NUM_STATUS_OKAY(DT_INST_CHILD(0, peripherals))',
             '#define ESB_BEACON_PEER_COUNT 3')
        swap(app/'include/zmk/split/central.h',
             '#define ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT MAX(BLE_PERIPHERAL_COUNT, WIRED_PERIPHERAL_COUNT)',
             '#define ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT 1')
        for anchor, guard in [
            ('        bool pressed = esb_keepalive_bitmap_get(target, position);', '        if (position >= 61) continue;'),
            ('    uint32_t position = event->data.key_position_event.position;', '    if (event->data.key_position_event.position >= 61) return;')]:
            swap(src/'central.c', anchor, guard + '\n' + anchor)
    if mode == 'nano':
        swap(src/'central.c', '        bool pressed = esb_keepalive_bitmap_get(target, position);',
             '        if (position >= 77 || (source == 2) != (position >= 61)) continue;\n'
             '        bool pressed = esb_keepalive_bitmap_get(target, position);')
        swap(src/'central.c', '    uint32_t position = event->data.key_position_event.position;',
             '    uint32_t position = event->data.key_position_event.position;\n'
             '    if (position >= 77 || (source == 2) != (position >= 61)) return;')
        swap(app/'include/zmk/split/central.h',
             '#define ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT MAX(BLE_PERIPHERAL_COUNT, WIRED_PERIPHERAL_COUNT)',
             '#define ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT 3')
        swap(src/'central.c','    if (esb_link_pipe_is_relay(source)) {','''    if (source == 2 && command.type == ZMK_SPLIT_TRANSPORT_CENTRAL_CMD_TYPE_RELAY_EVENT)
        return 0;
    if (esb_link_pipe_is_relay(source)) {''')
    if mode in ('host', 'nano'):
        with (src/'central.c').open('a') as f:
            f.write('''
#include <zmk_split_esb.h>
void velvet_esb_diagnostics(uint8_t *out);
void velvet_esb_diagnostics(uint8_t *out) {
    struct zmk_split_esb_status info;
    zmk_split_esb_get_status(&info);
    out[0] = 0;
    out[1] = info.channel;
    out[2] = info.epoch;
    out[3] = 0xe2;
    for (uint8_t i = 0; i < ESB_PERIPHERAL_COUNT; i++) {
        if (pipe_connected[i]) out[0] |= (uint8_t)BIT(i);
        out[4+i] = (uint8_t)zmk_split_esb_pipe_rssi_dbm(i);
    }
}
''')
    else:
        with (src/'esb_peripheral.c').open('a') as f:
            f.write('''
bool velvet_esb_connected(void);
bool velvet_esb_connected(void) { return hop_link_acked(); }
''')
    if mode == 'left':
        # The old guard only skipped esb_init inside an already granted radio slot.
        # Hold both the initial session and any early ZMK enable until discovery.
        swap(src/'esb_link.c',
             '    zmk_split_esb_timeslot_init(ownership);\n    zmk_split_esb_timeslot_open_session();\n    hop_start();',
             '    zmk_split_esb_timeslot_init(ownership);')
        swap(src/'esb_link.c', '    if (atomic_get(&link_ready) == 0) {',
             '    extern bool velvet_target_ready(void);\n'
             '    if (!velvet_target_ready() || atomic_get(&link_ready) == 0) {')
        anchor = '    set_error = esb_set_base_address_0(base_address);'
        swap(src/'esb_link.c', anchor,
             '    extern uint8_t velvet_left_identity(void);\n'
             '    static const uint8_t host_base[] = {' + ','.join(map(str, HOST_ADDRESS)) + '};\n'
             '    const uint8_t *target_base = velvet_left_identity() ? host_base : base_address;\n'
             '    set_error = esb_set_base_address_0(target_base);')
        swap(src/'esb_link.c', 'esb_set_base_address_1(base_address)', 'esb_set_base_address_1(target_base)')
