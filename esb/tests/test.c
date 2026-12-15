#include "mock.h"
#include "transport.c"
static int events,sends,held;
static uint8_t host;
uint8_t velvet_left_identity(void){return host;}
int zmk_split_esb_init(app_esb_mode_t m, app_esb_callback_t cb){return 0;}
int zmk_split_esb_set_enable(bool on){return 0;}
int zmk_split_esb_send(app_esb_data_t *t){sends++;return 0;}
int esb_write_payload(struct esb_payload *p){sends++;return 0;}
int zmk_split_transport_central_peripheral_event_handler(const struct zmk_split_transport_central *c,uint8_t id,struct zmk_split_transport_peripheral_event ev){
    events++;held=ev.data.key_position_event.pressed;return 0;
}
int zmk_split_transport_peripheral_command_handler(const struct zmk_split_transport_peripheral *p,struct zmk_split_transport_central_command c){events++;return 0;}
int main(void){
    enable(true);start_radio();
#if CONFIG_ZMK_SPLIT_ROLE_CENTRAL
    struct frame f={.source=2,.version=LINK_VERSION,.kind=STATE,.serial=1};
    f.data[9]=16;
    app_esb_event_t ev={.evt_type=APP_ESB_EVT_RX,.pipe=2,.data_length=sizeof(f),.buf=(uint8_t *)&f};
    receive(&ev);drain(NULL);assert(events==1 && held);
    receive(&ev);drain(NULL);assert(events==1);
    tick(NULL);assert(events==1);
    now=800;tick(NULL);assert(events==2 && !held);
    struct zmk_split_transport_central_command c={.type=ZMK_SPLIT_TRANSPORT_CENTRAL_CMD_TYPE_RELAY_EVENT};
    strcpy(c.data.relay_event.event_type,"vldash");c.data.relay_event.header.event_data_size=22;
    for(int i=0;i<3;i++) assert(!command(i,c));
    velvet_refill_ack();assert(sends==2);
#else
    assert(!snapshot(ID==0?0:ID==1?6:61,true));assert(sends==1);
#if CONFIG_VELVET_DUAL_LEFT
    host=1;tick(NULL);assert(sends==1 && state.data[0]==0);
#endif
#endif
}
