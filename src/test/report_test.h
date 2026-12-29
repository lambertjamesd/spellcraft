#ifndef __TEST_REPORT_TEST_H__
#define __TEST_REPORT_TEST_H__

#include <libdragon.h>

typedef enum {
    TEST_REPORT_NORMAL,
    TEST_REPORT_PASS,
    TEST_REPORT_FAIL,
} test_report_style_t;

// Adds text to the end of the report, wrapping it to fit the screen. Doesn't
// copy text, so it needs to stay around as long as the report is shown
void test_report_add(const char* text, test_report_style_t style);

// Shows the report on screen forever. The joystick scrolls it. The display
// needs to be closed before calling this
void __attribute__((noreturn)) test_report_show();

#endif
