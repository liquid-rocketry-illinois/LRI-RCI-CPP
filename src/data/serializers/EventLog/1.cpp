#include "data/serializers/EventLogHelpers.h"

#include "data/EventLog.h"

namespace LRI::RCI {
    EventLogBuilder_F1::EventLogBuilder_F1(const hdf::File& file) {
        parseAndRegisterQuals(this, file);
        parseMeta(file, meta);
        parseHost(file, host, meta.registeredQuals);
        parseTarget(file, host, target, meta.registeredQuals);
    }

    void EventLogBuilder_F1::parseAndRegisterQuals(EventLog* elog, const hdf::File& file) {
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type hwq_t = hdf::TypeMaker<hdf::SerializableHWQ>::makeType(vstr_t);

        std::vector<hdf::SerializableHWQ> squals;

        hdf::vectorFromH5(file(), "registeredQuals", squals, hwq_t);
        for(const auto& sq : squals) elog->createDevice(sq.toQual(), std::string(sq.name));
    }

    void EventLogBuilder_F1::parseMeta(const hdf::File& file, Meta& meta) {
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
        hdf::Type serr_t = hdf::TypeMaker<hdf::SerializableError>::makeType(htime_t, vstr_t);

        hdf::getScalarAttribute(file(), "tconfig", meta.jsonText, vstr_t);

        std::vector<hdf::SerializableError> serrs;
        hdf::vectorFromH5(file(), "errors", serrs, serr_t);
        meta.errors.reserve(serrs.size());
        for(const auto& se : serrs) meta.errors.emplace_back(se.toError());
    }

