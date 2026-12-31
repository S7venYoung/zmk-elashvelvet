"""Run the actual ZMK sampler, Velvet battery history and wire metadata on the host."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]


def test_sampling(battery):
    usage = (ROOT / "src/display/usage.c").read_text()
    sample = usage[usage.index("static uint8_t level="):usage.index("static void checkpoint(")]
    wire = usage[usage.index("bool velvet_usage_piece("):]
    update = battery[battery.index("static int zmk_battery_update("):
                     battery.index("static void zmk_battery_work(")]
    source = r'''
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include "src/display/common/usage.h"
#define IS_ENABLED(x) x
#define CONFIG_ZMK_BATTERY_REPORTING_FETCH_MODE_STATE_OF_CHARGE 1
#define CONFIG_BT_BAS 1
#define SENSOR_CHAN_GAUGE_STATE_OF_CHARGE 1
#define LOG_DBG(...) ((void)0)
#define LOG_ERR(...) ((void)0)
#define LOG_WRN(...) ((void)0)
#define VELVET_BUILD_ID "12345678"
#define K_SECONDS(n) (n)
#define k_work_reschedule(a,b) ((void)0)
#define k_spin_lock(a) 0
#define k_spin_unlock(a,b) ((void)(b))
typedef int k_spinlock_key_t;
static struct {uint32_t USBREGSTATUS;} power;
static struct {uint32_t DEVICEID[2];} ficr={{1234,0}};
#define NRF_POWER (&power)
#define POWER_USBREGSTATUS_VBUSDETECT_Msk 1
#define NRF_FICR (&ficr)
static struct us_log logbook;
static bool undated,clock_set;
static uint32_t changes,synced_at,sec_of_day,now;
static uint16_t anchor;
static uint32_t uptime(void){return now;}
static inline void sys_put_le32(uint32_t n,void *p){memcpy(p,&n,4);}
static inline void sys_put_le16(uint16_t n,void *p){memcpy(p,&n,2);}
static inline uint32_t sys_get_le32(const void *p){uint32_t n;memcpy(&n,p,4);return n;}
static inline uint16_t sys_get_le16(const void *p){uint16_t n;memcpy(&n,p,2);return n;}
struct device {int unused;};
struct sensor_value {int32_t val1,val2;};
struct zmk_battery_state_changed {uint8_t state_of_charge;};
static int fetch_error,read_error,reading,events;
static uint8_t last_state_of_charge,bas;
static int sensor_sample_fetch_chan(const struct device *dev,int channel){
    (void)dev;assert(channel==SENSOR_CHAN_GAUGE_STATE_OF_CHARGE);return fetch_error;
}
static int sensor_channel_get(const struct device *dev,int channel,struct sensor_value *v){
    (void)dev;assert(channel==SENSOR_CHAN_GAUGE_STATE_OF_CHARGE);v->val1=reading;return read_error;
}
static int raise_zmk_battery_state_changed(struct zmk_battery_state_changed e){
    assert(e.state_of_charge==reading);events++;return 0;
}
static uint8_t bt_bas_get_battery_level(void){return bas;}
static int bt_bas_set_battery_level(uint8_t b){bas=b;return 0;}
''' + sample + wire + update + r'''
static void sample_at(uint32_t time,int value){
    now=time;reading=value;assert(zmk_battery_update(NULL)==0);
}
static void snapshot(uint8_t out[12]){
    uint8_t p[US_REQ]={0};static uint32_t cookie;
    p[9]=US_META;sys_put_le32(++cookie,p+11);
    sys_put_le16(21000,p+15);sys_put_le32(45000,p+17);
    assert(velvet_usage_piece(p,out));
    assert(sys_get_le32(out+4)==now);
}
static void reset(void){
    level=255;start_level=0;start_time=last_sample=0;
    powered=tracking=false;power.USBREGSTATUS=0;
    last_state_of_charge=bas=0;fetch_error=read_error=events=0;now=0;
}
int main(void){
    uint8_t out[12];reset();
    sample_at(0,85);
    for(unsigned minute=1;minute<=78;minute++)sample_at(minute*60,85);
    assert(events==1); /* The upstream event still fires only on a change. */
    snapshot(out);
#if IS_ENABLED(CONFIG_VELVET_DASHBOARD_DISPLAY) && \
    (IS_ENABLED(CONFIG_VELVET_DUAL_LEFT) || IS_ENABLED(CONFIG_VELVET_DUAL_RIGHT))
    assert(out[1]==85);assert((out[0]&7)==5);assert(sys_get_le32(out+8)==4680);
    sample_at(79*60,84);snapshot(out);
    assert(out[2]==1&&sys_get_le32(out+8)==4740);
    for(unsigned minute=80;minute<=125;minute++)sample_at(minute*60,80);
    snapshot(out);assert(out[2]==5&&sys_get_le32(out+8)==7500);

    /* A successful 0% initial read must be represented even without an event. */
    reset();sample_at(1,0);snapshot(out);
    assert(events==0&&out[1]==0&&(out[0]&7)==5);

    /* Failed or out-of-range sensor readings must never refresh the sample. */
    reset();sample_at(1,85);fetch_error=-EIO;now=902;
    assert(zmk_battery_update(NULL)==-EIO);snapshot(out);
    assert(out[1]==255&&!(out[0]&4)&&last_sample==1);
    fetch_error=0;read_error=-EIO;
    assert(zmk_battery_update(NULL)==-EIO&&last_sample==1);
    read_error=0;sample_at(903,101);snapshot(out);
    assert(out[1]==255&&last_sample==1);
    sample_at(904,85);snapshot(out);
    assert(out[1]==85&&(out[0]&4)&&sys_get_le32(out+8)==0);

    /* USB changes start a new battery session even if the percentage is stable. */
    reset();sample_at(1,85);power.USBREGSTATUS=1;sample_at(60,85);snapshot(out);
    assert((out[0]&7)==3&&out[1]==85&&sys_get_le32(out+8)==0);
    power.USBREGSTATUS=0;now=70;snapshot(out);assert(!(out[0]&4));
    sample_at(120,85);sample_at(180,85);snapshot(out);
    assert((out[0]&7)==5&&sys_get_le32(out+8)==60&&events==1);
    puts("Battery sampling: stable 85% for 78 min, 0%, failed reads, freshness, USB OK");
#else
    assert(out[1]==255&&last_sample==0&&!tracking);
    puts("Battery sampling: unrelated builds remain unchanged");
#endif
}
'''
    with tempfile.TemporaryDirectory() as directory:
        binary = str(Path(directory) / "battery")
        for left, right, display in ((1, 0, 1), (0, 1, 1), (0, 0, 1), (1, 0, 0)):
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT), f"-DCONFIG_VELVET_DUAL_LEFT={left}",
                            f"-DCONFIG_VELVET_DUAL_RIGHT={right}",
                            f"-DCONFIG_VELVET_DASHBOARD_DISPLAY={display}",
                            "-x", "c", "-", "-o", binary],
                           input=source, text=True, check=True)
            subprocess.run([binary], check=True)
