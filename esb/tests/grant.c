// SPDX-License-Identifier: MIT
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define IS_ENABLED(x) (x)
#define CONFIG_VELVET_DUAL_LEFT (!HOST)
#define CONFIG_VELVET_DUAL_RIGHT HOST
#define CONFIG_ZMK_SPLIT_ROLE_CENTRAL HOST
#define NVIC_GetEnableIRQ(x) 1
#define NVIC_EnableIRQ(x) ((void)0)
#define NVIC_ClearPendingIRQ(x) ((void)0)
typedef int atomic_t,atomic_val_t,zmk_split_esb_timeslot_callback_type_t;
#define atomic_inc(p) ((*(p))++)
#define atomic_get(p) (*(p))
static int atomic_set(int*p,int v){int old=*p;*p=v;return old;}
struct esb_config {int x;};
struct esb_payload {int v;};
struct {int EVENTS_READY,EVENTS_END;} radio;
#define NRF_RADIO (&radio)
#define APP_TS_STOPPED 0
static int tx,disabled,grant,full;
static uint32_t channel,goal=74;
static uint32_t hop_current_channel(void){return goal;}
static int esb_get_rf_channel(uint32_t*p){*p=channel;return 0;}
static int esb_write_payload(const struct esb_payload*p){
    assert(grant && goal==channel);
    if(full)return -ENOMEM;
    tx+=p->v;return 0;
}
static void esb_disable(void){assert(grant);disabled++;}
static int esb_init(struct esb_config*c){(void)c;return 0;}
static int esb_link_radio_setup(void){channel=goal;return 0;}
#if HOST
static int velvet_rx_count;
static void esb_stop_rx(void){assert(grant);}
#else
static int restart_address,left_ok,left_fail;
static void esb_link_apply_pending(void){assert(grant);}
static void esb_flush_tx(void){assert(grant);}
static void esb_start_tx(void){assert(grant);}
#endif
#include "../slot.inc"
int main(void){
    struct esb_payload p={1};
    for(int i=0;i<1000;i++){
        grant=1;ownership(1);grant=0;
        assert(velvet_slot_send(&p)==0 && tx==i);
        goal=goal==74?75:74;
        grant=1;assert(velvet_grant_retune());ownership(0);ownership(0);grant=0;
        velvet_grant_service();assert(tx==i);
        grant=1;full=1;ownership(1);assert(tx==i);
        full=0;velvet_grant_service();assert(tx==i+1);
        ownership(0);grant=0;
    }
    assert(disabled==2000);
    puts(HOST?"host grant tests passed":"left grant tests passed");
}
