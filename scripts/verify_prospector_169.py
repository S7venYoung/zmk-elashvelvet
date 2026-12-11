"""Check generated hardware and roles, not just source configuration."""
from pathlib import Path
import re
import sys
p = Path(sys.argv[1])
config = (p / '.config').read_text()
for key in ('ZMK_SPLIT_ROLE_CENTRAL', 'ZMK_USB', 'ZMK_STUDIO', 'ZMK_DISPLAY'):
    assert f'CONFIG_{key}=y\n' in config, key
for key in ('PROSPECTOR_TOUCH_ENABLED', 'INPUT_CST816S', 'INPUT_CST816S_EV_DEVICE'):
    assert f'CONFIG_{key}=y\n' not in config, key
text = (p / 'zephyr.dts').read_text()
node = re.search(r'st7789v@0\s*\{([^{}]*)\}', text, re.S)
assert node, 'ST7789 panel missing'
for key, value in [('width',240), ('height',280), ('x-offset',0), ('y-offset',20), ('mipi-max-frequency',20000000)]:
    match = re.search(r'\b' + key + r'\s*=\s*<\s*(0x[0-9a-fA-F]+|[0-9]+)\s*>', node[1])
    assert match and int(match[1], 0) == value, key
for name in ('cst816s@15', 'apds9960@39'):
    match = re.search(re.escape(name) + r'\s*\{([^{}]*)\}', text, re.S)
    assert (match is None and name == "apds9960@39") or (match and 'status = "disabled"' in match[1]), name
# zephyr.dts may retain the XIAO connector specifier or show mapped GPIO pins.
for key, connector_pin, gpio_pin, active_low in [('dc-gpios',14,14,False), ('reset-gpios',3,3,True), ('cs-gpios',17,17,True)]:
    match = re.search(re.escape(key) + r'\s*=\s*<\s*&([a-zA-Z0-9_]+)\s+(0x[0-9a-fA-F]+|[0-9]+)\s+(0x[0-9a-fA-F]+|[0-9]+)\s*>', text)
    assert match, key
    controller, pin, flags = match[1], int(match[2],0), int(match[3],0)
    assert (controller == 'xiao_d' and pin == connector_pin) or (controller == 'gpio0' and pin == gpio_pin), key
    assert bool(flags & 1) == active_low, key
assert 'CONFIG_BOARD_EYELASH_NANO=y' in config, 'eyelash_nano board required'
bus = re.search(r'i2c0: i2c@[^\s{]+\s*\{([^{}]*)', text, re.S)
assert bus and 'status = "disabled"' in bus[1], 'i2c0 must be disabled'
pwm = re.search(r'pwm1_default:\s*[^\s{]+\s*\{[^{}]*group1\s*\{([^{}]*)', text, re.S)
assert pwm and 'nordic,invert' in pwm[1], 'backlight PWM must be inverted'
for function, pin in [(4,19), (5,7), (22,23)]:
    value = (function << 24) | pin
    assert re.search(r'0x0*' + format(value, 'x') + r'\b', text), (function, pin)
print('eyelash_nano receiver geometry, user GPIO mapping, inverted backlight and disabled I2C: PASS')
