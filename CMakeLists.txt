# SPDX-License-Identifier: BSD-3-Clause
cmake_minimum_required(VERSION 3.20.0)

# Out-of-tree board definition lives next to the application
list(APPEND BOARD_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
list(APPEND DTS_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(co110)

target_sources(app PRIVATE src/lcd.c src/display.c src/chart_level.c)
target_include_directories(app PRIVATE src)

if(CONFIG_APP_BITMAP_TEST)
  target_sources(app PRIVATE src/bitmap_test.c)
elseif(CONFIG_APP_DEMO)
  target_sources(app PRIVATE src/demo.c)
else()
  target_sources(app PRIVATE src/live.c src/watchdog.c src/startup.c src/sensor_tasks.c src/input.c src/led_swpwm.c src/ui.c src/history.c src/settings.c src/alarm.c src/leds.c src/sht30.c src/cm1106s.c)
endif()
