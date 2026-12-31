#include <stdint.h>

/* STM32F401: GPIOA clock, mode, and atomic output set/reset. */
#define RCC_AHB1ENR (*(volatile uint32_t *)0x40023830U)
#define GPIOA_MODER (*(volatile uint32_t *)0x40020000U)
#define GPIOA_BSRR  (*(volatile uint32_t *)0x40020018U)

volatile uint32_t result;

static void delay(void) {
    for (volatile uint32_t i = 0; i < 8; i++) {
    }
}

int main(void) {
    RCC_AHB1ENR |= 1U;
    (void)RCC_AHB1ENR;
    GPIOA_MODER = (GPIOA_MODER & ~(3U << 10)) | (1U << 10);

    for (uint32_t i = 0; i < 3; i++) {
        GPIOA_BSRR = 0x00000020U;
        delay();
        GPIOA_BSRR = 0x00200000U;
        delay();
        result += 1;
    }

    return 0;
}
