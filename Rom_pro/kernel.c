#include "./inc/freestanding.h"
#include "./inc/printf.h"

void start_kernel(void) {
    /* User code begin */
    printf("Find Prime\n");

    int count = 1; // 计数器，用于每行打印10个数字
    printf("2 ");  // 2是唯一的偶数质数，先打印出来

    for (uint16_t num = 3; num <= 100; num += 2) { // 只检查奇数
        uint8_t is_prime = 1;

        // 检查num是否为质数：只需检查到平方根
        for (uint16_t divisor = 3; divisor * divisor <= num; divisor += 2) {
            if (num % divisor == 0) {
                is_prime = 0;
                break;
            }
        }

        if (is_prime) {
            printf("%d ", num);
            count++;
            // 每行打印10个数字后换行
            if (count % 10 == 0) {
                printf("\n");
            }
        }
    }

    // 如果最后一行不足10个，换行
    if (count % 10 != 0) {
        printf("\n");
    }
    asm volatile("ebreak");

    /* User code end */
    while (1) {
    }; // stop here!
}