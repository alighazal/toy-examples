#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* Print the current program break: sbrk(0) returns the current break
 * without moving it. */
static void print_break(const char *label) {
    printf("%-20s program break = %p\n", label, sbrk(0));
}

int main(void) {
    print_break("before malloc:");

    size_t size = 1024;
    void *p = malloc(size);
    if (p == NULL) {
        perror("malloc");
        return EXIT_FAILURE;
    }
    printf("malloc(%zu) returned %p\n", size, p);

    print_break("after malloc:");

    free(p);
    return EXIT_SUCCESS;
}
