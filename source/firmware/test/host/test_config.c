#include "test_framework.h"
#include "config.h"
#include <stdlib.h>

// Values asserted here mirror source/configurator/scripts/firmware-config.fixture.ts.

static uint8_t *fixture_bytes  = NULL;
static size_t   fixture_length = 0;

static void load_fixture(void)
{
    FILE *file = fopen(IRIS_FIXTURE_DIRECTORY "/remote.bin", "rb");

    if (!file) {
        fprintf(stderr, "cannot open fixture; run `npm run fixture:firmware` in source/configurator\n");
        exit(2);
    }

    fseek(file, 0, SEEK_END);
    fixture_length = (size_t)ftell(file);
    fseek(file, 0, SEEK_SET);
    fixture_bytes = malloc(fixture_length);
    size_t bytes_read = fread(fixture_bytes, 1, fixture_length, file);
    fclose(file);

    if (bytes_read != fixture_length) {
        exit(2);
    }
}

static void test_loads_states(void)
{
    iris_config_t *config = NULL;
    REQUIRE(iris_config_load_buffer(fixture_bytes, fixture_length, &config) == ESP_OK);

    const iris_state_t *root = iris_config_get_root_state(config);
    REQUIRE(root != NULL);
    EXPECT_EQ(0, root->id);
    EXPECT_STR_EQ("Home", root->name);
    EXPECT_EQ(IRIS_STATE_ROOT, root->state_type);
    EXPECT_EQ(3, root->screen_button_count);
    EXPECT_STR_EQ("Watch TV", root->screen_buttons[0].label);
    EXPECT_EQ(IRIS_ASSIGN_ACTION, root->screen_buttons[0].assignment_type);
    EXPECT_EQ(IRIS_SYSTEM_DEVICE_ID, root->screen_buttons[0].action.device_id);
    EXPECT_EQ(IRIS_SYS_FN_NAVIGATE, root->screen_buttons[0].action.function_id);
    EXPECT_EQ(1, root->screen_buttons[0].action.data);
    EXPECT_EQ(IRIS_ASSIGN_UNASSIGNED, root->screen_buttons[2].assignment_type);

    const iris_state_t *watch_tv = iris_config_get_state(config, 1);
    REQUIRE(watch_tv != NULL);
    EXPECT_EQ(IRIS_STATE_PERSISTENT, watch_tv->state_type);
    EXPECT_EQ(1, watch_tv->on_activate);
    EXPECT_EQ(IRIS_NO_ID, watch_tv->on_deactivate);
    EXPECT_EQ(2, watch_tv->active_device_count);
    EXPECT_EQ(0, watch_tv->active_devices[0]);
    EXPECT_EQ(1, watch_tv->active_devices[1]);
    EXPECT_EQ(2, watch_tv->physical_button_count);
    EXPECT_EQ(IRIS_BUTTON_VOL_UP, watch_tv->physical_buttons[0].button_code);
    EXPECT_EQ(IRIS_ASSIGN_ACTION, watch_tv->physical_buttons[0].assignment_type);
    EXPECT_EQ(12, watch_tv->physical_buttons[0].action.function_id);
    EXPECT_EQ(IRIS_BUTTON_POWER, watch_tv->physical_buttons[1].button_code);
    EXPECT_EQ(IRIS_ASSIGN_SEQUENCE, watch_tv->physical_buttons[1].assignment_type);
    EXPECT_EQ(0, watch_tv->physical_buttons[1].sequence_id);

    const iris_state_t *menu = iris_config_get_state(config, 2);
    REQUIRE(menu != NULL);
    EXPECT_EQ(IRIS_STATE_EPHEMERAL, menu->state_type);
    EXPECT_TRUE(menu->button_fallback);

    EXPECT_TRUE(iris_config_get_state(config, 99) == NULL);

    iris_config_free(config);
}

static void test_loads_devices_and_functions(void)
{
    iris_config_t *config = NULL;
    REQUIRE(iris_config_load_buffer(fixture_bytes, fixture_length, &config) == ESP_OK);

    EXPECT_EQ(3, iris_config_get_device_count(config));

    const iris_device_t *television = iris_config_get_device(config, 0);
    REQUIRE(television != NULL);
    EXPECT_STR_EQ("Samsung TV", television->name);
    EXPECT_EQ(IRIS_POWER_MODE_TOGGLE, television->power_mode);
    EXPECT_EQ(0, television->power_on_function_id);

    const iris_device_t *receiver = iris_config_get_device(config, 1);
    REQUIRE(receiver != NULL);
    EXPECT_EQ(IRIS_POWER_MODE_DISCRETE, receiver->power_mode);
    EXPECT_EQ(10, receiver->power_on_function_id);
    EXPECT_EQ(11, receiver->power_off_function_id);

    const iris_function_t *television_power = iris_config_get_function(config, 0);
    REQUIRE(television_power != NULL);
    EXPECT_STR_EQ("Power", television_power->name);
    EXPECT_EQ(IRIS_DEVICE_TYPE_IR, television_power->device_type);
    EXPECT_EQ(0x04, television_power->data.ir.protocol);
    EXPECT_EQ(0xE0E040BFULL, television_power->data.ir.code);

    const iris_function_t *scene = iris_config_get_function(config, 20);
    REQUIRE(scene != NULL);
    EXPECT_EQ(IRIS_DEVICE_TYPE_REST, scene->device_type);
    EXPECT_EQ(0x02, scene->data.rest.method);
    EXPECT_STR_EQ("http://hub.local/scene", scene->data.rest.url);
    EXPECT_STR_EQ("{\"on\":true}", scene->data.rest.body);

    iris_config_free(config);
}

