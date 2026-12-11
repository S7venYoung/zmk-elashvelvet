"""Keep the pinned WALL-E theme usable without its optional touch backend."""
from pathlib import Path
import sys

def patch(file):
    p = Path(file)
    s = p.read_text()
    for old in ('#include <prospector_touch.h>', '    prospector_touch_attach(s);'):
        new = '#if IS_ENABLED(CONFIG_PROSPECTOR_TOUCH_ENABLED)\n' + old + '\n#endif'
        if new in s:
            continue
        if s.count(old) != 1:
            raise RuntimeError('Pinned WALL-E touch call layout changed: ' + old)
        s = s.replace(old, new)
    p.write_text(s)

def portrait(theme_file, rotation_file):
    theme = Path(theme_file)
    source = theme.read_text()
    marker = 'lv_obj_t *zmk_display_status_screen(void) {'
    if source.count(marker) != 1:
        raise RuntimeError('Pinned WALL-E screen entry point changed')
    layout = Path(__file__).with_name('walle_portrait.c.inc').read_text()
    source = source[:source.index(marker)] + layout
    source = source.replace('box(s, x, 155, 122, 48, PAPER, 12)',
                            'box(s, 32, 164 + source * 54, 176, 48, PAPER, 12)')
    theme.write_text(source)
    rotation = Path(rotation_file)
    source = rotation.read_text()
    source = source.replace('DISPLAY_ORIENTATION_ROTATED_270', 'DISPLAY_ORIENTATION_NORMAL')
    source = source.replace('DISPLAY_ORIENTATION_ROTATED_90', 'DISPLAY_ORIENTATION_ROTATED_180')
    rotation.write_text(source)
    adapter = rotation.parent.parent / 'prospector_adapter.overlay'
    adapter.write_text(adapter.read_text().replace('&xiao_d', '&gpio0'))

if __name__ == '__main__':
    patch(sys.argv[1])
    if len(sys.argv) > 2:
        portrait(sys.argv[1], sys.argv[2])
