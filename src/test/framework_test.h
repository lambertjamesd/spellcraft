#ifndef __TEST_FRAMEWORK_TEST_H__
#define __TEST_FRAMEWORK_TEST_H__

#include <setjmp.h>
#include <stdbool.h>
#include <libdragon.h>
#include "../math/vector2.h"

// two macros ensures any macro passed will
// be expanded before being stringified
#define STRINGIZE_DETAIL(x) #x
#define STRINGIZE(x) STRINGIZE_DETAIL(x)

struct test_context {
    jmp_buf jump;
};

typedef struct test_context test_context_t;

typedef void (*test_callback)(struct test_context* context);

void test_run_raw(test_callback callback, const char* name);
#define test_run(fn) test_run_raw(fn, #fn)

struct test_entry {
    test_callback callback;
    const char* name;
};

/*
 * Define a test that test_run_all() runs:
 *     TEST(test_foo) { test_eqi(t, 1, 1); }
 * Each one puts an entry in the "tests" section. The section name is a valid
 * C identifier so the linker defines __start_tests and __stop_tests around it
 * without needing changes to libdragon's linker script.
 */
#define TEST(fn) \
    void fn(struct test_context* t); \
    static const struct test_entry fn##_entry \
        __attribute__((used, section("tests"))) = { fn, #fn }; \
    void fn(struct test_context* t)

/*
 * Like TEST(), but the test is only compiled, not run. Switch it to TEST()
 * once the test, or the code it tests, works.
 */
#define TEST_SKIP(fn) \
    void fn(struct test_context* t) __attribute__((unused)); \
    void fn(struct test_context* t)

/*
 * runs every test defined with TEST() whose name matches filter, in link
 * order. filter is a comma separated list of names, where a trailing *
 * matches any suffix: "test_hash_map_*,test_ring_malloc". "" runs everything.
 */
void test_run_all(const char* filter);

// Prints to the debug log. If the test fails, the message is also shown
// in the report on screen
void test_logf(const char* format, ...) __attribute__((format(printf, 1, 2)));

void test_fatal_raw(struct test_context* t, const char* message, const char* location);

void test_eqi_raw(struct test_context* t, int expected, int actual, const char* location);
void test_neqi_raw(struct test_context* t, int expected, int actual, const char* location);

void test_ltf_raw(struct test_context* t, float expected, float actual, const char* location);
void test_ltef_raw(struct test_context* t, float expected, float actual, const char* location);
void test_gtf_raw(struct test_context* t, float expected, float actual, const char* location);
void test_gtef_raw(struct test_context* t, float expected, float actual, const char* location);
void test_near_equalf_raw(struct test_context* t, float expected, float actual, const char* location);

void test_vec2_equal_raw(struct test_context* t, struct Vector2* expected, struct Vector2* actual, const char* location);

void test_str_equal_raw(struct test_context* t, const char* expected, const char* actual, const char* location);

#define test_fatal(t, message) test_fatal_raw(t, message, __FILE__ ":" STRINGIZE(__LINE__))

#define test_eqi(t, expected, actual) test_eqi_raw(t, expected, actual, __FILE__ ":" STRINGIZE(__LINE__))
#define test_neqi(t, expected, actual) test_neqi_raw(t, expected, actual, __FILE__ ":" STRINGIZE(__LINE__))

#define test_ltf(t, left, right) test_ltf_raw(t, left, right, __FILE__ ":" STRINGIZE(__LINE__))
#define test_ltef(t, left, right) test_ltef_raw(t, left, right, __FILE__ ":" STRINGIZE(__LINE__))
#define test_gtf(t, left, right) test_gtf_raw(t, left, right, __FILE__ ":" STRINGIZE(__LINE__))
#define test_gtef(t, left, right) test_gtef_raw(t, left, right, __FILE__ ":" STRINGIZE(__LINE__))
#define test_near_equalf(t, expected, actual) test_near_equalf_raw(t, expected, actual, __FILE__ ":" STRINGIZE(__LINE__))

#define test_vec2_equal(t, expected, actual) test_vec2_equal_raw(t, expected, actual, __FILE__ ":" STRINGIZE(__LINE__))

#define test_str_equal(t, expected, actual) test_str_equal_raw(t, expected, actual, __FILE__ ":" STRINGIZE(__LINE__))

// prints a summary to the debug log and adds the results to the report shown
// by test_report_show()
void test_report_failures();

// loads a scene shared between tests, does nothing if it is already loaded
void test_load_scene(const char* name);
void test_unload_scene();

typedef void (*test_deferred_call)(void* data);

void test_defer_call(struct test_context* t, test_deferred_call callback, void* data);

#endif