#pragma once
#include "aim_motion.hpp"
#include <random>

namespace leon {
double TriggerRayDistance(AimVector eye, AimVector direction, AimBounds bounds, double reach);
class TriggerAirTiming {
  public:
    explicit TriggerAirTiming(unsigned seed = 0x4C574149) : random_(seed) {}
    void Observe(bool ground, double now, double minimum = 409, double maximum = 417);
    bool Allowed(bool enabled, bool ground, double now, double strength, bool ready,
                 double early = 380) const;
    void Reset();
    double Delay() const {
        return delay_;
    }
    double Duration(double now) const {
        return airborne_ ? std::max(0.0, now - started_) : 0;
    }

  private:
    std::mt19937 random_;
    double started_ = 0, delay_ = 413;
    bool airborne_ = false;
};
class TriggerRhythm {
  public:
    explicit TriggerRhythm(unsigned seed = 0x4C574342);
    bool Ready(bool legacy, double strength, bool critical, double minimum, double maximum,
               int rhythm);
    void Hit(bool randomize, double minimum = .848, double maximum = .944);
    void Reset();
    double Threshold(bool critical) const;

  private:
    double Sample(double minimum, double maximum, int rhythm);
    std::mt19937 random_;
    double credits_ = 0;
    double threshold_ = .9;
    int dip_ = 0;
};
}
