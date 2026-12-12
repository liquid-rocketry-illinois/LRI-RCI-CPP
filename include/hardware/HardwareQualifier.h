#ifndef HARDWAREQUALIFIER_H
#define HARDWAREQUALIFIER_H

#include <format>
#include <string>

#include "RCP_Host/RCP_Host.h"

/*
Class that represents a device on the target. Each device can be
fully qualifier using its Device Class and its ID.

The return values from each device can be fully qualified with the
hardware qualifier, plus the channel index.

The HardwareChannel should be used in most cases. HardwareQualifier
exists only for operations that do not include channel indices, but
HardwareChannel can still be passed as a parameter to these
operations. The channel is ignored.
*/

namespace LRI::RCI {
    struct HardwareQualifier {
        RCP_DeviceClass devclass;
        uint8_t id;

        HardwareQualifier(RCP_DeviceClass devclass, uint8_t id) : devclass(devclass), id(id) {}

        // Used for ordering
        auto operator<=>(const HardwareQualifier&) const = default;
    };

    struct HardwareChannel : HardwareQualifier {
        uint8_t channel = 0;

        HardwareChannel(RCP_DeviceClass devclass, uint8_t id, uint8_t channel) :
            HardwareQualifier(devclass, id), channel(channel) {}
        HardwareChannel(const HardwareQualifier& qual, uint8_t channel) : HardwareQualifier(qual), channel(channel) {}

        // Used for ordering
        auto operator<=>(const HardwareChannel&) const = default;
    };
} // namespace LRI::RCI

template<>
struct std::formatter<LRI::RCI::HardwareQualifier> : std::formatter<std::string> {
    auto format(LRI::RCI::HardwareQualifier qual, format_context& ctx) const {
        return format_to(ctx.out(), "0x{:02X}-{}", static_cast<uint8_t>(qual.devclass), qual.id);
    }
};

template<>
struct std::formatter<LRI::RCI::HardwareChannel> : std::formatter<std::string> {
    auto format(LRI::RCI::HardwareChannel qual, format_context& ctx) const {
        return format_to(ctx.out(), "0x{:02X}-{}-{}", static_cast<uint8_t>(qual.devclass), qual.id, qual.channel);
    }
};


#endif // HARDWAREQUALIFIER_H
