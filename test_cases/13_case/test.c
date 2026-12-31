#include <stdint.h>

volatile uint32_t result;

int main(void) {
    uint32_t a = 7;
    uint32_t b = 9;

    __asm__ volatile ("muls %0, %1, %0" : "+l"(a) : "l"(b) : "cc");
    result = a;
    return 0;
}
