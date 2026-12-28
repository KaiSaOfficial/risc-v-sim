#include "./inc/freestanding.h"
#include "./inc/printf.h"

void start_kernel(void) {
    /* User code begin */
    printf("Find Prime\n");

    int count = 1; // counter used to print 10 numbers per line
    printf("2 ");  // 2 is the only even prime, print it first

    for (uint16_t num = 3; num <= 100; num += 2) { // only check odd numbers
        uint8_t is_prime = 1;

        // check whether num is prime: only divisors up to sqrt(num) are needed
        for (uint16_t divisor = 3; divisor * divisor <= num; divisor += 2) {
            if (num % divisor == 0) {
                is_prime = 0;
                break;
            }
        }

        if (is_prime) {
            printf("%d ", num);
            count++;
            // newline after every 10 numbers
            if (count % 10 == 0) {
                printf("\n");
            }
        }
    }

    // newline if the last line has fewer than 10 numbers
    if (count % 10 != 0) {
        printf("\n");
    }
    asm volatile("ebreak");

    /* User code end */
    while (1) {
    }; // stop here!
}