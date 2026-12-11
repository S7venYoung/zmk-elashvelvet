lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    plain(screen, 0x000000);
    lv_obj_set_size(screen, 240, 280);

    lv_obj_t *header = box(screen, 24, 12, 192, 44, YELLOW, 16);
    eye(header, 10);
    eye(header, 49);
    lv_obj_t *usb = text(header, "USB", &impact_20, INK);
    lv_obj_set_pos(usb, 119, 13);

    lv_obj_t *caption = text(screen, "LAYER", &impact_16, YELLOW);
    lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, 65);
    layer_value = text(screen, "BASE", &impact_56, PAPER);
    lv_obj_set_width(layer_value, 208);
    lv_obj_set_style_text_align(layer_value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(layer_value, 16, 83);

    lv_obj_t *speed = box(screen, 32, 139, 176, 19, INK, 6);
    lv_obj_t *speed_label = text(speed, "WPM", &impact_16, YELLOW);
    lv_obj_set_pos(speed_label, 12, 1);
    wpm_value = text(speed, "0", &impact_16, PAPER);
    lv_obj_align(wpm_value, LV_ALIGN_RIGHT_MID, -12, 0);

    if (ZMK_SPLIT_BLE_PERIPHERAL_COUNT > 0) battery_card(screen, 0, 0, "L");
    if (ZMK_SPLIT_BLE_PERIPHERAL_COUNT > 1) battery_card(screen, 1, 0, "R");
    for (uint8_t source = 0; source < MIN(2, ZMK_SPLIT_BLE_PERIPHERAL_COUNT); source++) {
        lv_obj_t *card = lv_obj_get_parent(battery_value[source]);
        lv_obj_set_pos(connection_dot[source], 157, 11);
        lv_obj_t *track = lv_obj_get_child(card, 3);
        lv_obj_set_width(track, 150);
        lv_obj_set_pos(lv_obj_get_child(card, 4), 160, 33);
        for (uint8_t segment = 0; segment < 6; segment++) {
            lv_obj_set_pos(battery_segment[source][segment], 13 + segment * 24, 32);
            lv_obj_set_width(battery_segment[source][segment], 21);
        }
    }
    theme_walle_layer_init();
    theme_walle_battery_init();
    theme_walle_connection_init();
    theme_walle_wpm_init();
    return screen;
}
