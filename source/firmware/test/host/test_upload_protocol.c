#include "test_framework.h"
#include "upload_protocol.h"

static void test_parses_ping(void)
{
    upload_command_t command;

    EXPECT_TRUE(upload_parse_command("IRIS PING", &command));
    EXPECT_EQ(UPLOAD_COMMAND_PING, command.type);
}

static void test_parses_put(void)
{
    upload_command_t command;

    EXPECT_TRUE(upload_parse_command("IRIS PUT 1234 deadBEEF", &command));
    EXPECT_EQ(UPLOAD_COMMAND_PUT, command.type);
    EXPECT_EQ(1234, command.byte_length);
    EXPECT_EQ(0xDEADBEEF, command.crc32);
}

static void test_rejects_malformed(void)
{
    upload_command_t command;

    EXPECT_TRUE(!upload_parse_command("I (123) main: hello", &command));
    EXPECT_TRUE(upload_parse_command("IRIS PUT 12", &command));
    EXPECT_EQ(UPLOAD_COMMAND_INVALID, command.type);
    EXPECT_TRUE(upload_parse_command("IRIS PUT 0 00000000", &command));
    EXPECT_EQ(UPLOAD_COMMAND_INVALID, command.type);
    EXPECT_TRUE(upload_parse_command("IRIS PUT 12 abc trailing", &command));
    EXPECT_EQ(UPLOAD_COMMAND_INVALID, command.type);
    EXPECT_TRUE(upload_parse_command("IRIS REBOOT", &command));
    EXPECT_EQ(UPLOAD_COMMAND_INVALID, command.type);
}

static void test_crc32_matches_zlib(void)
{
    const char *text = "123456789";

    EXPECT_EQ(0xCBF43926u, upload_crc32_update(0, (const uint8_t *)text, 9));

    // Incremental updates must give the same result as a single pass.
    uint32_t crc = upload_crc32_update(0, (const uint8_t *)text, 4);
    crc = upload_crc32_update(crc, (const uint8_t *)text + 4, 5);
    EXPECT_EQ(0xCBF43926u, crc);
}

static void test_line_buffer(void)
{
    upload_line_buffer_t buffer = {0};
    const char *input = "IRIS PING\r\n";
    int line_count = 0;

    for (const char *character = input; *character; character++) {
        if (upload_line_buffer_push(&buffer, (uint8_t)*character)) {
            line_count++;
            EXPECT_STR_EQ("IRIS PING", buffer.text);
        }
    }

    EXPECT_EQ(1, line_count);

    // An over-long line is dropped entirely, and the next line parses cleanly.
    for (int byte_index = 0; byte_index < 200; byte_index++) {
        EXPECT_TRUE(!upload_line_buffer_push(&buffer, 'x'));
    }

    EXPECT_TRUE(!upload_line_buffer_push(&buffer, '\n'));

    for (const char *character = input; *character; character++) {
        if (upload_line_buffer_push(&buffer, (uint8_t)*character)) {
            EXPECT_STR_EQ("IRIS PING", buffer.text);
        }
    }
}

void run_upload_protocol_tests(void)
{
    RUN_TEST(test_parses_ping);
    RUN_TEST(test_parses_put);
    RUN_TEST(test_rejects_malformed);
    RUN_TEST(test_crc32_matches_zlib);
    RUN_TEST(test_line_buffer);
}
