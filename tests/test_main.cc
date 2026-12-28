#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

#include "test_framework.h"

// Shared state (single definition, declared in test_framework.h).
std::vector<TestCase> &test_registry(void) {
    static std::vector<TestCase> cases;
    return cases;
}

int &test_failures(void) {
    static int failures = 0;
    return failures;
}

// Runs all registered test cases and returns non-zero on failure.
int main(void) {
    int failures = 0;

    for (size_t i = 0; i < test_registry().size(); ++i) {
        TestCase &tc = test_registry()[i];
        int before = test_failures();
        printf("[ RUN      ] %s\n", tc.name);
        tc.fn();
        int after = test_failures();
        if (after == before) {
            printf("[       OK ] %s\n", tc.name);
        } else {
            printf("[  FAILED  ] %s\n", tc.name);
            failures++;
        }
    }

    printf("\n%zu test(s) run, %d test(s) failed.\n", test_registry().size(),
           failures);
    return failures == 0 ? 0 : 1;
}
