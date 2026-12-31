#include <stdint.h>

volatile uint32_t initialized = 0x12345678;
volatile uint32_t zero_initialized;
volatile uint32_t result[2];

int main(void) {
    result[0] = initialized;
    result[1] = zero_initialized;
    return 0;
}
