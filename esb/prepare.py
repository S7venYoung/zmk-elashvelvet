"""Run inside a disposable Actions checkout, only for the four radio targets."""
from pathlib import Path
import shutil
import sys

HERE = Path(__file__).resolve().parent
PROJECTS = """    - name: zmk-feature-split-esb
      url: https://github.com/badjeff/zmk-feature-split-esb
      revision: 63800890d4e739fc6462fdc18ae1352ff0db20d6
    - name: sdk-nrf
      url: https://github.com/badjeff/sdk-nrf
      revision: 79530ea5fcd3ead0df25638e9df979c3d71a5c63
      path: nrf
    - name: nrfxlib
      url: https://github.com/nrfconnect/sdk-nrfxlib
      revision: dfadf17305d8f000eda9aa74a5b9ff1c5647a23e
      path: nrfxlib
    - name: oberon-psa-crypto
      url: https://github.com/nrfconnect/sdk-oberon-psa-crypto
      revision: ncs-v3.1.1
      path: modules/crypto/oberon-psa-crypto
    - name: mbedtls
      url: https://github.com/nrfconnect/sdk-mbedtls
      revision: ncs-v3.1.1
      path: modules/crypto/mbedtls
"""
IDS = {'left': 0, 'dongle': 1, 'pad': 2, 'nano': 0}

def replace(path, old, new):
    source = path.read_text()
    if source.count(old) != 1:
        raise ValueError(f"Unexpected source in {path}: {old}")
    path.write_text(source.replace(old, new))

def manifest(mode):
    path = Path('pad/config/west.yml' if mode == 'pad' else 'config/west-dependency.yml')
    replace(path, '  projects:\n', '  projects:\n' + PROJECTS)

def install(mode):
    root = Path('pad' if mode == 'pad' else 'dependencies')
    app = root / 'zmk/app'
    radio = root / 'zmk-feature-split-esb/src/split/esb'
    shutil.copyfile(HERE / 'wire.h', radio / 'wire.h')
    shutil.copyfile(HERE / 'transport.c', radio / 'velvet_transport.c')
    cmake = radio / 'CMakeLists.txt'
    replace(cmake, '''zephyr_library_sources( common.c )
zephyr_library_sources_ifdef(CONFIG_ZMK_SPLIT_ROLE_CENTRAL  central.c)
zephyr_library_sources_ifndef(CONFIG_ZMK_SPLIT_ROLE_CENTRAL peripheral.c)''',
            'zephyr_library_sources(velvet_transport.c)')
    if mode == 'nano':
        replace(radio / 'app_esb.c', '        esb_start_rx();', '''        extern void velvet_refill_ack(void);
        velvet_refill_ack();
        esb_start_rx();''')
    if mode == 'left':
        replace(app / 'src/split/bluetooth/peripheral.c', '    identity = velvet_left_identity();',
                '''    identity = velvet_left_identity();
    if (identity == BT_ID_DEFAULT) return 0; /* No BLE split advertisement for Nano. */''')
        anchor = '    if (!active_transport || !active_transport->api || !active_transport->api->report_event) {'
        replace(app / 'src/split/peripheral.c', anchor, '''    extern uint8_t velvet_left_identity(void);
    extern int velvet_esb_report(const struct zmk_split_transport_peripheral_event *);
    if (!velvet_left_identity()) return velvet_esb_report(event);
''' + anchor)
    overlay = (HERE / 'radio.overlay').read_text()
    conf = (HERE / 'radio.conf').read_text()
    conf += f'\nCONFIG_ZMK_SPLIT_ESB_PERIPHERAL_ID={IDS[mode]}\n'
    if mode in ('nano', 'left'):
        conf += (HERE / 'coexist.conf').read_text()
        overlay += '\n&bt_hci_controller { compatible = "nordic,bt-hci-sdc"; status = "okay"; };\n'
    else:
        conf += 'CONFIG_ZMK_BLE=n\nCONFIG_ZMK_SPLIT_ESB_USE_TIMESLOT=n\n'
    conf += 'CONFIG_ZMK_SPLIT_BLE=' + ('y' if mode == 'left' else 'n') + '\n'
    if mode == 'nano':
        conf += 'CONFIG_BT_MAX_CONN=1\nCONFIG_BT_MAX_PAIRED=5\n'
    if mode == 'pad':
        cfg = Path('pad/dual/dongle.conf')
        dts = Path('pad/dual/dongle.overlay')
    elif mode == 'nano':
        cfg = Path('esb/nano.conf')
        dts = Path('esb/nano.overlay')
        replace(Path('build.yaml'), '-DCONFIG_ZMK_SPLIT_RELAY_EVENT_DATA_LEN=256',
                f'-DEXTRA_CONF_FILE={cfg.resolve()} -DEXTRA_DTC_OVERLAY_FILE={dts.resolve()} '
                '-DCONFIG_ZMK_SPLIT_RELAY_EVENT_DATA_LEN=256')
    else:
        cfg = Path(f'velvet/dual/{mode}.conf')
        dts = Path(f'velvet/dual/{mode}.overlay')
        if mode == 'left':
            path = Path('velvet/dual/build-selected.yaml')
            replace(path, '-DEXTRA_CONF_FILE=', f'-DEXTRA_DTC_OVERLAY_FILE={dts.resolve()} -DEXTRA_CONF_FILE=')
    with cfg.open('a') as out:
        out.write('\n' + conf)
    with dts.open('a') as out:
        out.write('\n' + overlay)

def verify(mode, path):
    cfg = Path(path).read_text().splitlines()
    expected = ['CONFIG_ZMK_SPLIT_ESB=y', 'CONFIG_ZMK_SPLIT_ESB_PERIPHERAL_COUNT=3',
                f'CONFIG_ZMK_SPLIT_ESB_PERIPHERAL_ID={IDS[mode]}']
    if mode in ('left','nano'):
        expected += ['CONFIG_BT_LL_SOFTDEVICE=y', 'CONFIG_ZMK_SPLIT_ESB_USE_TIMESLOT=y']
    if mode == 'nano':
        expected += ['CONFIG_ZMK_SPLIT_ROLE_CENTRAL=y', 'CONFIG_BT_MAX_PAIRED=5']
    if ('CONFIG_ZMK_SPLIT_BLE=y' in cfg) != (mode == 'left'):
        raise ValueError('Unexpected BLE split role')
    for setting in expected:
        if setting not in cfg:
            raise ValueError(setting)
    print('ESB radio role verified:', mode)

if __name__ == '__main__':
    op, mode, *args = sys.argv[1:]
    if mode not in IDS:
        raise ValueError(mode)
    {'manifest': manifest, 'install': install, 'verify': verify}[op](mode, *args)
