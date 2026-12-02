volatile int result;

int double_value(int x) {
    return x * 2;
}

int calculate(int x) {
    return double_value(x) + 1;
}

int main(void) {
    result = calculate(5);

    return 0;
}
