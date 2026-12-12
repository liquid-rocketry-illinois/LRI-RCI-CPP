#ifndef LRI_CONTROL_PANEL_MOTORVIEWER_H
#define LRI_CONTROL_PANEL_MOTORVIEWER_H

#include <map>
#include <set>

#include "Renderable.h"

#include "hardware/EventLog.h"
#include "hardware/HardwareQualifier.h"

namespace LRI::RCI {
    class MotorViewer : public Renderable {
        struct SData {
            EventLog::TargetFloat data;
            float input;
        };

        const EventLog* const elog;
        const bool refreshButton;

        std::map<HardwareQualifier, SData> states;

    public:
        explicit MotorViewer(const std::set<HardwareQualifier>& quals, bool refreshButton,
                             const EventLog* elog = nullptr);
        ~MotorViewer() override = default;

        void render() override;
    };
} // namespace LRI::RCI

#endif // LRI_CONTROL_PANEL_MOTORVIEWER_H
