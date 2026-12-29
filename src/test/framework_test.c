#include "framework_test.h"
#include "report_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../scene/scene.h"
#include "../scene/scene_loader.h"
#include "../resource/tmesh_cache.h"

#define MAX_REPORTED_FAILS  64
#define TEST_LOG_SIZE       (16 * 1024)

struct test_failure {
    const char* name;
    // everything the test logged with test_logf()
    const char* messages;
};

static int total_test_count;
static int failed_test_count;

static struct test_failure test_failures[MAX_REPORTED_FAILS];

// Messages from failed tests, each null terminated. This isn't on the heap so
// logging doesn't interfere with tests that check for leaks
static char test_log[TEST_LOG_SIZE];
static int test_log_length;

void test_call_deferred();

void test_logf(const char* format, ...) {
    va_list args;

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);

    int remaining = TEST_LOG_SIZE - test_log_length;

    va_start(args, format);
    int length = vsnprintf(test_log + test_log_length, remaining, format, args);
    va_end(args);

    if (length >= remaining) {
        // the message was cut short, leave room for the terminator
        length = remaining - 1;
    }

    if (length > 0) {
        test_log_length += length;
    }
}

void test_run_raw(test_callback callback, const char* name) {
    struct test_context context;
    int log_start = test_log_length;
    bool did_fail = false;
    total_test_count += 1;
    if (setjmp(context.jump)) {
        fprintf(stderr, "TEST FAIL %s\n", name);
        did_fail = true;

        if (rdpq_is_attached()) {
            // the test failed while it was rendering
            rdpq_detach();
        }
    } else {
        fprintf(stderr, "TEST START %s...\n", name);
        callback(&context);
        fprintf(stderr, "TEST PASS %s\n", name);
    }
    test_call_deferred();

    if (!did_fail) {
        // only messages from failed tests are reported
        test_log_length = log_start;
        test_log[test_log_length] = '\0';
        return;
    }

    if (failed_test_count < MAX_REPORTED_FAILS) {
        test_failures[failed_test_count] = (struct test_failure){name, &test_log[log_start]};
    }
    failed_test_count += 1;

    if (test_log_length < TEST_LOG_SIZE - 1) {
        // keep the terminator so the next test starts a new string
        test_log_length += 1;
        test_log[test_log_length] = '\0';
    }
}

extern const struct test_entry __start_tests[];
extern const struct test_entry __stop_tests[];

/*
 * true if name matches one of the comma separated patterns in filter, or the
 * filter is empty. A pattern ending in * matches every name starting with
 * the rest of it.
 */
static bool test_name_matches(const char* name, const char* filter) {
    if (!*filter) {
        return true;
    }

    const char* pattern = filter;

    while (*pattern) {
        const char* end = strchr(pattern, ',');
        if (!end) {
            end = pattern + strlen(pattern);
        }

        size_t len = end - pattern;

        if (len > 0 && pattern[len - 1] == '*') {
            if (strncmp(name, pattern, len - 1) == 0) {
                return true;
            }
        } else if (len > 0 && strlen(name) == len && strncmp(name, pattern, len) == 0) {
            return true;
        }

        pattern = *end ? end + 1 : end;
    }

    return false;
}

void test_run_all(const char* filter) {
    for (const struct test_entry* entry = __start_tests; entry < __stop_tests; entry += 1) {
        if (test_name_matches(entry->name, filter)) {
            test_run_raw(entry->callback, entry->name);
        }
    }

    if (total_test_count == 0) {
        fprintf(stderr, "NO TESTS MATCH %s\n", filter);
    }
}

void test_fatal_raw(struct test_context* t, const char* message, const char* location) {
    test_logf("FATAL %s at %s\n", message, location);
    longjmp(t->jump, 1);
}

void test_eqi_raw(struct test_context* t, int expected, int actual, const char* location) {
    if (expected == actual) {
        return;
    }

    test_logf("ASSERTION FAILED expected %d actual %d at %s\n", expected, actual, location);
    longjmp(t->jump, 1);
}

void test_neqi_raw(struct test_context* t, int expected, int actual, const char* location) {
    if (expected != actual) {
        return;
    }

    test_logf("ASSERTION FAILED expected not equal to %d at %s\n", expected, location);
    longjmp(t->jump, 1);
}

void test_ltf_raw(struct test_context* t, float left, float right, const char* location) {
    if (left < right) {
        return;
    }

    test_logf("ASSERTION FAILED expected %f < %f at %s\n", left, right, location);
    longjmp(t->jump, 1);
}

