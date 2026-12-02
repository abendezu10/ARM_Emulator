volatile int result;

int main(void) {
    int arr[3] = {2, 4, 6};
    int sum = 0;

    for (int i = 0; i < 3; i++) {
        sum += arr[i];
    }

    result = sum;
    return 0;
}
