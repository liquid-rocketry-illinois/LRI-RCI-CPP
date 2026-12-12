#ifndef LRI_CONTROL_PANEL_ABRIDGEDSENSORVIEWER_H
#define LRI_CONTROL_PANEL_ABRIDGEDSENSORVIEWER_H

#include <map>
#include <vector>

#include "Renderable.h"

#include "hardware/EventLog.h"
#include "hardware/HardwareQualifier.h"

namespace LRI::RCI {
    class AbridgedSensorViewer : public Renderable {
        const EventLog* const elog;
        std::map<HardwareChannel, EventLog::TargetFloat> data;
        std::vector<std::vector<HardwareChannel>> sensors;

    public:
        explicit AbridgedSensorViewer(const std::vector<std::vector<HardwareChannel>>& sensors,
                                      const EventLog* elog = nullptr);
        ~AbridgedSensorViewer() override = default;

        void render() override;
    };
} // namespace LRI::RCI

#endif // LRI_CONTROL_PANEL_ABRIDGEDSENSORVIEWER_H
