#include "rmec_mecanum.h"
#include <float.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static bool rejected(rmec_mecanum_geometry_t geometry, float x, float y, float yaw, int16_t limit)
{
    int16_t rpm[4] = {7, -8, 9, -10};
    return !rmec_mecanum_inverse(geometry, x, y, yaw, limit, rpm) &&
           rpm[0] == 0 && rpm[1] == 0 && rpm[2] == 0 && rpm[3] == 0;
}

int main(void)
{
    const rmec_mecanum_geometry_t geometry = {0.10f, 0.18f, 0.22f, 2.0f};
    int16_t rpm[4];
    CHECK(rmec_mecanum_inverse(geometry, 1, 0, 0, 500, rpm));
    CHECK(rpm[0] == 190 && rpm[1] == 190 && rpm[2] == 190 && rpm[3] == 190);
    CHECK(rmec_mecanum_inverse(geometry, 0, 1, 0, 500, rpm));
    CHECK(rpm[0] == -190 && rpm[1] == 190 && rpm[2] == 190 && rpm[3] == -190);
    CHECK(rmec_mecanum_inverse(geometry, 0, 0, 1, 500, rpm));
    CHECK(rpm[0] == -76 && rpm[1] == 76 && rpm[2] == -76 && rpm[3] == 76);
    CHECK(rmec_mecanum_inverse(geometry, 1.4f, 0.5f, 1, 100, rpm));
    CHECK(rpm[0] == 21 && rpm[1] >= 99 && rpm[1] <= 100 && rpm[2] == 65 && rpm[3] == 56);
    CHECK(rmec_mecanum_inverse(geometry, -2, 0, 0, 500, rpm));
    CHECK(rpm[0] == -381 && rpm[1] == -381 && rpm[2] == -381 && rpm[3] == -381);
    CHECK(rmec_mecanum_inverse(geometry, 0, 0, 0, 500, rpm));
    CHECK(rpm[0] == 0 && rpm[1] == 0 && rpm[2] == 0 && rpm[3] == 0);

    CHECK(rejected(geometry, 1, 0, 0, 0));
    CHECK(rejected(geometry, 1, 0, 0, -1));
    CHECK(rejected(geometry, NAN, 0, 0, 100));
    CHECK(rejected(geometry, 0, INFINITY, 0, 100));
    CHECK(rejected(geometry, 0, 0, NAN, 100));
    CHECK(rejected(geometry, FLT_MAX, FLT_MAX, 0, 100));
    const rmec_mecanum_geometry_t invalid[] = {
        {0, 1, 1, 2}, {-1, 1, 1, -2}, {1, -1, 2, 1}, {1, 1, 0, 2},
        {1, 1, 1, 0}, {1, NAN, 1, 2}, {1, 1, INFINITY, 2}, {1, 1, 1, FLT_MAX},
    };
    for (unsigned int i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        CHECK(rejected(invalid[i], 1, 0, 1, 100));
    }
    return 0;
}
