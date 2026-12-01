#include "test_framework.h"

int test_failure_count   = 0;
int test_assertion_count = 0;

int main(void)
{
    run_config_tests();
    run_runtime_tests();
    run_ir_encode_tests();
    run_debounce_tests();
    run_upload_protocol_tests();

    fprintf(stderr, "\n%d assertions, %d failures\n", test_assertion_count, test_failure_count);

    return test_failure_count == 0 ? 0 : 1;
}
