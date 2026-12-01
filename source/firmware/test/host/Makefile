# Host-side unit tests for the firmware's hardware-independent logic.
# Runs on the dev machine with gcc; no ESP32 required.
#
#   make          build and run all tests (AddressSanitizer + UBSan)
#   make fixture  regenerate fixtures/remote.bin from the configurator serializer

FIRMWARE_ROOT := ../..
COMPONENTS    := $(FIRMWARE_ROOT)/components
BUILD_DIR     := build

SOURCES := \
	test_main.c \
	test_config.c \
	test_runtime.c \
	test_ir_encode.c \
	test_debounce.c \
	test_upload_protocol.c \
	$(COMPONENTS)/config/config.c \
	$(COMPONENTS)/config/config_util.c \
	$(COMPONENTS)/config/config_index.c \
	$(COMPONENTS)/config/config_pool.c \
	$(COMPONENTS)/config/config_hardware.c \
	$(COMPONENTS)/runtime/runtime.c \
	$(COMPONENTS)/runtime/power.c \
	$(COMPONENTS)/ir/ir_encode.c \
	$(COMPONENTS)/input/debounce.c \
	$(COMPONENTS)/upload/upload_protocol.c

INCLUDES := \
	-Istubs \
	-I$(COMPONENTS)/types/include \
	-I$(COMPONENTS)/config/include \
	-I$(COMPONENTS)/runtime/include \
	-I$(COMPONENTS)/ir/include \
	-I$(COMPONENTS)/input/include \
	-I$(COMPONENTS)/upload/include

CFLAGS := -std=c17 -g -O1 -Wall -Wextra -Werror -Wno-missing-field-initializers \
	-fsanitize=address,undefined -fno-omit-frame-pointer \
	-DIRIS_FIXTURE_DIRECTORY=\"$(CURDIR)/fixtures\"

.PHONY: all test fixture clean

all: test

$(BUILD_DIR)/host_tests: $(SOURCES) $(wildcard *.h) $(wildcard $(COMPONENTS)/*/include/*.h)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) $(SOURCES) -o $@

test: $(BUILD_DIR)/host_tests
	./$(BUILD_DIR)/host_tests

fixture:
	cd $(FIRMWARE_ROOT)/../configurator && npm run fixture:firmware

clean:
	rm -rf $(BUILD_DIR)
