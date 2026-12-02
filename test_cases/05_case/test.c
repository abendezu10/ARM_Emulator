volatile int result;

int add(int a, int b) {
    return a + b;
}

int main(void) {
    result = add(3, 5);
    return 0;
}
