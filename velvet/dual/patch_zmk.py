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
    # Unplugging after hours on USB must start a new timeout. Otherwise a hub
    # restart sends the keyboard into deep sleep at once.
    replace(app / "src/activity.c", """    if (activity_settings.sleep_ms > 0 && inactive_time > activity_settings.sleep_ms &&
        !is_usb_power_present()) {""", """#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT) || IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT)
    static int32_t velvet_usb_seen;
    if (is_usb_power_present()) velvet_usb_seen = current;
    int32_t velvet_unplugged_ms = current - velvet_usb_seen;
#else
    int32_t velvet_unplugged_ms = INT32_MAX;
#endif /* VELVET_USB_GRACE */
    if (activity_settings.sleep_ms > 0 && inactive_time > activity_settings.sleep_ms &&
        velvet_unplugged_ms > activity_settings.sleep_ms && !is_usb_power_present()) {""", "VELVET_USB_GRACE")
    replace(app / "src/activity.c", "        sys_poweroff();", """
#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT) || IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT)
        extern void velvet_arm_matrix_wake(void);
        (void)irq_lock();
        velvet_arm_matrix_wake();
#endif /* VELVET_WAKE_ARM */
        sys_poweroff();""", "VELVET_WAKE_ARM")
    replace(app / "src/activity.c", "            zmk_pm_resume_devices();", """            zmk_pm_resume_devices();
            /* VELVET_WAKE_ABORT: a failed suspend already notified ESB of sleep. */
            (void)note_activity();""", "VELVET_WAKE_ABORT")
    anchor = "        bool pressed = (ev.state == ZMK_KSCAN_EVENT_STATE_PRESSED);"
    replace(app / "src/physical_layouts.c", anchor, anchor + """
#if IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT)
        extern bool velvet_dual_matrix_event(uint32_t row, uint32_t col, bool pressed);
        if (velvet_dual_matrix_event(ev.row, ev.column, pressed)) continue;
#endif
""", "velvet_dual_matrix_event")


if __name__ == "__main__":
    patch(sys.argv[1])
