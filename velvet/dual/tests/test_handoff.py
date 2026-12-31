"""Run both handoff callbacks with a simulated clock and lossy split relay."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
right = (root / 'src/mode_switch.c').read_text()
left = (root / 'src/left_ble_link.c').read_text()
callbacks = left[left.index('static void return_to_nano('):left.index('ZMK_LISTENER(')]
start = right.index('static unsigned nano_attempts;')
callbacks += right[start:right.index('#endif', start)]
callbacks += right[right.index('static void perform_action('):right.index('K_WORK_DELAYABLE_DEFINE(action_work,')]
prelude = r'''
#include <assert.h>
#include <errno.h>
#include "handoff.h"
#define CONFIG_VELVET_DUAL_SLOT 1
#define ARG_UNUSED(x) (void)(x)
#define K_MSEC(x) (x)
#define LOG_ERR(...) ((void)0)
#define LOG_WRN(...) ((void)0)
#define ZMK_EV_EVENT_BUBBLE 0
#define ZMK_EV_EVENT_HANDLED 1
#define atomic_get(p) (*(p))
#define atomic_set(p,v) (*(p)=(v))
#define as_zmk_relay_event_received(p) (p)
struct zmk_relay_event_received {
    unsigned source; const char *event_name; const uint8_t *event_data; size_t event_data_size;
};
typedef struct zmk_relay_event_received zmk_event_t;
struct zmk_split_relay_event_payload {
    struct { unsigned event_type_size, event_data_size; } header;
    char event_type[33]; uint8_t event_data[256];
};
struct k_work { void (*run)(struct k_work *); unsigned due; };
#define K_WORK_DELAYABLE_DEFINE(name,fn) struct k_work name = {fn, 0}
static unsigned now, sends, drop, reboot, left_reboot, exports, stores;
static int connected, last_err, last_error, action, valid, store_error;
static bool hold_next;
static int k_work_reschedule(struct k_work *w, unsigned delay) { w->due = now + delay; return 1; }
static void k_work_schedule(struct k_work *w, unsigned delay) { if (!w->due) k_work_reschedule(w, delay); }
static void run(struct k_work *w) { assert(w->due); now = w->due; w->due = 0; w->run(w); }
void velvet_save_usage(bool force){(void)force;}
#define sys_reboot(x) (reboot = now)
#define zmk_endpoint_clear_reports() ((void)0)
#define bootmode_set(x) 0
#define image_ready(x) valid
static void ks_before_mode_switch(void) { exports++; }
static int store_mode(unsigned mode, bool hold) { assert(!mode && !hold && exports); stores++; return store_error; }
static int velvet_left_reboot_to(unsigned mode) { assert(!mode); left_reboot = now; return 0; }
static int on_nano_request(const zmk_event_t *eh);
static int zmk_split_central_send_relay_event(struct zmk_split_relay_event_payload *p) {
    assert(stores == 1 && !store_error && p->header.event_type_size == strlen(p->event_type));
    if (++sends <= drop) return -ENODEV;
    zmk_event_t ev = {0, p->event_type, p->event_data, p->header.event_data_size};
    assert(on_nano_request(&ev) == ZMK_EV_EVENT_HANDLED);
    return 0;
}
'''
tests = r'''
int main(void) {
    now = 100;
    action = 2; perform_action(NULL); assert(reboot == now && !sends && !stores);
    action = 1; reboot = 0; perform_action(NULL); assert(last_error == -ENOEXEC && !sends && !reboot);
    valid = 1; store_error = -EIO; perform_action(NULL); assert(last_error == -EIO && !sends && !reboot);
    store_error = 0;
    for (drop = 0; drop <= 3; drop++) {
        now = 100; connected = 1;
        exports = stores = sends = reboot = nano_attempts = left_reboot = 0;
        perform_action(NULL); perform_action(NULL);
        assert(exports == 1 && stores == 1 && !reboot);
        while (notify_work.due && sends <= 3) run(&notify_work);
        assert(sends == 3 && reboot == 640 && !notify_work.due);
        connected = 0;
        if (drop < 3) {
            assert(nano_work.due > reboot);
            run(&nano_work); assert(left_reboot == 950 + drop * 180);
        } else assert(!nano_work.due && !left_reboot);
    }
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'handoff'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I', str(root),
                    '-x', 'c', '-', '-o', str(exe)], input=prelude + callbacks + tests,
                   text=True, check=True)
    subprocess.run([exe], check=True, timeout=5)
print('Velvet handoff: bootloader, invalid slot, journal failure, duplicate requests and packet loss passed')
