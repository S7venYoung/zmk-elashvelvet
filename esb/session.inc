// SPDX-License-Identifier: MIT
/* One outstanding grant per session. Called only by the MPSL worker. */
static void velvet_session_step(enum mpsl_timeslot_call call) {
    static mpsl_timeslot_session_id_t id = 0xffu;
    int err;
    if (call == REQ_CLOSE_SESSION) {
        if (id == 0xffu) return;
        err = mpsl_timeslot_session_close(id);
        if (err && err != -NRF_ENOENT) {
            LOG_WRN("MPSL close failed: %d", err);
            return;
        }
        id = 0xffu;
        return;
    }
    if (!m_sess_open) return;
    if (call == REQ_OPEN_SESSION) {
        if (id != 0xffu) return;
        err = mpsl_timeslot_session_open(mpsl_timeslot_callback, &id);
        if (err) {
            id = 0xffu;
            k_sleep(K_MSEC(50));
            if (m_sess_open) schedule_request(REQ_OPEN_SESSION);
        } else if (m_sess_open) {
            schedule_request(REQ_MAKE_REQUEST);
        }
        return;
    }
    if (call != REQ_MAKE_REQUEST || id == 0xffu) return;
#ifdef VELVET_LEFT_DISCOVERY
    if (atomic_set(&scan_pause, 0)) k_sleep(K_MSEC(35));
    if (!m_sess_open) return;
#endif
    err = mpsl_timeslot_request(id, &timeslot_request_earliest);
    /* BLOCKED and IDLE may both queue work. EAGAIN means NOT IDLE.
     * Do not close the active session on a duplicate request. */
    if (!err || err == -NRF_EAGAIN) return;
    if (err == -NRF_ENOENT) {
        id = 0xffu;
        if (m_sess_open) schedule_request(REQ_OPEN_SESSION);
        return;
    }
    LOG_WRN("MPSL request rejected: %d", err);
    k_sleep(K_MSEC(10));
    if (m_sess_open) schedule_request(REQ_MAKE_REQUEST);
}
