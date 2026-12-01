#ifndef RA04_CAN_CHECK_H
#define RA04_CAN_CHECK_H

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(EXIT_FAILURE); } \
} while (0)

#endif
