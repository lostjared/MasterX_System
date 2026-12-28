struct Sample {
    int value;
    int enabled;
};

int factorial(int n) {
    return n < 2 ? 1 : n * factorial(n - 1);
}

int main(void) {
    struct Sample samples[] = {{2, 1}, {3, 0}, {4, 1}};
    int total = 0;
    for (int i = 0; i < 3; ++i) {
        if (!samples[i].enabled)
            continue;
        total += factorial(samples[i].value);
    }
    lsprintf("total=%d, average=%.1f\n", total, (double)total / 2);
    return total == 26 ? 0 : 1;
}
