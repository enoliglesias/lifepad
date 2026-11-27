/* LVGL config for the board: the options shared with the simulator, the pool's place and the assert handler. Read
 * by every component through LV_CONF_PATH (see firmware/CMakeLists.txt). */
#ifndef LV_CONF_H
#define LV_CONF_H

#include "../../core/lv_conf_common.h"

/* The same pool as the simulator's 32-bit build (sim/lv_conf.h), taken from PSRAM once in lv_init: internal RAM
 * is kept for the draw strip, the panel's bounce buffers and the task stacks. */
#define LV_MEM_SIZE (1024 * 1024)
#define LV_MEM_POOL_INCLUDE "esp_heap_caps.h"
#define LV_MEM_POOL_ALLOC(size) heap_caps_malloc((size), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

/* LVGL's default assert spins forever holding the port's lock, leaving a frozen screen: running out of the pool
 * (LV_USE_ASSERT_MALLOC) or any other assert restarts the board instead, with the panic in the log. */
#define LV_ASSERT_HANDLER_INCLUDE <stdlib.h>
#define LV_ASSERT_HANDLER abort();

#endif
