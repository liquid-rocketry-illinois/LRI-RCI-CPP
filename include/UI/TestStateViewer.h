#ifndef TESTSTATEVIEWER_H
#define TESTSTATEVIEWER_H

#include "Renderable.h"

#include "utils.h"

#include "hardware/EventLog.h"
#include "hardware/hwctrl.h"

namespace LRI::RCI {
    // A window module for controlling the test state of the target
    class TestStateViewer : public Renderable {
        const EventLog* const elog;
        // The in-modification values for test state
        int inputHeartbeatRate;
        float inputHeartbeatThresh;
        uint8_t activeTest;
        bool dstream;
        bool doHeartbeats;
        bool resetTimeOnTestStart;

        // Timer for start button
        StopWatch startTimer;
        StopWatch dResetTimer;

    public:
        explicit TestStateViewer(const EventLog* elog = nullptr);
        ~TestStateViewer() override = default;

        // Overridden render function
        void render() override;
    };
} // namespace LRI::RCI

#endif // TESTSTATEVIEWER_H
