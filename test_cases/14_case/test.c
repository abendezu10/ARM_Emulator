#include <stdint.h>

volatile uint16_t buffer[2];
volatile uint32_t result[2];

int main(void) {
    __asm__ volatile (
        "mov r1, %[base]\n\t"
        "mov r2, %[out]\n\t"
        "movs r0, #0xAB\n\t"
        "lsls r0, r0, #8\n\t"
        "adds r0, #0xCD\n\t"
        "strh r0, [r1, #0]\n\t"
        "movs r0, #0x12\n\t"
        "lsls r0, r0, #8\n\t"
        "adds r0, #0x34\n\t"
        "strh r0, [r1, #2]\n\t"
        "ldrh r0, [r1, #0]\n\t"
        "str r0, [r2, #0]\n\t"
        "ldrh r0, [r1, #2]\n\t"
        "str r0, [r2, #4]"
        :
        : [base] "l"(buffer), [out] "l"(result)
        : "r0", "r1", "r2", "cc", "memory"
    );

    return 0;
}
