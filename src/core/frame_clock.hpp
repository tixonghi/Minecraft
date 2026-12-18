#pragma once
#include "common.hpp"

namespace leon {
class FrameClock {
  public:
    FrameClock() {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        frequency_ = double(frequency.QuadPart);
        previous_ = next_ = Now();
        timer_ = CreateWaitableTimerExW(nullptr, nullptr, 0x2, TIMER_ALL_ACCESS);
        if (!timer_)
            timer_ = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
    ~FrameClock() {
        if (timer_)
            CloseHandle(timer_);
    }
    float Delta() {
        double now = Now();
        float delta = float(now - previous_);
        previous_ = now;
        return delta;
    }
    void Wait(double framesPerSecond) {
        double now = Now();
        next_ += 1.0 / framesPerSecond;
        if (next_ < now)
            next_ = now;
        while (now < next_) {
            LARGE_INTEGER due;
            due.QuadPart = -LONGLONG((next_ - now) * 10000000.0);
            if (timer_ && SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE)) {
                DWORD result = MsgWaitForMultipleObjectsEx(1, &timer_, INFINITE, QS_ALLINPUT,
                                                           MWMO_INPUTAVAILABLE);
                if (result == WAIT_OBJECT_0 + 1) {
                    MSG message;
                    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                        TranslateMessage(&message);
                        DispatchMessageW(&message);
                    }
                }
            } else {
                Sleep(1);
            }
            now = Now();
        }
    }

  private:
    double Now() const {
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return double(counter.QuadPart) / frequency_;
    }
    HANDLE timer_ = nullptr;
    double frequency_ = 1;
    double previous_ = 0;
    double next_ = 0;
};
}
