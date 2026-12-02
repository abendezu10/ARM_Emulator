#include <stdint.h>

volatile uint8_t result;

int main(void) {
    uint8_t a = 0x40;

    a += 2;
    result = a;

    return 0;
}