static void test_loads_sequences_with_delay(void)
{
    iris_config_t *config = NULL;
    REQUIRE(iris_config_load_buffer(fixture_bytes, fixture_length, &config) == ESP_OK);

    const iris_sequence_t *all_off = iris_config_get_sequence(config, 0);
    REQUIRE(all_off != NULL);
    EXPECT_EQ(250, all_off->delay_ms);
    EXPECT_EQ(2, all_off->action_count);
    EXPECT_EQ(IRIS_SYS_FN_POWER_OFF_ACTIVE, all_off->actions[0].function_id);

    const iris_sequence_t *startup = iris_config_get_sequence(config, 1);
    REQUIRE(startup != NULL);
    EXPECT_EQ(400, startup->delay_ms);
    EXPECT_EQ(1500, startup->actions[0].data);

    iris_config_free(config);
}

static void test_loads_hardware(void)
{
    iris_config_t *config = NULL;
    REQUIRE(iris_config_load_buffer(fixture_bytes, fixture_length, &config) == ESP_OK);

    const iris_hardware_t *hardware = iris_config_get_hardware(config);
    REQUIRE(hardware != NULL);
    EXPECT_EQ(2, hardware->mux_count);
    EXPECT_TRUE(!hardware->active_high);
    EXPECT_EQ(IRIS_BUTTON_POWER, hardware->button_codes[0x00]);
    EXPECT_EQ(IRIS_BUTTON_VOL_UP, hardware->button_codes[0x0F]);
    EXPECT_EQ(IRIS_BUTTON_MENU_DOWN, hardware->button_codes[IRIS_INPUT_ADDRESS_ENCODER_CW]);
    EXPECT_EQ(IRIS_BUTTON_NONE, hardware->button_codes[0x01]);

    iris_config_free(config);
}

static void test_rejects_bad_magic_and_version(void)
{
    uint8_t *copy = malloc(fixture_length);
    memcpy(copy, fixture_bytes, fixture_length);
    iris_config_t *config = NULL;

    copy[0] = 'X';
    EXPECT_EQ(ESP_ERR_INVALID_ARG, iris_config_load_buffer(copy, fixture_length, &config));

    copy[0] = 'I';
    copy[4] = 0x05;
    EXPECT_EQ(ESP_ERR_INVALID_VERSION, iris_config_load_buffer(copy, fixture_length, &config));

    free(copy);
}

// Every truncation of a valid file must fail cleanly — no crash, no leak
// (AddressSanitizer checks both) — because uploads come from outside the device.
static void test_rejects_every_truncation(void)
{
    int accepted_count = 0;

    for (size_t truncated_length = 0; truncated_length < fixture_length; truncated_length++) {
        uint8_t *copy = malloc(truncated_length > 0 ? truncated_length : 1);
        memcpy(copy, fixture_bytes, truncated_length);
        iris_config_t *config = NULL;

        if (iris_config_load_buffer(copy, truncated_length, &config) == ESP_OK) {
            accepted_count++;
            iris_config_free(config);
        }

        free(copy);
    }

    // Only the trailing configurator metadata may be cut without the firmware noticing.
    EXPECT_TRUE(accepted_count < 200);
}

// Flipping bytes must never crash the parser either.
static void test_survives_corruption(void)
{
    for (size_t byte_index = 0; byte_index < fixture_length; byte_index++) {
        uint8_t *copy = malloc(fixture_length);
        memcpy(copy, fixture_bytes, fixture_length);
        copy[byte_index] ^= 0xFF;
        iris_config_t *config = NULL;

        if (iris_config_load_buffer(copy, fixture_length, &config) == ESP_OK) {
            iris_config_free(config);
        }

        free(copy);
    }

    EXPECT_TRUE(true);
}

void run_config_tests(void)
{
    load_fixture();

    RUN_TEST(test_loads_states);
    RUN_TEST(test_loads_devices_and_functions);
    RUN_TEST(test_loads_sequences_with_delay);
    RUN_TEST(test_loads_hardware);
    RUN_TEST(test_rejects_bad_magic_and_version);
    RUN_TEST(test_rejects_every_truncation);
    RUN_TEST(test_survives_corruption);

    free(fixture_bytes);
}