void test_ltef_raw(struct test_context* t, float left, float right, const char* location) {
    if (left <= right) {
        return;
    }

    test_logf("ASSERTION FAILED expected %f <= %f at %s\n", left, right, location);
    longjmp(t->jump, 1);
}

void test_gtf_raw(struct test_context* t, float left, float right, const char* location) {
    if (left > right) {
        return;
    }

    test_logf("ASSERTION FAILED expected %f > %f at %s\n", left, right, location);
    longjmp(t->jump, 1);
}

void test_gtef_raw(struct test_context* t, float left, float right, const char* location) {
    if (left >= right) {
        return;
    }

    test_logf("ASSERTION FAILED expected %f >= %f at %s\n", left, right, location);
    longjmp(t->jump, 1);
}

void test_near_equalf_raw(struct test_context* t, float expected, float actual, const char* location) {
    if (fabsf(expected - actual) < 0.000001f) {
        return;
    }

    test_logf("ASSERTION FAILED expected %f ~= %f at %s\n", expected, actual, location);
    longjmp(t->jump, 1);
}

void test_vec2_equal_raw(struct test_context* t, struct Vector2* expected, struct Vector2* actual, const char* location) {
    if (vector2DistSqr(expected, actual) < 0.000001f) {
        return;
    }

    test_logf(
        "ASSERTION FAILED expected <%f, %f> ~= <%f, %f> at %s\n", 
        expected->x, expected->y,
        actual->x, actual->y,
        location
    );
    longjmp(t->jump, 1);
}

void test_str_equal_raw(struct test_context* t, const char* expected, const char* actual, const char* location) {
    if (strcmp(expected, actual) == 0) {
        return;
    }

    test_logf(
        "ASSERTION FAILED expected <%s> = <%s> at %s\n", 
        expected,
        actual,
        location
    );
    longjmp(t->jump, 1);
}

void test_report_failures() {
    static char summary[64];

    fprintf(stderr, "%d/%d tests passed\n", total_test_count - failed_test_count, total_test_count);

    snprintf(summary, sizeof(summary), "%d tests run, %d failed", total_test_count, failed_test_count);
    test_report_add(summary, failed_test_count || !total_test_count ? TEST_REPORT_FAIL : TEST_REPORT_PASS);

    for (int i = 0; i < failed_test_count && i < MAX_REPORTED_FAILS; i += 1) {
        fprintf(stderr, "    TEST FAIL %s\n", test_failures[i].name);

        test_report_add("", TEST_REPORT_NORMAL);
        test_report_add(test_failures[i].name, TEST_REPORT_FAIL);
        test_report_add(test_failures[i].messages, TEST_REPORT_NORMAL);
    }

    if (failed_test_count > MAX_REPORTED_FAILS) {
        static char more[32];
        snprintf(more, sizeof(more), "and %d more", failed_test_count - MAX_REPORTED_FAILS);
        fprintf(stderr, "    %s\n", more);

        test_report_add("", TEST_REPORT_NORMAL);
        test_report_add(more, TEST_REPORT_FAIL);
    }
}

static const char* current_test_scene_name;
static struct scene* current_test_scene;

void test_load_scene(const char* name) {
    if (current_test_scene_name && strcmp(name, current_test_scene_name) == 0) {
        return;
    }

    current_test_scene_name = name;

    scene_release(current_test_scene);
    // room filenames are derived from the queued scene name
    scene_queue_next(name);
    current_test_scene = scene_load(scene_get_next());
    scene_clear_next();
}

void test_unload_scene() {
    scene_release(current_test_scene);
    current_test_scene = NULL;
    current_test_scene_name = NULL;
}

struct test_deferred_call_data {
    test_deferred_call callback;
    void* data;
};

#define MAX_DEFERRED_CALLBACKS  64

static struct test_deferred_call_data test_all_deferred_callbacks[MAX_DEFERRED_CALLBACKS];
static int deferred_callback_count = 0;

void test_defer_call(struct test_context* t, test_deferred_call callback, void* data) {
    if (deferred_callback_count >= MAX_DEFERRED_CALLBACKS) {
        test_logf("test_defer_call overflow\n");
        longjmp(t->jump, 1);
    }

    test_all_deferred_callbacks[deferred_callback_count] = (struct test_deferred_call_data){
        callback,
        data
    };
    deferred_callback_count += 1;
}

void test_call_deferred() {
    while (deferred_callback_count > 0) {
        deferred_callback_count -= 1;
        struct test_deferred_call_data* curr = &test_all_deferred_callbacks[deferred_callback_count];
        curr->callback(curr->data);
    }
}