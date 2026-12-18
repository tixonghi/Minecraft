#include "aim_motion.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace leon;
double Simulate(unsigned fps) {
    AimMotion model;
    AimAngles error{32, -9};
    double seconds = 1.0 / fps;
    for (unsigned index = 0; index < fps; ++index) {
        auto delta = model.Step(error, {}, seconds, AimMode::Inertia, .5);
        assert(std::isfinite(delta.yaw) && std::isfinite(delta.pitch));
        error.yaw -= delta.yaw;
        error.pitch -= delta.pitch;
    }
    return error.Length();
}
void CheckNormalMotion() {
    for (unsigned fps : {30, 60, 120, 360, 1000}) {
        AimMotion motion;
        double dt = 1.0 / fps;
        AimAngles error{179, -89};
        for (unsigned index = 0; index < fps; ++index) {
            auto step = motion.Step(error, {150, -150}, dt, AimMode::Normal, 1, {120, 120, 60, 60});
            assert(step.yaw >= 0 && step.yaw <= std::min(error.yaw, 120 * dt) + 1e-9);
            assert(step.pitch <= 0 && -step.pitch <= std::min(-error.pitch, 60 * dt) + 1e-9);
            error.yaw -= step.yaw;
            error.pitch -= step.pitch;
        }
        assert(std::abs(error.yaw - 59) < 1e-8);
        assert(std::abs(error.pitch + 29) < 1e-8);
        for (unsigned index = 0; index < fps * 2; ++index) {
            error = {index % 2 ? -.05 : .05, index % 3 ? .03 : -.03};
            auto step =
                motion.Step(error, {-250, 250}, dt, AimMode::Normal, 1, {720, 720, 720, 720});
            assert(std::abs(step.yaw - error.yaw) < 1e-12);
            assert(std::abs(step.pitch - error.pitch) < 1e-12);
        }
        assert(motion.Step({}, {250, 250}, dt, AimMode::Normal, 1).Length() == 0);
        auto yawOnly = motion.Step({30, 30}, {}, dt, AimMode::Normal, 1, {720, 720, 0, 0});
        assert(yawOnly.yaw > 0 && yawOnly.pitch == 0);
        auto pitchOnly = motion.Step({30, 30}, {}, dt, AimMode::Normal, 1, {0, 0, 720, 720});
        assert(pitchOnly.yaw == 0 && pitchOnly.pitch > 0);
    }
    AimMotion motion;
    for (unsigned index = 0; index < 1200; ++index) {
        auto step =
            motion.Step({150, -80}, {300, -300}, .01, AimMode::Normal, 1, {90, 180, 30, 60});
        assert(step.yaw >= .9 && step.yaw <= 1.8);
        assert(step.pitch <= -.3 && step.pitch >= -.6);
    }
    motion.Step({150, 80}, {}, .1, AimMode::Inertia, 1);
    auto switched = motion.Step({-.01, .02}, {300, 300}, .01, AimMode::Normal, 1);
    assert(switched.yaw == -.01 && switched.pitch == .02);
    std::printf(
        "Normal aim: axis limits, zero axes, reversals, no overshoot and 30-1000 FPS passed\n");
}
void CheckCenterPoint() {
    AimBounds box{{-.3, 0, 3}, {.3, 1.8, 3.6}};
    auto center = AimCenterPoint(box);
    assert(center.x == 0 && center.y == .9 && center.z == 3.3);
    AimVector reference{};
    for (unsigned fps : {30, 120, 360}) {
        AimCenterMotion point(12345);
        AimVector previous = center;
        for (unsigned index = 0; index < fps * 2; ++index) {
            auto current = point.Step(box, 1.0 / fps);
            assert(std::abs(current.x) <= .01 && std::abs(current.y - .9) <= .02);
            assert(std::abs(current.z - 3.3) <= .01);
            assert(std::abs(current.x - previous.x) <= .2 / fps);
            assert(std::abs(current.y - previous.y) <= .4 / fps);
            assert(std::abs(current.z - previous.z) <= .2 / fps);
            previous = current;
        }
        assert(std::hypot(previous.x, previous.z - 3.3) > .0001);
        if (fps == 30)
            reference = previous;
        else {
            assert(std::abs(reference.x - previous.x) < 1e-12);
            assert(std::abs(reference.y - previous.y) < 1e-12);
            assert(std::abs(reference.z - previous.z) < 1e-12);
        }
        point.Reset();
        auto reset = point.Step(box, 0);
        assert(reset.x == center.x && reset.y == center.y && reset.z == center.z);
    }
    auto narrow = AimCenterPoint({{0, 0, 0}, {.01, .02, .01}}, {1, -1, 1});
    assert(narrow.x >= 0 && narrow.x <= .01 && narrow.y >= 0 && narrow.y <= .02);
    assert(narrow.z >= 0 && narrow.z <= .01);
    std::printf(
        "Center point: body center, bounded smooth jitter, FPS independence and reset passed\n");
}
int main() {
    CheckNormalMotion();
    {
        AimMotion curved;
        AimAngles error{60, 0};
        double sideways = 0;
        for (unsigned index = 0; index < 1800; ++index) {
            double previous = error.Length();
            auto step = curved.Step(error, {}, 1.0 / 120, AimMode::Normal, 1, {}, .35, 1);
            error.yaw -= step.yaw;
            error.pitch -= step.pitch;
            sideways = std::max(sideways, std::abs(error.pitch));
            assert(error.Length() <= previous + 1e-9);
        }
        assert(sideways > .1 && error.Length() < .01);
        std::printf("Normal curves: visible arc, decreasing distance and convergence passed\n");
    }
    double smoothReference = 0;
    for (unsigned fps : {30, 120, 360, 1000}) {
        AimMotion smooth;
        double error = 90;
        double dt = 1.0 / fps;
        auto first = smooth.Step({error, 20}, {}, dt, AimMode::Normal, 1, {}, .7);
        assert(first.yaw > 0 && first.yaw < 240 * dt * .3);
        smooth.Stop();
        for (unsigned index = 0; index < fps; ++index) {
            auto step = smooth.Step({error, 0}, {80, -80}, dt, AimMode::Normal, 1, {}, .7);
            assert(step.yaw >= 0 && step.yaw <= std::min(error, 240 * dt) + 1e-9);
            error -= step.yaw;
        }
        if (fps == 30)
            smoothReference = error;
        else
            assert(std::abs(error - smoothReference) < .15);
        for (unsigned index = 0; index < fps; ++index) {
            auto step = smooth.Step({-.01, .02}, {}, dt, AimMode::Normal, 1, {}, .7);
            assert(step.yaw <= 0 && step.yaw >= -.01 && step.pitch >= 0 && step.pitch <= .02);
        }
        auto disabled = smooth.Step({10, 10}, {}, dt, AimMode::Normal, 1, {0, 0, 0, 0}, .7);
        assert(disabled.Length() == 0);
    }
    std::printf(
        "Normal smoothing: soft start, reversals, axis limits and frame-rate consistency passed\n");
    CheckCenterPoint();
    assert(std::abs(WrapAimAngle(359) + 1) < 1e-9);
    assert(std::abs(AimRotation({}, {0, 0, 3}).yaw) < 1e-9);
    assert(std::abs(AimConeAngle({}, {}, {1, 0, 1}) - 45) < 1e-9);
    AimBounds box{{-.3, 0, 3}, {.3, 1.8, 3.6}};
    assert(AimRayIntersects({0, 1.6, 0}, {0, 0, 1}, box, 4));
    assert(!AimRayIntersects({1, 1.6, 0}, {0, 0, 1}, box, 4));
    assert(!AimRayIntersects({0, 1.6, 0}, {0, 0, 1}, box, 2.9));
    AimMotion mouse;
    for (unsigned index = 0; index < 240; ++index) {
        assert(mouse.Step({30, 10}, {}, 1.0 / 120, AimMode::Mouse, 1).Length() == 0);
        auto delta = mouse.Step({30, 10}, {.5, .1}, 1.0 / 120, AimMode::Mouse, .8);
        assert(delta.yaw > 0 && delta.Length() <= std::hypot(.5, .1) * .8 * .65 + 1e-9);
    }
    assert(mouse.Step({30, 10}, {}, .01, AimMode::Mouse, 1).Length() == 0);
    assert(mouse.Step({30, 10}, {1, 1}, .01, AimMode::Mouse, 0).Length() == 0);
    double low = Simulate(30), medium = Simulate(120), high = Simulate(360);
    std::printf("Inertia errors at 30/120/360 FPS: %.5f %.5f %.5f\n", low, medium, high);
    assert(low < .3 && medium < .3 && high < .3);
    assert(std::abs(low - high) < .1);
    AimMotion inertia;
    double first = inertia.Step({40, 0}, {}, .01, AimMode::Inertia, 1).yaw;
    double second = inertia.Step({40, 0}, {}, .01, AimMode::Inertia, 1).yaw;
    assert(second > first && first > 0);
    for (unsigned index = 0; index < 8; ++index)
        inertia.Step({40, 0}, {}, .01, AimMode::Inertia, 1);
    double coast = inertia.Step({0, 0}, {}, .01, AimMode::Inertia, 1).yaw;
    assert(coast > 0);
    inertia.Stop();
    assert(inertia.Velocity().Length() == 0);
    AimMotion axes;
    double yawDistance = 0, pitchDistance = 0;
    for (unsigned index = 0; index < 100; ++index) {
        auto delta = axes.Step({90, 90}, {}, .01, AimMode::Inertia, 1, {5, 5, 40, 40});
        assert(std::abs(delta.yaw) <= .05 + 1e-9 && std::abs(delta.pitch) <= .4 + 1e-9);
        yawDistance += delta.yaw;
        pitchDistance += delta.pitch;
    }
    assert(pitchDistance > yawDistance * 4);
    axes.Stop();
    auto disabledYaw = axes.Step({30, 30}, {}, .01, AimMode::Inertia, 1, {0, 0, 10, 20});
    assert(disabledYaw.yaw == 0 && disabledYaw.pitch > 0);
    axes.Stop();
    auto disabledPitch = axes.Step({30, 30}, {}, .01, AimMode::Inertia, 1, {10, 20, 0, 0});
    assert(disabledPitch.pitch == 0 && disabledPitch.yaw > 0);
    axes.Stop();
    auto changingRange = axes.Step({30, 30}, {}, .01, AimMode::Inertia, 1, {120, 10, 90, 20});
    assert(std::isfinite(changingRange.yaw) && std::isfinite(changingRange.pitch));
    assert(changingRange.yaw >= 0 && changingRange.yaw <= 1.2);
    assert(changingRange.pitch >= 0 && changingRange.pitch <= .9);
    AimMotion slow, fast;
    double startLoss = 0;
    for (unsigned index = 0; index < 2400; ++index) {
        slow.Observe({.15, .04}, .01);
        fast.Observe({2.5, .7}, .01);
        if (index == 100)
            startLoss = fast.Loss();
    }
    assert(slow.Samples() == 2399 && fast.Samples() == 2399);
    assert(fast.Loss() < startLoss * .2);
    assert(fast.LearnedSpeed() > slow.LearnedSpeed() * 8);
    AimAngles slowMove{}, fastMove{};
    for (unsigned index = 0; index < 30; ++index) {
        slowMove.yaw += slow.Step({45 - slowMove.yaw, 0}, {}, .01, AimMode::Neural, 1).yaw;
        fastMove.yaw += fast.Step({45 - fastMove.yaw, 0}, {}, .01, AimMode::Neural, 1).yaw;
    }
    assert(fastMove.yaw > slowMove.yaw * 1.4);
    auto samples = fast.Samples();
    fast.BreakObservation();
    fast.Observe({1, 0}, .01);
    assert(fast.Samples() == samples);
    assert(fast.Step({30, 0}, {}, .5, AimMode::Neural, 1).Length() == 0);
    std::printf("Online training: loss %.6f -> %.6f, learned speed %.2f / %.2f, "
                "neural movement %.2f / %.2f. Mouse gate, geometry, inertia and resets passed\n",
                startLoss, fast.Loss(), slow.LearnedSpeed(), fast.LearnedSpeed(), slowMove.yaw,
                fastMove.yaw);
}