    void EventLogBuilder_F1::parseHost(const hdf::File& file, HostData& host,
                                       const std::set<HardwareQualifier>& quals) {
        hdf::Type u8_t = hdf::TypeMaker<uint8_t>::makeType();
        hdf::Type float_t = hdf::TypeMaker<float>::makeType();
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
        hdf::Type serr_t = hdf::TypeMaker<hdf::SerializableError>::makeType(htime_t, vstr_t);
        hdf::Type srr_t = hdf::TypeMaker<hdf::SerializableReadReq>::makeType(htime_t);
        hdf::Type stare_t = hdf::TypeMaker<hdf::SerializableTare>::makeType(htime_t);

        hdf::Group hostG{H5Gopen(file(), "host", H5P_DEFAULT)};
        if(hostG() < 0) throw std::runtime_error("No host group");

        hdf::vectorFromH5(hostG(), "txdata", host.txbytes, u8_t);

        std::vector<hdf::SerializableReadReq> sreqs;
        hdf::vectorFromH5(hostG(), "readRequests", sreqs, srr_t);
        host.readReqs.reserve(sreqs.size());
        for(const auto& rr : sreqs) host.readReqs.emplace_back(rr.toReadReq());

        std::vector<hdf::SerializableTare> stare;
        hdf::vectorFromH5(hostG(), "tares", stare, stare_t);
        host.tares.reserve(stare.size());
        for(const auto& st : stare) host.tares.emplace_back(st.toTareReq());

        hdf::Group group{H5Gopen(hostG(), "00", H5P_DEFAULT)};
        if(group() < 0) throw std::runtime_error("No 00 group");
        for(const auto& c : TestStateChannels::ALL_HCH) {
            if(c == TestStateChannels::H_TEST_ID) continue;
            hdf::Group idg{H5Gopen(group(), ToHex(c), H5P_DEFAULT)};
            if(idg() < 0) throw std::runtime_error(std::format("Could not open 00 group {}", ToHex(c)));

            switch(c) {
            case TestStateChannels::H_TEST_RUN_STATE:
                hdf::vectorFromH5(idg(), "testID", host.ctrl_uints[TestStateChannels::TESTID], u8_t);
                [[fallthrough]];

            case TestStateChannels::H_DSTREAM:
            case TestStateChannels::H_HEARTBEAT_TIME: {
                HardwareChannel ch = {TestStateChannels::TEST_STATE, c};
                hdf::vectorFromH5(idg(), "values", host.ctrl_uints[ch], u8_t);
                [[fallthrough]];
            }

            case TestStateChannels::H_HEARTBEAT:
            case TestStateChannels::H_TIME_RESET:
            case TestStateChannels::H_DEV_RESET: {
                HardwareChannel ch = {TestStateChannels::TEST_STATE, c};
                hdf::vectorFromH5(idg(), "times", host.ctrltimestamps[ch], htime_t);
                break;
            }

            default:
                break;
            }
        }

        group = hdf::Group{H5Gopen(hostG(), "03", H5P_DEFAULT)};
        if(group() < 0) throw std::runtime_error("No 03 group");
        hdf::vectorFromH5(group(), "times", host.ctrltimestamps[TestStateChannels::PROMPT], htime_t);
        hdf::vectorFromH5(group(), "00", host.act_floats[TestStateChannels::PROMPT], float_t);
        hdf::vectorFromH5(group(), "01", host.act_uints[TestStateChannels::PROMPT], u8_t);

        for(const auto& qual : quals) {
            if(qual.devclass >= RCP_DEVCLASS_TARGET_LOG) continue;

            group = hdf::Group{H5Gopen(hostG(), ToHex(qual.devclass), H5P_DEFAULT)};
            if(group() < 0) throw std::runtime_error(std::format("No {} group", ToHex(qual.devclass)));

            hdf::Group idg{H5Gopen(group(), ToHex(qual.id), H5P_DEFAULT)};
            if(idg() < 0) throw std::runtime_error(std::format("No host entry for {}", qual));

            hdf::vectorFromH5(idg(), "times", host.acttimestamps[qual], htime_t);

            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR: {
                hdf::vectorFromH5(idg(), "00", host.act_uints[qual], u8_t);
                break;
            }

            case RCP_DEVCLASS_STEPPER: {
                hdf::vectorFromH5(idg(), "00", host.act_uints[qual], u8_t);
                hdf::vectorFromH5(idg(), "01", host.act_floats[qual], float_t);
                break;
            }

            case RCP_DEVCLASS_ANGLED_ACTUATOR:
            case RCP_DEVCLASS_MOTOR: {
                hdf::vectorFromH5(idg(), "00", host.act_floats[qual], float_t);
                break;
            }

            default:
                break;
            }
        }
    }

    void EventLogBuilder_F1::parseTarget(const hdf::File& file, HostData& host, TargetData& target,
                                         const std::set<HardwareQualifier>& quals) {
        hdf::Type u8_t = hdf::TypeMaker<uint8_t>::makeType();
        hdf::Type float_t = hdf::TypeMaker<float>::makeType();
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
        hdf::Type ttime_t = hdf::TypeMaker<TargetTime>::makeType();
        hdf::Type ctime_t = hdf::TypeMaker<CombinedTime>::makeType(htime_t, ttime_t);

        hdf::Group targetG{H5Gopen(file(), "target", H5P_DEFAULT)};
        if(targetG() < 0) throw std::runtime_error("No target group");

        hdf::vectorFromH5(targetG(), "rxdata", target.rxbytes, u8_t);

        {
            hdf::Group group{H5Gopen(targetG(), "00", H5P_DEFAULT)};
            if(group() < 0) throw std::runtime_error("No target group 00");

            HardwareChannel ch = {TestStateChannels::TEST_STATE, 0};
            hdf::vectorFromH5(group(), "times", target.timestamps[ch], ctime_t);

            for(const auto& c : TestStateChannels::ALL_TCH) {
                ch.channel = c;
                hdf::vectorFromH5(group(), ToHex(c), target.uints[ch], u8_t);
            }
        }

        {
            hdf::Group group{H5Gopen(targetG(), "03", H5P_DEFAULT)};
            if(group() < 0) throw std::runtime_error("No target group 03");
            hdf::vectorFromH5(group(), "times", host.acttimestamps[TestStateChannels::PROMPT], htime_t);
            hdf::vectorFromH5(group(), "00", host.strings[TestStateChannels::PROMPT], vstr_t);
        }

        {
            hdf::Group group{H5Gopen(targetG(), "80", H5P_DEFAULT)};
            if(group() < 0) throw std::runtime_error("No target group 80");
            hdf::vectorFromH5(group(), "times", host.acttimestamps[TestStateChannels::TARGET_LOG], htime_t);
            hdf::vectorFromH5(group(), "00", host.strings[TestStateChannels::TARGET_LOG], vstr_t);
        }

        for(const auto& qual : quals) {
            hdf::Group group{H5Gopen(targetG(), ToHex(qual.devclass), H5P_DEFAULT)};
            if(group() < 0) throw std::runtime_error(std::format("No {} group", ToHex(qual.devclass)));

            hdf::Group idg{H5Gopen(group(), ToHex(qual.id), H5P_DEFAULT)};
            if(idg() < 0) throw std::runtime_error(std::format("No target entry for {}", qual));

            hdf::vectorFromH5(idg(), "times", target.timestamps[qual], ctime_t);

            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR:
            case RCP_DEVCLASS_BOOL_SENSOR: {
                HardwareChannel ch = {qual, 0};
                while(target.uints.contains(ch)) {
                    hdf::vectorFromH5(idg(), ToHex(ch.channel), target.uints[ch], u8_t);
                    ch.channel++;
                }

                break;
            }

            case RCP_DEVCLASS_STEPPER:
            case RCP_DEVCLASS_ANGLED_ACTUATOR:
            case RCP_DEVCLASS_MOTOR:
            case RCP_DEVCLASS_AM_PRESSURE:
            case RCP_DEVCLASS_TEMPERATURE:
            case RCP_DEVCLASS_PRESSURE_TRANSDUCER:
            case RCP_DEVCLASS_RELATIVE_HYGROMETER:
            case RCP_DEVCLASS_LOAD_CELL:
            case RCP_DEVCLASS_FLOW_METER:
            case RCP_DEVCLASS_ALTITUDE:
            case RCP_DEVCLASS_RADIO_STRENGTH:
            case RCP_DEVCLASS_POWERMON:
            case RCP_DEVCLASS_ACCELEROMETER:
            case RCP_DEVCLASS_GYROSCOPE:
            case RCP_DEVCLASS_MAGNETOMETER:
            case RCP_DEVCLASS_RPY:
            case RCP_DEVCLASS_GPS:
            case RCP_DEVCLASS_QUATERNION: {
                HardwareChannel ch = {qual, 0};
                while(target.floats.contains(ch)) {
                    hdf::vectorFromH5(idg(), ToHex(ch.channel), target.floats[ch], float_t);
                    ch.channel++;
                }
                break;
            }

            default:
                break;
            }
        }
    }
} // namespace LRI::RCI
