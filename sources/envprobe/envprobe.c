#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    const char *name = argc > 1 ? argv[1] : "EXAMPLE";
    const char *value = getenv(name);

    if (value == NULL) {
        printf("%s is unset\n", name);
        return 1;
    }

    printf("%s=%s\n", name, value);
    return 0;
}
