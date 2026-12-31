#include <stdint.h>

volatile uint32_t buffer[3];
volatile uint32_t result[12];

int main(void) {
    __asm__ volatile (
        "mov r0, %[base]\n\t"
        "mov r4, %[out]\n\t"
        "movs r1, #11\n\t"
        "movs r2, #22\n\t"
        "movs r3, #33\n\t"
        "stmia.w r0, {r1, r2, r3}\n\t"
        "str r0, [r4, #0]\n\t"
        "stmia.w r0!, {r1, r2, r3}\n\t"
        "str r0, [r4, #4]\n\t"
        "movs r1, #44\n\t"
        "movs r2, #55\n\t"
        "movs r3, #66\n\t"
        "stmdb r0, {r1, r2, r3}\n\t"
        "str r0, [r4, #8]\n\t"
        "stmdb r0!, {r1, r2, r3}\n\t"
        "str r0, [r4, #12]\n\t"
        "movs r1, #0\n\t"
        "movs r2, #0\n\t"
        "movs r3, #0\n\t"
        "ldmia.w r0, {r1, r2, r3}\n\t"
        "str r0, [r4, #16]\n\t"
        "str r1, [r4, #20]\n\t"
        "ldmia.w r0!, {r1, r2, r3}\n\t"
        "str r0, [r4, #24]\n\t"
        "str r2, [r4, #28]\n\t"
        "ldmdb r0, {r1, r2, r3}\n\t"
        "str r0, [r4, #32]\n\t"
        "str r3, [r4, #36]\n\t"
        "ldmdb r0!, {r1, r2, r3}\n\t"
        "str r0, [r4, #40]\n\t"
        "str r1, [r4, #44]"
        :
        : [base] "r"(buffer), [out] "r"(result)
        : "r0", "r1", "r2", "r3", "r4", "cc", "memory"
    );

    return 0;
}
