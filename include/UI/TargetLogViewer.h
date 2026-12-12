#ifndef RAWVIEWER_H
#define RAWVIEWER_H

#include "Renderable.h"

#include "hardware/EventLog.h"
#include "hardware/hwctrl.h"

namespace LRI::RCI {
    // Window module which shows the output to the custom device class from RCP
    class TargetLogViewer : public Renderable {
        const EventLog* const elog;
        bool autoscroll = true;

    public:
        explicit TargetLogViewer(const EventLog* elog = nullptr) : elog(elog ? elog : hwctrl::getELog()) {}
        ~TargetLogViewer() override = default;

        // Overridden render function
        void render() override;
    };
} // namespace LRI::RCI

#endif // RAWVIEWER_H
