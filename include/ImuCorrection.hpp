#ifndef IMUCORRECTION_H
#define IMUCORRECTION_H

#include <algorithm>
#include <cmath>

namespace ImuCorrection {

struct Params {
    float gain = 4.0f;
    float deadbandDeg = 1.0f;
    float trimDeg = 0.0f;
    bool invert = false;
    float maxCorrection = 1.0f;
};

inline float compute(float angleDeg, const Params &p) {
    float a = angleDeg - p.trimDeg;
    if (std::fabs(a) <= p.deadbandDeg) return 0.0f;
    a -= std::copysign(p.deadbandDeg, a);
    if (p.invert) a = -a;
    const float limit = std::clamp(p.maxCorrection, 0.0f, 1.0f);
    return std::clamp((a / 90.0f) * p.gain, -limit, limit);
}

}

#endif // IMUCORRECTION_H
