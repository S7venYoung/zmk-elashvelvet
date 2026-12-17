"""Velvet-only hooks, separate from the proven Pad source patches."""
from pathlib import Path
import sys


def replace(path, old, new, marker):
    source = path.read_text()
    if marker in source:
        return
    if source.count(old) != 1:
        raise ValueError(f"Expected one Velvet hook anchor: {path}: {old!r}")
    path.write_text(source.replace(old, new, 1))


def patch(app):
    app = Path(app)
    replace(app / "src/main.c", "    settings_load();\n#endif", """    settings_load();
#endif
#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT) || (IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT) && CONFIG_VELVET_DUAL_SLOT == 1)
    extern void velvet_link_start(void);
    velvet_link_start();
#endif /* VELVET_LINK_START */""", "VELVET_LINK_START")
    anchor = "        bool pressed = (ev.state == ZMK_KSCAN_EVENT_STATE_PRESSED);"
    replace(app / "src/physical_layouts.c", anchor, anchor + """
#if IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT)
        extern bool velvet_dual_matrix_event(uint32_t row, uint32_t col, bool pressed);
        if (velvet_dual_matrix_event(ev.row, ev.column, pressed)) continue;
#endif
""", "velvet_dual_matrix_event")


if __name__ == "__main__":
    patch(sys.argv[1])
