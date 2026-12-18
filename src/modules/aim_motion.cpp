#include "aim_motion.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace leon {
namespace {
constexpr double Degrees = 180 / std::numbers::pi;
AimAngles Limit(AimAngles value, double maximum) {
    double length = value.Length();
    if (length > maximum && length > 0) {
        value.yaw *= maximum / length;
        value.pitch *= maximum / length;
    }
    return value;
}
double Approach(double current, double target, double seconds, double rate) {
    return current + (target - current) * -std::expm1(-seconds * rate);
}
double RandomUnit(uint32_t& value) {
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    return double(value) / UINT32_MAX;
}
}
double AimAngles::Length() const {
    return std::hypot(yaw, pitch);
}
double WrapAimAngle(double value) {
    return std::remainder(value, 360.0);
}
AimVector AimDirection(AimAngles rotation) {
    double yaw = rotation.yaw / Degrees, pitch = rotation.pitch / Degrees;
    return {-std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
}
AimAngles AimRotation(AimVector from, AimVector to) {
    double x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
    return {std::atan2(-x, z) * Degrees, -std::atan2(y, std::hypot(x, z)) * Degrees};
}
double AimConeAngle(AimAngles rotation, AimVector from, AimVector to) {
    auto ray = AimDirection(rotation);
    double x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
    double length = std::sqrt(x * x + y * y + z * z);
    return length > .000001
               ? std::acos(std::clamp((ray.x * x + ray.y * y + ray.z * z) / length, -1.0, 1.0)) *
                     Degrees
               : 0;
}
bool AimRayIntersects(AimVector origin, AimVector direction, AimBounds box, double distance) {
    std::array<double, 3> o{origin.x, origin.y, origin.z};
    std::array<double, 3> d{direction.x, direction.y, direction.z};
    std::array<double, 3> low{box.minimum.x, box.minimum.y, box.minimum.z};
    std::array<double, 3> high{box.maximum.x, box.maximum.y, box.maximum.z};
    double near = 0, far = distance;
    for (unsigned axis = 0; axis < 3; ++axis) {
        if (std::abs(d[axis]) < 1e-10) {
            if (o[axis] < low[axis] || o[axis] > high[axis])
                return false;
        } else {
            double first = (low[axis] - o[axis]) / d[axis];
            double second = (high[axis] - o[axis]) / d[axis];
            if (first > second)
                std::swap(first, second);
            near = std::max(near, first);
            far = std::min(far, second);
            if (near > far)
                return false;
        }
    }
    return far >= 0;
}
AimVector AimCenterPoint(AimBounds box, AimVector offset) {
    auto axis = [](double low, double high, double offset, double maximum) {
        double radius = std::min(maximum, (high - low) * .05);
        return low + (high - low) * .5 + std::clamp(offset, -radius, radius);
    };
    return {axis(box.minimum.x, box.maximum.x, offset.x, .01),
            axis(box.minimum.y, box.maximum.y, offset.y, .02),
            axis(box.minimum.z, box.maximum.z, offset.z, .01)};
}
AimCenterMotion::AimCenterMotion(uint32_t seed) : random_(seed ? seed : 0x6C776370) {}
AimVector AimCenterMotion::Step(AimBounds box, double seconds) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds > .15) {
        Reset();
        return AimCenterPoint(box);
    }
    while (seconds > 0) {
        if (duration_ == 0) {
            from_ = offset_;
            to_ = {(RandomUnit(random_) * 2 - 1) * .01, (RandomUnit(random_) * 2 - 1) * .02,
                   (RandomUnit(random_) * 2 - 1) * .01};
            duration_ = .3 + RandomUnit(random_) * .3;
            elapsed_ = 0;
        }
        double step = std::min(seconds, duration_ - elapsed_);
        elapsed_ += step;
        seconds -= step;
        double t = elapsed_ / duration_;
        t = t * t * (3 - 2 * t);
        offset_ = {from_.x + (to_.x - from_.x) * t, from_.y + (to_.y - from_.y) * t,
                   from_.z + (to_.z - from_.z) * t};
        if (elapsed_ >= duration_)
            duration_ = 0;
    }
    return AimCenterPoint(box, offset_);
}
void AimCenterMotion::Reset() {
    from_ = to_ = offset_ = {};
    elapsed_ = duration_ = 0;
}
AimMotion::AimMotion() {
    uint32_t seed = 0x4C656F6E;
    auto weight = [&]() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return (double(seed) / UINT32_MAX - .5) * .5;
    };
    for (auto& neuron : hiddenWeights_)
        for (auto& value : neuron)
            value = weight();
    for (auto& neuron : outputWeights_)
        for (auto& value : neuron)
            value = weight();
}
AimMotion::Output AimMotion::Predict(const Input& input, Hidden& hidden) const {
    for (unsigned unit = 0; unit < hidden.size(); ++unit) {
        double value = hiddenWeights_[unit].back();
        for (unsigned index = 0; index < input.size(); ++index)
            value += input[index] * hiddenWeights_[unit][index];
        hidden[unit] = std::tanh(value);
    }
    Output result{};
    for (unsigned unit = 0; unit < result.size(); ++unit) {
        double value = outputWeights_[unit].back();
        for (unsigned index = 0; index < hidden.size(); ++index)
            value += hidden[index] * outputWeights_[unit][index];
        result[unit] = std::tanh(value);
    }
    return result;
}
void AimMotion::Learn(const Input& input, const Output& target, double weight) {
    Hidden hidden{}, gradient{};
    Output result = Predict(input, hidden);
    double error = 0;
    constexpr double rate = .014;
    for (unsigned unit = 0; unit < result.size(); ++unit) {
        double difference = result[unit] - target[unit];
        error += difference * difference / result.size();
        double delta = std::clamp(difference * (1 - result[unit] * result[unit]), -1.0, 1.0);
        for (unsigned index = 0; index < hidden.size(); ++index) {
            gradient[index] += delta * outputWeights_[unit][index];
            outputWeights_[unit][index] -= rate * weight * delta * hidden[index];
        }
        outputWeights_[unit].back() -= rate * weight * delta;
    }
    for (unsigned unit = 0; unit < hidden.size(); ++unit) {
        double delta = std::clamp(gradient[unit] * (1 - hidden[unit] * hidden[unit]), -1.0, 1.0);
        for (unsigned index = 0; index < input.size(); ++index)
            hiddenWeights_[unit][index] -= rate * weight * delta * input[index];
        hiddenWeights_[unit].back() -= rate * weight * delta;
    }
    loss_ = samples_ ? loss_ + (error - loss_) * .025 : error;
    ++samples_;
}
void AimMotion::Observe(AimAngles movement, double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0 || seconds > .15 || !std::isfinite(movement.yaw) ||
        !std::isfinite(movement.pitch) || movement.Length() > 35) {
        BreakObservation();
        return;
    }
    pendingMovement_.yaw += movement.yaw;
    pendingMovement_.pitch += movement.pitch;
    pendingSeconds_ += seconds;
    if (pendingSeconds_ < 1.0 / 120)
        return;
    seconds = pendingSeconds_;
    AimAngles current{pendingMovement_.yaw / seconds, pendingMovement_.pitch / seconds};
    pendingMovement_ = {};
    pendingSeconds_ = 0;
    double speed = current.Length();
    bool moving = speed > .2;
    bool reversal =
        moving && observedVelocity_.Length() > .2 &&
        current.yaw * observedVelocity_.yaw + current.pitch * observedVelocity_.pitch < 0;
    Output target{std::tanh(current.yaw / 360), std::tanh(current.pitch / 360), moving ? -1.0 : 1.0,
                  reversal ? 1.0 : -1.0};
    if (observation_)
        Learn(previousInput_, target, moving ? 1 : .18);
    AimAngles acceleration{(current.yaw - observedVelocity_.yaw) / seconds,
                           (current.pitch - observedVelocity_.pitch) / seconds};
    if (moving) {
        speed_ = Approach(speed_, std::clamp(speed, 8.0, 720.0), seconds, 1.7);
        accelerationSize_ = Approach(
            accelerationSize_, std::clamp(acceleration.Length(), 150.0, 12000.0), seconds, 1.5);
        pitchShare_ = Approach(pitchShare_, std::abs(current.pitch) / speed, seconds, 2);
    }
    pauses_ = Approach(pauses_, moving ? 0.0 : 1.0, seconds, 1);
    reversals_ = Approach(reversals_, reversal ? 1.0 : 0.0, seconds, 2);
    pauseSeconds_ = moving ? 0 : std::min(1.0, pauseSeconds_ + seconds);
    previousInput_ = {std::tanh(current.yaw / 360),
                      std::tanh(current.pitch / 360),
                      std::tanh(acceleration.yaw / 4000),
                      std::tanh(acceleration.pitch / 4000),
                      std::tanh(speed / 360),
                      pauseSeconds_,
                      pitchShare_,
                      reversals_,
                      pauses_,
                      std::min(seconds * 30, 1.0)};
    Hidden hidden{};
    prediction_ = Predict(previousInput_, hidden);
    observedVelocity_ = current;
    observedAcceleration_ = acceleration;
    observation_ = true;
}
AimAngles AimMotion::Step(AimAngles error, AimAngles user, double seconds, AimMode mode,
                          double strength, const AimSpeedRange& speed, double smoothing,
                          double curvature) {
    if (!std::isfinite(seconds) || seconds <= 0 || seconds > .15 || !std::isfinite(error.yaw) ||
        !std::isfinite(error.pitch)) {
        Stop();
        return {};
    }
    if (mode_ != mode) {
        Stop();
        mode_ = mode;
    }
    double distance = error.Length();
    if (mode == AimMode::Mouse) {
        double inputSize = user.Length();
        strength = std::clamp(strength, 0.0, 1.0);
        if (inputSize < .00001 || strength == 0 || distance < .00001) {
            Stop();
            return {};
        }
        double amount = std::min(distance * .22, inputSize * strength * .65);
        AimAngles desired{error.yaw / distance * amount / seconds,
                          error.pitch / distance * amount / seconds};
        velocity_.yaw = Approach(velocity_.yaw, desired.yaw, seconds, 32);
        velocity_.pitch = Approach(velocity_.pitch, desired.pitch, seconds, 32);
        return Limit({velocity_.yaw * seconds, velocity_.pitch * seconds}, amount);
    }
    double frequency = 10, damping = .94, maximumSpeed = 240, maximumAcceleration = 1800;
    if (mode == AimMode::Inertia || mode == AimMode::Normal) {
        auto yawRange = std::minmax(speed.yawMinimum, speed.yawMaximum);
        auto pitchRange = std::minmax(speed.pitchMinimum, speed.pitchMaximum);
        auto sample = [&]() { return RandomUnit(random_); };
        if (speedTime_ <= 0) {
            desiredCruise_ = {yawRange.first + (yawRange.second - yawRange.first) * sample(),
                              pitchRange.first + (pitchRange.second - pitchRange.first) * sample()};
            if (cruise_.Length() == 0)
                cruise_ = desiredCruise_;
            speedTime_ = .35 + sample() * .35;
        }
        speedTime_ -= seconds;
        cruise_.yaw = std::clamp(Approach(cruise_.yaw, desiredCruise_.yaw, seconds, 6),
                                 yawRange.first, yawRange.second);
        cruise_.pitch = std::clamp(Approach(cruise_.pitch, desiredCruise_.pitch, seconds, 6),
                                   pitchRange.first, pitchRange.second);
        maximumSpeed = std::max(cruise_.yaw, cruise_.pitch);
    }
    if (mode == AimMode::Normal) {
        AimAngles original = error;
        if (curvature > 0 && distance > .05) {
            if (curveDistance_ == 0 || distance > curveDistance_ * 1.6) {
                curveDistance_ = distance;
                double side = RandomUnit(random_) < .5 ? -1 : 1;
                double bend =
                    std::min(distance * .22, 3.0) * std::clamp(curvature, 0.0, 1.0) * side;
                curveOffset_ = {-error.pitch / distance * bend, error.yaw / distance * bend};
            }
            double progress = std::clamp(1 - distance / curveDistance_, 0.0, 1.0);
            double envelope = std::sin(progress * 3.141592653589793) * std::min(distance / 2, 1.0);
            error.yaw += curveOffset_.yaw * envelope;
            error.pitch += curveOffset_.pitch * envelope;
        }
        auto finish = [&](AimAngles result) {
            if (curvature <= 0)
                return result;
            double dot = result.yaw * original.yaw + result.pitch * original.pitch;
            if (dot <= 0)
                return AimAngles{};
            if (result.Length() >= distance)
                return original;
            double remaining = std::hypot(original.yaw - result.yaw, original.pitch - result.pitch);
            if (remaining > distance)
                return AimAngles{};
            return result;
        };
        if (smoothing > 0) {
            double time = .015 + std::clamp(smoothing, 0.0, 1.0) * .22;
            auto axis = [&](double error, double maximum, double& velocity) {
                if (maximum <= 0) {
                    velocity = 0;
                    return 0.0;
                }
                velocity = std::clamp(velocity, -maximum, maximum);
                double result = 0;
                unsigned steps = unsigned(std::ceil(seconds * 240));
                double dt = seconds / steps;
                for (unsigned step = 0; step < steps; ++step) {
                    double remaining = error - result;
                    double desired = std::clamp(remaining / time, -maximum, maximum);
                    velocity += (desired - velocity) * -std::expm1(-dt / time);
                    double movement = velocity * dt;
                    if (movement * remaining <= 0)
                        movement = 0;
                    if (std::abs(movement) > std::abs(remaining))
                        movement = remaining;
                    result += movement;
                }
                return result;
            };
            return finish({axis(error.yaw, cruise_.yaw, velocity_.yaw),
                           axis(error.pitch, cruise_.pitch, velocity_.pitch)});
        }
        AimAngles result{
            std::clamp(error.yaw, -cruise_.yaw * seconds, cruise_.yaw * seconds),
            std::clamp(error.pitch, -cruise_.pitch * seconds, cruise_.pitch * seconds)};
        velocity_ = {result.yaw / seconds, result.pitch / seconds};
        acceleration_ = {};
        return finish(result);
    }
    double curve = 0;
    if (mode == AimMode::Neural) {
        double confidence = std::min(double(samples_) / 240, 1.0);
        double pause = std::clamp((prediction_[2] + 1) * .5, 0.0, 1.0) * confidence;
        frequency = std::clamp(6.5 + std::sqrt(speed_) * .45, 7.0, 16.0) * (1 - pause * .35);
        damping = std::clamp(1.08 - reversals_ * .7 - (prediction_[3] + 1) * .035 * confidence, .78,
                             1.08);
        maximumSpeed = std::clamp(speed_ * 1.35, 30.0, 520.0);
        maximumAcceleration = std::clamp(accelerationSize_, 250.0, 8000.0);
        curve = (prediction_[1] * error.yaw - prediction_[0] * error.pitch) * .04 * confidence;
    }
    unsigned steps = unsigned(std::ceil(seconds * 240));
    double dt = seconds / steps;
    AimAngles result{};
    for (unsigned index = 0; index < steps; ++index) {
        AimAngles remaining{error.yaw - result.yaw, error.pitch - result.pitch};
        AimAngles desired{
            frequency * frequency * remaining.yaw - 2 * damping * frequency * velocity_.yaw,
            frequency * frequency * remaining.pitch - 2 * damping * frequency * velocity_.pitch};
        if (mode == AimMode::Neural) {
            desired.pitch += curve * frequency;
            desired.pitch *= std::clamp(.7 + pitchShare_, .7, 1.4);
        }
        desired = Limit(desired, maximumAcceleration);
        AimAngles change =
            Limit({desired.yaw - acceleration_.yaw, desired.pitch - acceleration_.pitch},
                  maximumAcceleration * 14 * dt);
        acceleration_.yaw += change.yaw;
        acceleration_.pitch += change.pitch;
        velocity_ = Limit(
            {velocity_.yaw + acceleration_.yaw * dt, velocity_.pitch + acceleration_.pitch * dt},
            maximumSpeed);
        if (mode == AimMode::Inertia) {
            velocity_.yaw = std::clamp(velocity_.yaw, -cruise_.yaw, cruise_.yaw);
            velocity_.pitch = std::clamp(velocity_.pitch, -cruise_.pitch, cruise_.pitch);
            if (cruise_.yaw == 0)
                acceleration_.yaw = 0;
            if (cruise_.pitch == 0)
                acceleration_.pitch = 0;
        }
        result.yaw += velocity_.yaw * dt;
        result.pitch += velocity_.pitch * dt;
    }
    return result;
}
void AimMotion::Stop() {
    velocity_ = {};
    acceleration_ = {};
    speedTime_ = 0;
    cruise_ = {};
    curveDistance_ = 0;
    curveOffset_ = {};
}
void AimMotion::BreakObservation() {
    observation_ = false;
    pendingMovement_ = {};
    pendingSeconds_ = 0;
    observedVelocity_ = {};
    observedAcceleration_ = {};
}
uint64_t AimMotion::Samples() const {
    return samples_;
}
double AimMotion::Loss() const {
    return loss_;
}
double AimMotion::LearnedSpeed() const {
    return speed_;
}
AimAngles AimMotion::Velocity() const {
    return velocity_;
}
}
