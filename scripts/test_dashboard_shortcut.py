"""Check central overlay wiring and run the production theme shortcut with host fakes."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
shield = root / 'boards/shields/velvet'
for file in (shield / 'velvet_nano_dongle.overlay', root / 'velvet/dual/host.overlay'):
    path = re.search(r'#include "([^"]*velvet-theme.dtsi)"', file.read_text())[1]
    assert (file.parent / path).resolve() == shield / 'velvet-theme.dtsi'
combo = (shield / 'velvet-theme.dtsi').read_text()
positions = [int(n) for n in re.search(r'key-positions = <([^>]+)>', combo)[1].split()]
base = (root / 'config/velvet.keymap').read_text().split('BASE {')[1].split('#ifndef')[0]
keys = [' '.join(b.split()) for b in base.split('&')[1:]]
assert [keys[n] for n in positions] == ['kp LSHFT', 'kp RIGHT_SHIFT']
assert 'bindings = <&theme_next>' in combo and 'timeout-ms = <80>' in combo
assert 'require-prior-idle-ms = <120>' in combo
bridge = (root / 'src/display/dashboard_bridge.c').read_text()
callbacks = bridge[bridge.index('static atomic_t theme_steps;'):bridge.index('static const struct behavior_driver_api theme_api')]
with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / 'shortcut.c'
    source.write_text(r'''
#include <assert.h>
#include <string.h>
#include "dashboard_data.h"
#define ARG_UNUSED(x) ((void)(x))
#define ZMK_BEHAVIOR_OPAQUE 0
#define ZMK_CUSTOM_SETTING_WRITE_MODE_PERSIST 2
#define K_NO_WAIT 0
struct zmk_behavior_binding { int unused; };
struct zmk_behavior_binding_event { int unused; };
static struct zmk_custom_setting { int unused; } setting;
static struct k_work { int unused; } publish_work;
static bool ready;
static bool web_ready(void){return ready;}
static int32_t value;
static int queued, published, writes, read_err, write_err;
typedef unsigned atomic_t;
static unsigned atomic_set(atomic_t *p, unsigned v){ unsigned old=*p; *p=v; return old; }
#define atomic_inc(p) (++*(p))
#define K_WORK_DEFINE(name, cb) struct k_work name
static uint32_t now;
static int openings;
uint32_t k_uptime_get_32(void){return now;}
static uint32_t held;
void velvet_phone_open(uint32_t ms){held=ms;openings++;}
#define k_work_submit(w) do { assert((w)==&advance_theme_work); queued=1; } while(0)
static void k_work_reschedule(struct k_work *w, int t){ assert(w==&publish_work && !t); published++; }
static const struct zmk_custom_setting *zmk_custom_setting_find(const char *id, const char *key){
    assert(!strcmp(id,"velvet_display") && !strcmp(key,"theme_set")); return &setting;
}
static int zmk_custom_setting_get_int32(const struct zmk_custom_setting *s, int32_t *v){
    assert(s==&setting); *v=value; return read_err;
}
static int zmk_custom_setting_set_int32(const struct zmk_custom_setting *s, int32_t v, int mode){
    assert(s==&setting && mode==ZMK_CUSTOM_SETTING_WRITE_MODE_PERSIST);
    if(write_err) return write_err;
    writes++; value=v; return 0;
}
''' + callbacks + r'''
static void run(void){assert(queued); queued=0; advance_theme(NULL);}
int main(void){
    struct zmk_behavior_binding_event e={0};
    for(int i=1;i<=7;i++){
        assert(theme_pressed(NULL,e)==0); assert(writes==i-1 && !queued); theme_released(NULL,e); run();
        assert(value==i%7 && writes==i && published==i);
        assert(!queued && !openings);
    }
    value=5; /* DYA changed the current theme. */
    for(int i=0;i<3;i++){theme_pressed(NULL,e); theme_released(NULL,e);}
    run(); assert(value==1 && published==8 && writes==8);
    read_err=-1; theme_pressed(NULL,e); theme_released(NULL,e); run(); read_err=0;
    write_err=-1; theme_pressed(NULL,e); theme_released(NULL,e); run(); write_err=0;
    assert(value==1 && published==8 && writes==8);
    theme_pressed(NULL,e); theme_released(NULL,e); run(); assert(value==2 && published==9 && writes==9);
    ready=true;value=6;theme_pressed(NULL,e);theme_released(NULL,e);run();assert(value==7);
    theme_pressed(NULL,e);theme_released(NULL,e);run();assert(value==0);
    now=UINT32_MAX-50; theme_pressed(NULL,e);now+=2000;theme_released(NULL,e);
    assert(openings==1 && held==2000 && !queued && value==0);
    theme_pressed(NULL,e);now+=4000;theme_released(NULL,e);assert(held==4000);
    theme_pressed(NULL,e);now+=10000;theme_released(NULL,e);assert(held==10000);
}
''')
    binary = Path(tmp) / 'shortcut'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-I'+str(root / 'src/display/common'),
                    str(source),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print('Theme shortcut passed: Shift positions, both centrals, wrap, queued taps, DYA edits, errors')
