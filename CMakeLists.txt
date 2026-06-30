if(CONFIG_ZMK_BEHAVIOR_PAW32XX_RES_CYCLE OR CONFIG_ZMK_BEHAVIOR_PAW32XX_RES_SET)
  zephyr_library()
  zephyr_library_sources_ifdef(CONFIG_ZMK_BEHAVIOR_PAW32XX_RES_CYCLE
                               src/behavior_paw32xx_res_cycle.c)
  zephyr_library_sources_ifdef(CONFIG_ZMK_BEHAVIOR_PAW32XX_RES_SET
                               src/behavior_paw32xx_res_set.c)
  zephyr_include_directories(${APPLICATION_SOURCE_DIR}/include)
  # Export this module's headers (e.g. paw32xx_res_set.h) so other modules
  # (the trackball config service) can introspect CPI bounds/current value.
  zephyr_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()
