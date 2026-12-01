#pragma once

// Host-test stand-in for ESP-IDF logging. Set IRIS_TEST_VERBOSE=1 at build
// time to see log output while debugging a failing test.
#include <stdio.h>

#if IRIS_TEST_VERBOSE
#define IRIS_TEST_LOG(level, tag, format, ...) fprintf(stderr, level " (%s) " format "\n", tag, ##__VA_ARGS__)
#else
// The dead branch keeps arguments "used" and format strings type-checked.
#define IRIS_TEST_LOG(level, tag, format, ...) do { if (0) { fprintf(stderr, level " (%s) " format "\n", tag, ##__VA_ARGS__); } } while (0)
#endif

#define ESP_LOGE(tag, format, ...) IRIS_TEST_LOG("E", tag, format, ##__VA_ARGS__)
#define ESP_LOGW(tag, format, ...) IRIS_TEST_LOG("W", tag, format, ##__VA_ARGS__)
#define ESP_LOGI(tag, format, ...) IRIS_TEST_LOG("I", tag, format, ##__VA_ARGS__)
#define ESP_LOGD(tag, format, ...) IRIS_TEST_LOG("D", tag, format, ##__VA_ARGS__)
