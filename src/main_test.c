#include <libdragon.h>
#include <stdio.h>

#include "util/init.h"
#include "test/framework_test.h"
#include "test/report_test.h"
#include "savefile/savefile.h"

// set with make tests TEST_FILTER=...
#ifndef TEST_FILTER
#define TEST_FILTER ""
#endif

#define DEBUG_CONNECT_DELAY     TICKS_FROM_MS(5000)

void* zbuffer_data;
uint8_t blur_frame_counter;

int main() {
    rdpq_init();
    dfs_init(DFS_DEFAULT_LOCATION);
    pifile_init();
    joypad_init();
    debug_init_isviewer();
    debug_init_usblog();
    
    // give time for the debugger to connect
    long long start_time = timer_ticks();
    while (timer_ticks() - start_time < DEBUG_CONNECT_DELAY);

    // scenes read globals from the save file when loading
    savefile_new();
    init_engine();

    console_init();
    console_set_render_mode(RENDER_MANUAL);

    test_run_all(TEST_FILTER);

    test_report_failures();

    debugf("TESTS DONE\n");

    // the report uses its own display settings
    console_close();
    test_report_show();
}