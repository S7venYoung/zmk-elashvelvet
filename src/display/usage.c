/* SPDX-License-Identifier: MIT
 * Physical halves only. Both boot slots share these two pages. No scan order,
 * HID reports, keycodes or individual event timestamps are persisted. */
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/byteorder.h>
#include <hal/nrf_power.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include "web_transfer.h"
#include "common/usage.h"
#include "../../velvet/dual/left_layout.h"
#if IS_ENABLED(CONFIG_VELVET_DUAL_LEFT)
#define HAND 0
#define END_A VELVET_LEFT_SLOT_B_START
#else
#define HAND 1
#define END_A VELVET_SLOT_B_START
#endif
#define BASE (END_A-4*VELVET_PAGE_SIZE)
BUILD_ASSERT(CONFIG_FLASH_LOAD_OFFSET==END_A || CONFIG_FLASH_LOAD_OFFSET+CONFIG_FLASH_LOAD_SIZE<=BASE);
static struct us_log logbook, staging;
static struct k_spinlock gate;
static K_MUTEX_DEFINE(save_gate);
static uint32_t held,changes,saved;
static int latest=-1;
static bool undated,clock_set;
static uint32_t synced_at,sec_of_day;
static uint16_t anchor;
static uint32_t uptime(void){return (uint32_t)(k_uptime_get()/1000);}
static const struct us_log *slot(unsigned i){return (const void *)(uintptr_t)(BASE+US_SLOT*i);}
static int load_usage(void){
    for(int i=0;i<4;i++){
        const struct us_log *p=slot(i);
        if(us_valid(p)&&(latest<0||(int32_t)(p->serial-logbook.serial)>0)){
            memcpy(&logbook,p,sizeof(logbook));latest=i;
        }
    }
    for(unsigned i=0;i<US_KEYS;i++)undated|=logbook.pending[i]!=0;
    return 0;
}
SYS_INIT(load_usage,APPLICATION,69);
void velvet_count_key(unsigned pos,bool down){
    int n=us_key(pos,HAND);
    if(n<0)return;
    uint32_t bit=1u<<n,now=uptime();
    k_spinlock_key_t key=k_spin_lock(&gate);
    if(down&&!(held&bit)){
        uint32_t *values=logbook.pending;
        if(clock_set){
            uint16_t day=anchor+(sec_of_day+(now-synced_at))/86400u;
            values=us_bucket(&logbook,day)->count;
        }
        values[n]=us_add(values[n],1);changes++;
    }
    if(down)held|=bit;else held&=~bit;
    k_spin_unlock(&gate,key);
}
static bool idle(void){return velvet_web_idle(3000)&&!velvet_web_transfer_active();}
void velvet_save_usage(bool force){
    if(k_is_in_isr()||k_mutex_lock(&save_gate,force?K_MSEC(250):K_NO_WAIT))return;
    k_spinlock_key_t key=k_spin_lock(&gate);
    uint32_t serial=changes;
    if(saved!=serial)memcpy(&staging,&logbook,sizeof(staging));
    k_spin_unlock(&gate,key);
    if(saved==serial||(!force&&!idle()))goto done;
    const struct velvet_image_table *table=(const void *)VELVET_SELECTOR_META;
    if(table->magic!=VELVET_META_MAGIC||table->version!=1||table->count!=2||
       table->image[0].base!=VELVET_SLOT_A_START||table->image[0].length>BASE-VELVET_SLOT_A_START||
       table->image[1].base!=END_A)goto done;
    const struct device *flash=FIXED_PARTITION_DEVICE(velvet_dual_mode);
    if(!device_is_ready(flash))goto done;
    staging.magic=US_MAGIC; staging.serial=latest<0?1:slot(latest)->serial+1;
    staging.crc=velvet_crc32((uint8_t *)&staging,offsetof(struct us_log,crc));
    int next=(latest+1)%4;
    /* A torn second slot cannot be reused. Move to the other page. */
    if(next%2){
        const uint32_t *p=(const uint32_t *)slot(next);
        for(unsigned j=0;j<US_SLOT/4;j++)if(p[j]!=UINT32_MAX){next=(next+1)%4;break;}
    }
    off_t at=BASE+US_SLOT*next;
    if(!(next%2)&&flash_erase(flash,at,VELVET_PAGE_SIZE))goto done;
    for(unsigned off=4;off<sizeof(staging);off+=64){
        if(!force&&!idle())goto done;
        if(flash_write(flash,at+off,(uint8_t *)&staging+off,MIN(64,sizeof(staging)-off)))goto done;
        if(!force)k_yield();
    }
    if(!flash_write(flash,at,&staging.magic,4)&&us_valid(slot(next))){
        latest=next;saved=serial;
    }
done:
    k_mutex_unlock(&save_gate);
}
static uint8_t level=255,start_level;
static uint32_t start_time,last_sample;
static bool powered,tracking;
static bool usb(void){return (NRF_POWER->USBREGSTATUS&POWER_USBREGSTATUS_VBUSDETECT_Msk)!=0;}
static int battery_sample(const zmk_event_t *eh){
    const struct zmk_battery_state_changed *e=as_zmk_battery_state_changed(eh);
    if(e&&e->state_of_charge<=100){
        uint32_t now=uptime();
        k_spinlock_key_t key=k_spin_lock(&gate);
        bool vbus=usb();
        if(!tracking||vbus||now-last_sample>900||e->state_of_charge>level){
            start_level=e->state_of_charge;start_time=now;
        }
        powered=vbus;tracking=!vbus;level=e->state_of_charge;last_sample=now;
        k_spin_unlock(&gate,key);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(velvet_battery_history,battery_sample);
ZMK_SUBSCRIPTION(velvet_battery_history,zmk_battery_state_changed);
static void checkpoint(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(checkpoint_work,checkpoint);
static void checkpoint(struct k_work *work){
    ARG_UNUSED(work);
    if(idle())velvet_save_usage(false);
    k_work_reschedule(&checkpoint_work,K_SECONDS(900));
}
static int schedule_usage(void){k_work_schedule(&checkpoint_work,K_MINUTES(15));return 0;}
SYS_INIT(schedule_usage,APPLICATION,92);

/* Called only by the serialized panel worker. Freeze each row before chunking. */
bool velvet_usage_piece(const uint8_t *p,uint8_t *out){
    static uint8_t row[US_BODY*US_PIECES],meta[36];
    static uint32_t session;
    static uint8_t cached=US_META;
    uint32_t now=uptime(),cookie=sys_get_le32(p+11),sec=sys_get_le32(p+17);
    uint16_t day=sys_get_le16(p+15);
    unsigned offset=p[9],part=p[10];
    if(!cookie||!us_clock_ok(day,sec))return false;
    if(offset==US_META&&part==0){
        k_spinlock_key_t key=k_spin_lock(&gate);
        session=cookie;cached=US_META;
        if(us_merge(&logbook,day,undated||now>sec))changes++;
        undated=false;
        anchor=day;synced_at=now;sec_of_day=sec;clock_set=true;
        uint16_t mask,est;us_mask(&logbook,day,&mask,&est);
        memset(meta,0,sizeof(meta));
        bool vbus=usb(),fresh=now-last_sample<=900&&level<=100;
        if(vbus!=powered)tracking=false;
        bool valid=tracking&&fresh&&!vbus;
        meta[0]=1|(vbus?2:0)|(valid?4:0);
        meta[1]=fresh?level:255;
        meta[2]=valid&&start_level>level?start_level-level:0;
        sys_put_le32(now,meta+4);sys_put_le32(valid?now-start_time:0,meta+8);
        memcpy(meta+12,VELVET_BUILD_ID,8);
        sys_put_le32(NRF_FICR->DEVICEID[0],meta+20);
        sys_put_le16(mask,meta+24);sys_put_le16(est,meta+26);
        k_spin_unlock(&gate,key);
        k_work_reschedule(&checkpoint_work,K_SECONDS(8));
    }
    if(session!=cookie||anchor!=day)return false;
    if(offset==US_META){
        if(part>=3)return false;
        memcpy(out,meta+part*US_BODY,US_BODY);return true;
    }
    if(offset>=US_DAYS||part>=US_PIECES)return false;
    if(!part){
        uint16_t d=day-offset;
        k_spinlock_key_t key=k_spin_lock(&gate);
        struct us_day *b=&logbook.days[d%US_DAYS];
        if(b->day!=d){k_spin_unlock(&gate,key);return false;}
        memcpy(row,b->count,sizeof(b->count));cached=offset;
        k_spin_unlock(&gate,key);
    }
    if(offset!=cached)return false;
    memcpy(out,row+part*US_BODY,US_BODY);return true;
}
