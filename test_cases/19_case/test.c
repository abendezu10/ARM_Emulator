#include <stdint.h>

/* STM32F401 GPIOA; assumes the emulator allows GPIO access (or its clock is enabled). */
#define GPIOA_MODER (*(volatile uint32_t *)0x40020000U)
#define GPIOA_ODR   (*(volatile uint32_t *)0x40020014U)
#define GPIOA_BSRR  (*(volatile uint32_t *)0x40020018U)

volatile uint32_t result[2];

int main(void) {
    GPIOA_MODER = 0x00000400U; /* PA5 output, isolated emulator test */
    GPIOA_BSRR = 0x00000020U;  /* Set PA5 */
    result[0] = GPIOA_ODR & 0x20U;

    GPIOA_BSRR = 0x00200000U;  /* Reset PA5 */
    result[1] = GPIOA_ODR & 0x20U;

    return 0;
}
