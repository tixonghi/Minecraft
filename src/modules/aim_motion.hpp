#pragma once
#include <array>
#include <cstdint>

namespace leon {
struct AimAngles {
    double yaw = 0;
    double pitch = 0;
    double Length() const;
};
struct AimVector {
    double x = 0;
    double y = 0;
    double z = 0;
};
struct AimBounds {
    AimVector minimum;
    AimVector maximum;
};
double WrapAimAngle(double value);
AimVector AimDirection(AimAngles rotation);
AimAngles AimRotation(AimVector from, AimVector to);
double AimConeAngle(AimAngles rotation, AimVector from, AimVector to);
bool AimRayIntersects(AimVector origin, AimVector direction, AimBounds box, double distance);
AimVector AimCenterPoint(AimBounds box, AimVector offset = {});
class AimCenterMotion {
  public:
    explicit AimCenterMotion(uint32_t seed = 0x6C776370);
    AimVector Step(AimBounds box, double seconds);
    void Reset();

  private:
    uint32_t random_;
    AimVector from_{}, to_{}, offset_{};
    double elapsed_ = 0, duration_ = 0;
};
enum class AimMode { Neural, Mouse, Inertia, Normal };
struct AimSpeedRange {
    double yawMinimum = 240;
    double yawMaximum = 240;
    double pitchMinimum = 240;
    double pitchMaximum = 240;
};

class AimMotion {
  public:
    AimMotion();
    void Observe(AimAngles movement, double seconds);
    AimAngles Step(AimAngles error, AimAngles user, double seconds, AimMode mode, double strength,
                   const AimSpeedRange& speed = {}, double smoothing = 0, double curvature = 0);
    void Stop();
    void BreakObservation();
    uint64_t Samples() const;
    double Loss() const;
    double LearnedSpeed() const;
    AimAngles Velocity() const;

  private:
    using Input = std::array<double, 10>;
    using Hidden = std::array<double, 12>;
    using Output = std::array<double, 4>;
    Output Predict(const Input& input, Hidden& hidden) const;
    void Learn(const Input& input, const Output& target, double weight);
    std::array<std::array<double, 11>, 12> hiddenWeights_{};
    std::array<std::array<double, 13>, 4> outputWeights_{};
    Input previousInput_{};
    Output prediction_{};
    AimAngles observedVelocity_{};
    AimAngles observedAcceleration_{};
    AimAngles velocity_{};
    AimAngles acceleration_{};
    AimAngles pendingMovement_{};
    double pendingSeconds_ = 0;
    double pauseSeconds_ = 0;
    double speed_ = 90;
    double accelerationSize_ = 1800;
    double pitchShare_ = .35;
    double pauses_ = .2;
    double reversals_ = .1;
    double loss_ = 0;
    uint64_t samples_ = 0;
    bool observation_ = false;
    AimMode mode_ = AimMode::Neural;
    uint32_t random_ = 0x6C776169;
    double speedTime_ = 0;
    AimAngles cruise_{};
    AimAngles desiredCruise_{};
    AimAngles curveOffset_{};
    double curveDistance_ = 0;
};
}
