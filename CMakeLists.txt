if(CONFIG_VELVET_NANO_REPLUG_BOOTLOADER)
  target_sources(app PRIVATE src/nano_replug_bootloader.c)
endif()

if(CONFIG_VELVET_STUDIO_BINDING_ACTIONS)
  target_sources(app PRIVATE src/studio_binding_actions.c)
endif()

if(CONFIG_SHIELD_VELVET_NANO_DONGLE)
  zephyr_include_directories(${CMAKE_CURRENT_LIST_DIR}/src)
  target_sources(app PRIVATE src/velvet_stats.c src/scanner_payload.c)
endif()

if(CONFIG_SHIELD_VELVET_NANO_DONGLE OR CONFIG_SHIELD_VELVET_SPLIT_PERIPHERAL)
  zephyr_include_directories(${CMAKE_CURRENT_LIST_DIR}/src)
  target_sources(app PRIVATE src/half_telemetry.c)
endif()

# Each screen theme owns its source files and build rules.
add_subdirectory(src/display/themes/cat)

if(CONFIG_VELVET_DASHBOARD_DISPLAY)
  target_sources(app PRIVATE src/display/dashboard_screen.c)
endif()
if(CONFIG_SHIELD_VELVET_NANO_DONGLE)
  target_sources(app PRIVATE src/display/dashboard_bridge.c)
endif()

if(CONFIG_VELVET_DUAL_RIGHT)
  target_sources(app PRIVATE velvet/dual/src/mode_switch.c)
  if(CONFIG_VELVET_DUAL_SLOT EQUAL 1)
    target_sources(app PRIVATE velvet/dual/src/link.c velvet/dual/src/recovery.c src/display/dashboard_bridge.c)
  endif()
endif()
if(CONFIG_VELVET_DUAL_LEFT)
  target_sources(app PRIVATE velvet/dual/src/link.c)
endif()

if(CONFIG_ZMK_SPLIT_BLE AND (CONFIG_VELVET_DUAL_LEFT OR (CONFIG_VELVET_DUAL_RIGHT AND CONFIG_VELVET_DUAL_SLOT EQUAL 0)))
  target_sources(app PRIVATE velvet/dual/src/peripheral_security.c)
endif()

if(CONFIG_ZMK_SLEEP AND (CONFIG_VELVET_DUAL_LEFT OR CONFIG_VELVET_DUAL_RIGHT))
  target_sources(app PRIVATE velvet/dual/src/matrix_wake.c)
endif()
