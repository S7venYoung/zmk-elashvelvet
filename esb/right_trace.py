"""Instrument only the right ESB peripheral in the disposable build tree."""
def install(src, app, swap):
    matrix = app/'module/drivers/kscan/kscan_gpio_matrix.c'
    anchor = '            zmk_debounce_update(&data->matrix_state[index], active,'
    swap(matrix, anchor, '''            if (in_gpio->index == 0 && out_gpio->index < 2) {
                static bool previous[2];
                unsigned col = out_gpio->index;
                if (previous[col] != (active != 0)) {
                    previous[col] = active != 0;
                    extern void velvet_trace(unsigned, unsigned, bool);
                    velvet_trace(0, col, previous[col]);
                }
            }
''' + anchor)
    layout = app/'src/physical_layouts.c'
    anchor = '    k_msgq_put(&physical_layouts_kscan_msgq, &ev, K_NO_WAIT);'
    swap(layout, anchor, '''    if (row == 0 && column < 2) {
        extern void velvet_trace(unsigned, unsigned, bool);
        velvet_trace(1, column, pressed);
    }
''' + anchor)
    anchor = '    return esb_link_send(wire, (size_t)encoded, event_wants_ack(event));'
    swap(src/'esb_peripheral.c', anchor, '''    int trace_result = esb_link_send(wire, (size_t)encoded, event_wants_ack(event));
    if (event->type == ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_KEY_POSITION_EVENT) {
        unsigned pos = event->data.key_position_event.position;
        if (pos == 6 || pos == 7) {
            extern void velvet_trace(unsigned, unsigned, bool);
            velvet_trace(trace_result ? 4 : 3, pos - 6, event->data.key_position_event.pressed);
        }
    }
    return trace_result;''')
    for idx, anchor in enumerate(['        hop_note_tx_failed();',
                                  '        LOG_WRN("TX retransmits exhausted, flushing TX FIFO");']):
        swap(src/'esb_link.c', anchor, '''        {
            extern void velvet_trace(unsigned, unsigned, bool);
            velvet_trace(5, 0, %s);
        }
''' % ('false' if idx else 'true') + anchor)
