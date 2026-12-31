#include <stdint.h>

volatile uint32_t result[4];

int main(void) {
    __asm__ volatile (
        "ldr r0, 1f\n\t"
        "movs r1, #1\n\t"
        "adds r0, r0, r1\n\t"
        "str r0, [%[out], #0]\n\t"
        "ldr r0, 2f\n\t"
        "movs r1, #1\n\t"
        "adds r0, r0, r1\n\t"
        "str r0, [%[out], #4]\n\t"
        "movs r0, #3\n\t"
        "movs r1, #8\n\t"
        "subs r0, r0, r1\n\t"
        "str r0, [%[out], #8]\n\t"
        "ldr r0, 3f\n\t"
        "movs r1, #1\n\t"
        "subs r0, r0, r1\n\t"
        "str r0, [%[out], #12]\n\t"
        "b 4f\n\t"
        ".balign 4\n\t"
        "1: .word 0x7fffffff\n\t"
        "2: .word 0xffffffff\n\t"
        "3: .word 0x80000000\n\t"
        "4:"
        :
        : [out] "l"(result)
        : "r0", "r1", "cc", "memory"
    );

    return 0;
}
