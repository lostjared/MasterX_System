using std;
using string;

int main(int argc, char **argv) {
    const char *name = argc > 1 ? argv[1] : "MXVM";
    char *count = inttostr(strlen(name));
    if (!count)
        return 1;
    lsprintf("%s has %s bytes, sqrt(81) = %.1f\n", name, count, sqrt(81.0));
    free(count);
    return 0;
}
