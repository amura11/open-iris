#pragma once

#include <stdio.h>
#include <string.h>

extern int test_failure_count;
extern int test_assertion_count;

#define EXPECT_TRUE(condition)                                                                      \
    do {                                                                                            \
        test_assertion_count++;                                                                     \
        if (!(condition)) {                                                                         \
            test_failure_count++;                                                                   \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                  \
        }                                                                                           \
    } while (0)

#define EXPECT_EQ(expected, actual)                                                                 \
    do {                                                                                            \
        long long expected_value = (long long)(expected);                                           \
        long long actual_value   = (long long)(actual);                                             \
        test_assertion_count++;                                                                     \
        if (expected_value != actual_value) {                                                       \
            test_failure_count++;                                                                   \
            fprintf(stderr, "  FAIL %s:%d: %s == %s (expected %lld, got %lld)\n",                   \
                    __FILE__, __LINE__, #expected, #actual, expected_value, actual_value);          \
        }                                                                                           \
    } while (0)

#define EXPECT_STR_EQ(expected, actual)                                                             \
    do {                                                                                            \
        const char *expected_string = (expected);                                                   \
        const char *actual_string   = (actual);                                                     \
        test_assertion_count++;                                                                     \
        if (!actual_string || strcmp(expected_string, actual_string) != 0) {                        \
            test_failure_count++;                                                                   \
            fprintf(stderr, "  FAIL %s:%d: expected \"%s\", got \"%s\"\n",                          \
                    __FILE__, __LINE__, expected_string, actual_string ? actual_string : "(null)"); \
        }                                                                                           \
    } while (0)

// Stops the current test function when a precondition fails.
#define REQUIRE(condition)                                                                          \
    do {                                                                                            \
        test_assertion_count++;                                                                     \
        if (!(condition)) {                                                                         \
            test_failure_count++;                                                                   \
            fprintf(stderr, "  FAIL %s:%d: required %s\n", __FILE__, __LINE__, #condition);         \
            return;                                                                                 \
        }                                                                                           \
    } while (0)

#define RUN_TEST(test_function)                                                                     \
    do {                                                                                            \
        fprintf(stderr, "%s\n", #test_function);                                                    \
        test_function();                                                                            \
    } while (0)

void run_config_tests(void);
void run_runtime_tests(void);
void run_ir_encode_tests(void);
void run_debounce_tests(void);
void run_upload_protocol_tests(void);
