#ifndef ANGLEDACTUATORVIEWER_H
#define ANGLEDACTUATORVIEWER_H

#include <map>
#include <set>

#include "Renderable.h"

#include "hardware/EventLog.h"
#include "hardware/HardwareQualifier.h"

namespace LRI::RCI {

    // Viewer class for Angled Actuators
    class AngledActuatorViewer : public Renderable {
        const EventLog* const elog;

        // Whether to render a refresh button
        const bool refreshButton;

        // Pointers to latest actuator positions
        std::map<HardwareQualifier, EventLog::TargetFloat> actuators;

        // Floats for inputs
        std::map<HardwareQualifier, float> setpoints;

    public:
        explicit AngledActuatorViewer(const std::set<HardwareQualifier>& quals, bool refreshButton = false,
                                      const EventLog* elog = nullptr);
        void render() override;
        ~AngledActuatorViewer() override = default;
    };
} // namespace LRI::RCI

#endif // ANGLEDACTUATORVIEWER_H
