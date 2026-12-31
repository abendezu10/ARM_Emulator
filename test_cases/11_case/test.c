#include <stdint.h>

volatile uint32_t result[3];

int main(void) {
    uint32_t a = 0xF0;
    uint32_t mask = 0x3C;

    __asm__ volatile ("ands %0, %1" : "+l"(a) : "l"(mask) : "cc");
    result[0] = a;

    mask = 0x10;
    __asm__ volatile ("bics %0, %1" : "+l"(a) : "l"(mask) : "cc");
    result[1] = a;

    mask = 0x05;
    __asm__ volatile ("eors %0, %1" : "+l"(a) : "l"(mask) : "cc");
    result[2] = a;

    return 0;
}
