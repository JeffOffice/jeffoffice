// A stand-in for a real program, for the launcher's tests: it prints what it was started with and ends with the status in its first argument.
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    printf("REAL RAN");
    for (int i = 1; i < argc; ++i) printf(" [%s]", argv[i]);
    printf("\n");
    return argc > 1 ? atoi(argv[1]) : 0;
}
