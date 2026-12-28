#ifndef __TEST_FRAMEWORK_H__
#define __TEST_FRAMEWORK_H__

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Minimal zero-dependency test framework.
struct TestCase {
    const char *name;
    void (*fn)(void);
};

std::vector<TestCase> &test_registry(void);
int &test_failures(void);

#define TEST(name)                                                \
    static void test_##name(void);                                \
    static struct TestReg_##name {                                \
        TestReg_##name(void) {                                    \
            test_registry().push_back({#name, test_##name});      \
        }                                                         \
    } test_reg_##name;                                            \
    static void test_##name(void)

#define EXPECT_EQ(actual, expected)                                          \
    do {                                                                     \
        uint64_t __a = (uint64_t)(actual);                                   \
        uint64_t __e = (uint64_t)(expected);                                 \
        if (__a != __e) {                                                    \
            printf("    %s:%d: EXPECT_EQ failed: %s = 0x%llx, expected "     \
                   "0x%llx\n",                                               \
                   __FILE__, __LINE__, #actual, (unsigned long long)__a,     \
                   (unsigned long long)__e);                                 \
            ++test_failures();                                               \
        }                                                                    \
    } while (0)

#define EXPECT_TRUE(cond)                                          \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("    %s:%d: EXPECT_TRUE failed: %s\n", __FILE__, \
                   __LINE__, #cond);                               \
            ++test_failures();                                     \
        }                                                          \
    } while (0)

#endif //__TEST_FRAMEWORK_H__
