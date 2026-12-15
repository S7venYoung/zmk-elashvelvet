#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <assert.h>
#include <string.h>
#include <stddef.h>
#define IS_ENABLED(x) (x)
#define CONFIG_ZMK_SPLIT_RELAY_EVENT 1
#define CONFIG_ZMK_SPLIT_RELAY_EVENT_TYPE_NAME_LEN 32
#define CONFIG_ZMK_SPLIT_RELAY_EVENT_DATA_LEN 256
#define CONFIG_ESB_MAX_PAYLOAD_LENGTH 48
#define CONFIG_ESB_PIPE_COUNT 8
#define CONFIG_ZMK_SPLIT_ESB_USE_TIMESLOT (CONFIG_ZMK_SPLIT_ROLE_CENTRAL || CONFIG_VELVET_DUAL_LEFT)
#define __packed __attribute__((packed))
#define STRUCT_SECTION_ITERABLE_NAMED(type,idx,name) struct type name
#define BUILD_ASSERT(x) _Static_assert(x,#x)
#define K_WORK_DEFINE(a,b) int a
#define K_WORK_DELAYABLE_DEFINE(a,b) int a
#define K_MUTEX_DEFINE(a) int a
#define K_MSGQ_DEFINE(a,t,n,b) struct frame a
#define SYS_INIT(a,b,c)
#define BIT(i) (1u<<(i))
#define WRITE_BIT(d,i,v) ((d)=(v)?(d)|BIT(i):(d)&~BIT(i))
#define k_mutex_lock(a,b)
#define k_mutex_unlock(a)
#define k_work_submit(a) ((void)0)
#define k_work_reschedule(a,b) ((void)0)
#define k_work_cancel_delayable(a) ((void)0)
#define k_spin_lock(a) 0
#define k_spin_unlock(a,b) (void)(b)
static int ready;
#define k_msgq_put(q,x,t) (memcpy(q,x,sizeof(*q)),ready=1,0)
#define k_msgq_get(q,x,t) (ready?(memcpy(x,q,sizeof(*q)),ready=0,0):1)
static uint32_t now;
#define k_uptime_get_32() now
#define atomic_set(a,b) __atomic_exchange_n(a,b,__ATOMIC_RELAXED)
#define atomic_get(a) (*(a))
#define atomic_inc(a) ((*(a))++)
#define atomic_set_bit(a,b) (*(a)|=BIT(b))
#define atomic_clear_bit(a,b) (*(a)&=~BIT(b))
typedef int atomic_t,k_spinlock_key_t,zmk_hid_indicators_t;
struct k_work { int n; };
struct k_spinlock { int n; };
struct zmk_sensor_channel_data { int n; };
struct esb_payload { uint8_t pipe,length,data[48]; };
int esb_write_payload(struct esb_payload *p);
