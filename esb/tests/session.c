#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
enum mpsl_timeslot_call { REQ_OPEN_SESSION, REQ_MAKE_REQUEST, REQ_CLOSE_SESSION };
typedef uint8_t mpsl_timeslot_session_id_t;
#define NRF_ENOENT 2
#define NRF_EAGAIN 11
#define K_MSEC(t) (t)
#define LOG_WRN(...) ((void)0)
#define mpsl_timeslot_callback 0
static int timeslot_request_earliest, requests, closes, opens, err, queued = -1;
static bool m_sess_open = true;
static void schedule_request(enum mpsl_timeslot_call c) { assert(queued == -1); queued = c; }
static int mpsl_timeslot_session_open(int cb, uint8_t *id) {
    assert(cb == 0); opens++; *id = 1; return err;
}
static int mpsl_timeslot_session_close(uint8_t id) { assert(id == 1); closes++; return 0; }
static int mpsl_timeslot_request(uint8_t id, int *req) {
    assert(id == 1 && req == &timeslot_request_earliest); requests++; return err;
}
static int slept;
static void k_sleep(int ms) { slept += ms; }
#ifdef VELVET_LEFT_DISCOVERY
static int scan_pause;
static int atomic_set(int *v,int n) { int old=*v; *v=n; return old; }
#endif
#include "../session.inc"
static void drain(int expected) {
    assert(queued == expected); queued = -1; velvet_session_step(expected);
}
int main(void) {
    err = -1;
    velvet_session_step(REQ_OPEN_SESSION);
    assert(slept == 50 && !requests);
    err = 0;
    drain(REQ_OPEN_SESSION);
    velvet_session_step(REQ_OPEN_SESSION);
    assert(opens == 2);
#ifdef VELVET_LEFT_DISCOVERY
    scan_pause = 1;
#endif
    drain(REQ_MAKE_REQUEST);
#ifdef VELVET_LEFT_DISCOVERY
    assert(slept == 85 && !scan_pause);
#endif
    err = -NRF_EAGAIN;
    velvet_session_step(REQ_MAKE_REQUEST);
    assert(!closes && requests == 2 && queued == -1);
    err = -NRF_ENOENT;
    velvet_session_step(REQ_MAKE_REQUEST);
    err = 0;
    drain(REQ_OPEN_SESSION);
    drain(REQ_MAKE_REQUEST);
    assert(requests == 4 && opens == 3);
    m_sess_open = false;
    velvet_session_step(REQ_CLOSE_SESSION);
    velvet_session_step(REQ_OPEN_SESSION);
    velvet_session_step(REQ_MAKE_REQUEST);
    assert(closes == 1 && opens == 3 && requests == 4 && queued == -1);
    puts("MPSL session lifecycle passed");
}
