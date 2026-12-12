#include "ImuCorrection.hpp"

#include <cstdio>
#include <cmath>

static int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "BASARISIZ %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

int main() {
    ImuCorrection::Params p;
    p.gain = 4.0f;
    p.deadbandDeg = 1.0f;

    CHECK(ImuCorrection::compute(0.0f, p) == 0.0f);
    CHECK(ImuCorrection::compute(0.9f, p) == 0.0f);
    CHECK(ImuCorrection::compute(-1.0f, p) == 0.0f);

    CHECK(ImuCorrection::compute(10.0f, p) > 0.0f);
    CHECK(ImuCorrection::compute(-10.0f, p) < 0.0f);
    CHECK(std::fabs(ImuCorrection::compute(10.0f, p) + ImuCorrection::compute(-10.0f, p)) < 1e-6f);
    CHECK(std::fabs(ImuCorrection::compute(10.0f, p) - (9.0f / 90.0f) * 4.0f) < 1e-6f);

    CHECK(ImuCorrection::compute(80.0f, p) == 1.0f);
    CHECK(ImuCorrection::compute(-80.0f, p) == -1.0f);

    p.maxCorrection = 0.5f;
    CHECK(ImuCorrection::compute(80.0f, p) == 0.5f);
    CHECK(ImuCorrection::compute(-80.0f, p) == -0.5f);
    p.maxCorrection = 1.0f;

    p.trimDeg = 5.0f;
    CHECK(ImuCorrection::compute(5.0f, p) == 0.0f);
    CHECK(ImuCorrection::compute(5.5f, p) == 0.0f);
    CHECK(ImuCorrection::compute(15.0f, p) > 0.0f);
    CHECK(ImuCorrection::compute(-5.0f, p) < 0.0f);
    p.trimDeg = 0.0f;

    p.invert = true;
    CHECK(ImuCorrection::compute(10.0f, p) < 0.0f);
    CHECK(ImuCorrection::compute(-10.0f, p) > 0.0f);

    if (failures) {
        std::fprintf(stderr, "%d test basarisiz!\n", failures);
        return 1;
    }
    std::printf("imu_correction: tum testler basarili\n");
    return 0;
}
