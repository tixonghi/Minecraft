#include "trigger_logic.hpp"
#include <algorithm>
#include <cmath>

namespace leon {
double TriggerRayDistance(AimVector eye, AimVector direction, AimBounds bounds, double reach) {
    double first = 0, last = reach;
    const double origin[]{eye.x, eye.y, eye.z};
    const double ray[]{direction.x, direction.y, direction.z};
    const double low[]{bounds.minimum.x, bounds.minimum.y, bounds.minimum.z};
    const double high[]{bounds.maximum.x, bounds.maximum.y, bounds.maximum.z};
    for (unsigned axis = 0; axis < 3; ++axis) {
        if (std::abs(ray[axis]) < 1e-10) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis])
                return -1;
            continue;
        }
        double near = (low[axis] - origin[axis]) / ray[axis];
        double far = (high[axis] - origin[axis]) / ray[axis];
        if (near > far)
            std::swap(near, far);
        first = std::max(first, near);
        last = std::min(last, far);
        if (first > last)
            return -1;
    }
    return first;
}
void TriggerAirTiming::Observe(bool ground, double now, double minimum, double maximum) {
    if (ground)
        airborne_ = false;
    else if (!airborne_) {
        airborne_ = true;
        started_ = now;
        delay_ = std::uniform_real_distribution<double>(std::min(minimum, maximum),
                                                        std::max(minimum, maximum))(random_);
    }
}
bool TriggerAirTiming::Allowed(bool enabled, bool ground, double now, double strength, bool ready,
                               double early) const {
    if (!enabled || ground)
        return true;
    double duration = Duration(now);
    return duration >= delay_ || (duration < early && strength >= .9 && ready);
}
void TriggerAirTiming::Reset() {
    airborne_ = false;
    started_ = 0;
}
TriggerRhythm::TriggerRhythm(unsigned seed) : random_(seed) {}
double TriggerRhythm::Sample(double minimum, double maximum, int rhythm) {
    double low = std::min(minimum, maximum), high = std::max(minimum, maximum);
    if (low == high)
        return high;
    double span = high - low;
    auto uniform = [&](double a, double b) {
        return std::uniform_real_distribution<double>(a, b)(random_);
    };
    if (rhythm == 0)
        return uniform(low, high);
    if (rhythm == 2) {
        if (dip_ > 0) {
            --dip_;
            return uniform(low, low + span * .35);
        }
        if (uniform(0, 1) < .02) {
            dip_ = std::uniform_int_distribution<int>(2, 5)(random_);
            return uniform(low, low + span * .35);
        }
    }
    double mean = rhythm == 2 ? low + span * .85 : (low + high) * .5;
    return std::clamp(std::normal_distribution<double>(mean, span / (rhythm == 2 ? 5 : 6))(random_),
                      low, high);
}
bool TriggerRhythm::Ready(bool legacy, double strength, bool critical, double minimum,
                          double maximum, int rhythm) {
    if (!legacy)
        return strength >= Threshold(critical);
    credits_ = std::min(2.0, credits_ + Sample(minimum, maximum, rhythm) / 20);
    if (credits_ < 1)
        return false;
    credits_ -= 1;
    return true;
}
double TriggerRhythm::Threshold(bool critical) const {
    return critical ? .9 : threshold_;
}
void TriggerRhythm::Hit(bool randomize, double minimum, double maximum) {
    threshold_ = randomize ? std::uniform_real_distribution<double>(
                                 std::min(minimum, maximum), std::max(minimum, maximum))(random_)
                           : .9;
}
void TriggerRhythm::Reset() {
    credits_ = 0;
    threshold_ = .9;
    dip_ = 0;
}
}
