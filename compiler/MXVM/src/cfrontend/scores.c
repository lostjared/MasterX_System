using cstd;

int main(void) {
    uint64_t file = cstd_fopen("scores.txt", "w");
    if (!file || cstd_fprintf(file, "%d\t%s\n", 23, "Ada A-1") != 11)
        return 1;
    if (cstd_fflush(file) || cstd_ferror(file) || cstd_fclose(file))
        return 2;

    char record[64], name[17];
    int points;
    file = cstd_fopen("scores.txt", "r");
    if (!file || !cstd_fgets(record, sizeof record, file))
        return 3;
    if (cstd_sscanf(record, "%d %16[A-Za-z0-9 _-]", &points, name) != 2)
        return 4;
    if (cstd_fgets(record, sizeof record, file) || !cstd_feof(file) || cstd_fclose(file))
        return 5;
    cstd_printf("%s scored %d\n", name, points);
    return 0;
}
