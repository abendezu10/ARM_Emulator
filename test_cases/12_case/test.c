#include <stdint.h>

volatile uint32_t result[2];

int main(void) {
    uint32_t a;
    uint32_t shifted;

    __asm__ volatile (
        "movs %0, #1\n\t"
        "lsls %0, %0, #31\n\t"
        "adds %0, #8"
        : "=l"(a) : : "cc"
    );

    __asm__ volatile ("lsrs %0, %1, #2" : "=l"(shifted) : "l"(a) : "cc");
    result[0] = shifted;

    __asm__ volatile ("asrs %0, %1, #2" : "=l"(shifted) : "l"(a) : "cc");
    result[1] = shifted;

    return 0;
}
