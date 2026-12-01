#include "test_framework.h"
#include "ir_encode.h"

static uint32_t frame_duration_without_trailing_space(const ir_frame_t *frame)
{
    uint32_t total_us = 0;

    for (uint16_t pulse_index = 0; pulse_index < frame->pulse_count; pulse_index++) {
        total_us += frame->pulses[pulse_index].mark_us;

        if (pulse_index + 1 < frame->pulse_count) {
            total_us += frame->pulses[pulse_index].space_us;
        }
    }

    return total_us;
}

static void test_nec_frame(void)
{
    ir_frame_t frame;
    REQUIRE(ir_encode(IR_PROTOCOL_NEC, 0x7E817E81, false, false, &frame) == ESP_OK);

    EXPECT_EQ(38000, frame.carrier_hz);
    EXPECT_EQ(34, frame.pulse_count);  // header + 32 bits + stop
    EXPECT_EQ(9000, frame.pulses[0].mark_us);
    EXPECT_EQ(4500, frame.pulses[0].space_us);

    // MSB first: 0x7E = 0111 1110
    EXPECT_EQ(560, frame.pulses[1].space_us);
    EXPECT_EQ(1690, frame.pulses[2].space_us);
    EXPECT_EQ(1690, frame.pulses[7].space_us);
    EXPECT_EQ(560, frame.pulses[8].space_us);

    EXPECT_EQ(560, frame.pulses[33].mark_us);
    EXPECT_TRUE(frame.pulses[33].space_us > 0);
}

static void test_nec_repeat_frame(void)
{
    ir_frame_t frame;
    REQUIRE(ir_encode(IR_PROTOCOL_NEC, 0x7E817E81, true, false, &frame) == ESP_OK);

    EXPECT_EQ(2, frame.pulse_count);
    EXPECT_EQ(9000, frame.pulses[0].mark_us);
    EXPECT_EQ(2250, frame.pulses[0].space_us);
    EXPECT_EQ(560, frame.pulses[1].mark_us);
}

static void test_samsung_frame(void)
{
    ir_frame_t frame;
    REQUIRE(ir_encode(IR_PROTOCOL_SAMSUNG, 0xE0E040BF, true, false, &frame) == ESP_OK);

    // Samsung has no short repeat frame; holding resends the full code.
    EXPECT_EQ(34, frame.pulse_count);
    EXPECT_EQ(4500, frame.pulses[0].mark_us);
    EXPECT_EQ(1690, frame.pulses[1].space_us);  // 0xE0 starts with a 1 bit
}

static void test_sony_frames(void)
{
    ir_frame_t frame;
    REQUIRE(ir_encode(IR_PROTOCOL_SONY, 0xA90, false, false, &frame) == ESP_OK);

    EXPECT_EQ(40000, frame.carrier_hz);
    EXPECT_EQ(3, frame.frame_count);
    EXPECT_EQ(13, frame.pulse_count);  // header + 12 bits
    EXPECT_EQ(2400, frame.pulses[0].mark_us);
    EXPECT_EQ(1200, frame.pulses[1].mark_us);  // 0xA90 = 1010 1001 0000
    EXPECT_EQ(600, frame.pulses[2].mark_us);

    REQUIRE(ir_encode(IR_PROTOCOL_SONY, 0x5A91, false, false, &frame) == ESP_OK);
    EXPECT_EQ(16, frame.pulse_count);  // inferred 15 bits

    REQUIRE(ir_encode(IR_PROTOCOL_SONY, (20ULL << 56) | 0x00A90, false, false, &frame) == ESP_OK);
    EXPECT_EQ(21, frame.pulse_count);  // explicit 20 bits despite small value
}

static void test_rc5_manchester(void)
{
    ir_frame_t frame;
    // Address 0, command 12: bits 1 1 0 00000 001100
    REQUIRE(ir_encode(IR_PROTOCOL_RC5, 12, false, false, &frame) == ESP_OK);

    EXPECT_EQ(36000, frame.carrier_hz);
    // 14 bits = 28 half-bits. The leading idle half of S1 is dropped, and the
    // final '0' bit ends in a space, which becomes the trailing space.
    EXPECT_EQ(26 * 889, frame_duration_without_trailing_space(&frame));

    // S1 '1' → mark; S2 '1' → space + mark; toggle '0' → mark + space.
    // S2's mark merges with the toggle's leading mark into a double mark.
    EXPECT_EQ(889, frame.pulses[0].mark_us);
    EXPECT_EQ(889, frame.pulses[0].space_us);
    EXPECT_EQ(1778, frame.pulses[1].mark_us);

    ir_frame_t toggled;
    REQUIRE(ir_encode(IR_PROTOCOL_RC5, 12, false, true, &toggled) == ESP_OK);
    EXPECT_TRUE(memcmp(frame.pulses, toggled.pulses, sizeof(frame.pulses)) != 0);
}

static void test_every_pulse_is_positive(void)
{
    const uint8_t protocols[] = { IR_PROTOCOL_NEC, IR_PROTOCOL_SAMSUNG, IR_PROTOCOL_SONY, IR_PROTOCOL_RC5 };
    const uint64_t codes[]    = { 0, 0xFFFFFFFF, 0xAAAAAAAA, 0x1FFF, 0x55555555 };

    for (size_t protocol_index = 0; protocol_index < sizeof(protocols); protocol_index++) {
        for (size_t code_index = 0; code_index < sizeof(codes) / sizeof(codes[0]); code_index++) {
            ir_frame_t frame;
            REQUIRE(ir_encode(protocols[protocol_index], codes[code_index], false, true, &frame) == ESP_OK);

            for (uint16_t pulse_index = 0; pulse_index < frame.pulse_count; pulse_index++) {
                EXPECT_TRUE(frame.pulses[pulse_index].mark_us > 0);
                EXPECT_TRUE(frame.pulses[pulse_index].space_us > 0);
            }
        }
    }
}

static void test_raw_is_not_supported(void)
{
    ir_frame_t frame;
    EXPECT_EQ(ESP_ERR_NOT_SUPPORTED, ir_encode(IR_PROTOCOL_RAW, 0, false, false, &frame));
    EXPECT_EQ(ESP_ERR_NOT_SUPPORTED, ir_encode(0x42, 0, false, false, &frame));
}

void run_ir_encode_tests(void)
{
    RUN_TEST(test_nec_frame);
    RUN_TEST(test_nec_repeat_frame);
    RUN_TEST(test_samsung_frame);
    RUN_TEST(test_sony_frames);
    RUN_TEST(test_rc5_manchester);
    RUN_TEST(test_every_pulse_is_positive);
    RUN_TEST(test_raw_is_not_supported);
}
