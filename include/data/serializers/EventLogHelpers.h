#ifndef LRI_CONTROL_PANEL_EVENTLOGHELPERS_H
#define LRI_CONTROL_PANEL_EVENTLOGHELPERS_H

#include <format>

#include "data/hdf_utils.h"

#define U8ToHex(num) std::format("{:02X}", num).c_str()
#define ToHex(devclass) U8ToHex(static_cast<uint8_t>(devclass))

namespace LRI::RCI {
    class EventLogBuilder_F1 : public EventLog {
    public:
        EventLogBuilder_F1(const hdf::File& file);

        static void parseAndRegisterQuals(EventLog* elog, const hdf::File& file);
        static void parseMeta(const hdf::File& file, Meta& meta);
        static void parseHost(const hdf::File& file, HostData& host, const std::set<HardwareQualifier>& quals);
        static void parseTarget(const hdf::File& file, HostData& host, TargetData& target, const std::set<HardwareQualifier>& quals);
    };
}

#endif // LRI_CONTROL_PANEL_EVENTLOGHELPERS_H
