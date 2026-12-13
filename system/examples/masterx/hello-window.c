int main(void) {
    int window = mx_window_create(mx_dimension_current(), "Hello from ls-C", 160, 120, 390, 138);
    mx_label_create(window, "This window stays open after the script returns.", 16, 18);
    return 0;
}
