#include <stdint.h>

volatile uint32_t result;

int main(void) {
    uint32_t value;

    __asm__ volatile (
        "movw %0, #0x5678\n\t"
        "movt %0, #0x1234"
        : "=r"(value)
    );

    result = value;
    return 0;
}
