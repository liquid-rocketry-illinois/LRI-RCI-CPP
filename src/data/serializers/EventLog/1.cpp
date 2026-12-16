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
        std::set<HardwareQualifier> quals;
        std::map<HardwareQualifier, std::string> qnames;

        hdf::qualsFromH5(file(), "registeredQuals", quals, qnames);
        for(const auto& qual : quals) elog->createDevice(qual, qnames[qual]);
    }

    void EventLogBuilder_F1::parseMeta(const hdf::File& file, Meta& meta) {
        hdf::getScalarAttribute(file(), "tconfig", meta.jsonText);
        hdf::vectorFromH5(file(), "errors", meta.errors);
    }

    void EventLogBuilder_F1::parseHost(const hdf::File& file, HostData& host,
                                       const std::set<HardwareQualifier>& quals) {
        hdf::Group hostG{H5Gopen(file(), "host", H5P_DEFAULT)};
        if(hostG() < 0) throw hdf::ElementNE("host");

        hdf::vectorFromH5(hostG(), "txdata", host.txbytes);
        hdf::vectorFromH5(hostG(), "readRequests", host.readReqs);
        hdf::vectorFromH5(hostG(), "tares", host.tares);

        hdf::Group group{H5Gopen(hostG(), "00", H5P_DEFAULT)};
        if(group() < 0) throw hdf::ElementNE("00");
        for(const auto& c : TestStateChannels::ALL_HCH) {
            if(c == TestStateChannels::H_TEST_ID) continue;
            std::string subgroup = ToHex(c);
            hdf::Group idg{H5Gopen(group(), subgroup.c_str(), H5P_DEFAULT)};
            if(idg() < 0) throw hdf::ElementNE(subgroup);

            switch(c) {
            case TestStateChannels::H_TEST_RUN_STATE:
                hdf::vectorFromH5(idg(), "testID", host.ctrl_uints[TestStateChannels::TESTID]);
                [[fallthrough]];

            case TestStateChannels::H_DSTREAM:
            case TestStateChannels::H_HEARTBEAT_TIME: {
                HardwareChannel ch = {TestStateChannels::TEST_STATE, c};
                hdf::vectorFromH5(idg(), "values", host.ctrl_uints[ch]);
                [[fallthrough]];
            }

            case TestStateChannels::H_HEARTBEAT:
            case TestStateChannels::H_TIME_RESET:
            case TestStateChannels::H_DEV_RESET: {
                HardwareChannel ch = {TestStateChannels::TEST_STATE, c};
                hdf::vectorFromH5(idg(), "times", host.ctrltimestamps[ch]);
                break;
            }

            default:
                break;
            }
        }

        group = hdf::Group{H5Gopen(hostG(), "03", H5P_DEFAULT)};
        if(group() < 0) throw hdf::ElementNE("03");
        hdf::vectorFromH5(group(), "times", host.ctrltimestamps[TestStateChannels::PROMPT]);
        hdf::vectorFromH5(group(), "00", host.act_floats[TestStateChannels::PROMPT]);
        hdf::vectorFromH5(group(), "01", host.act_uints[TestStateChannels::PROMPT]);

        for(const auto& qual : quals) {
            if(qual.devclass >= RCP_DEVCLASS_TARGET_LOG) continue;
            std::string gname = ToHex(qual.devclass);

            group = hdf::Group{H5Gopen(hostG(), gname.c_str(), H5P_DEFAULT)};
            if(group() < 0) throw hdf::ElementNE(gname);

            std::string subgroup = ToHex(qual.id);
            hdf::Group idg{H5Gopen(group(), subgroup.c_str(), H5P_DEFAULT)};
            if(idg() < 0) throw hdf::ElementNE(subgroup);

            hdf::vectorFromH5(idg(), "times", host.acttimestamps[qual]);

            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR: {
                hdf::vectorFromH5(idg(), "00", host.act_uints[qual]);
                break;
            }

            case RCP_DEVCLASS_STEPPER: {
                hdf::vectorFromH5(idg(), "00", host.act_uints[qual]);
                hdf::vectorFromH5(idg(), "01", host.act_floats[qual]);
                break;
            }

            case RCP_DEVCLASS_ANGLED_ACTUATOR:
            case RCP_DEVCLASS_MOTOR: {
                hdf::vectorFromH5(idg(), "00", host.act_floats[qual]);
                break;
            }

            default:
                break;
            }
        }
    }

    void EventLogBuilder_F1::parseTarget(const hdf::File& file, HostData& host, TargetData& target,
                                         const std::set<HardwareQualifier>& quals) {
        hdf::Group targetG{H5Gopen(file(), "target", H5P_DEFAULT)};
        if(targetG() < 0) throw hdf::ElementNE("target");

        hdf::vectorFromH5(targetG(), "rxdata", target.rxbytes);

        {
            hdf::Group group{H5Gopen(targetG(), "00", H5P_DEFAULT)};
            if(group() < 0) throw hdf::ElementNE("00");

            HardwareChannel ch = {TestStateChannels::TEST_STATE, 0};
            hdf::vectorFromH5(group(), "times", target.timestamps[ch]);

            for(const auto& c : TestStateChannels::ALL_TCH) {
                ch.channel = c;
                hdf::vectorFromH5(group(), ToHex(c).c_str(), target.uints[ch]);
            }
        }

        {
            hdf::Group group{H5Gopen(targetG(), "03", H5P_DEFAULT)};
            if(group() < 0) throw hdf::ElementNE("03");
            hdf::vectorFromH5(group(), "times", host.acttimestamps[TestStateChannels::PROMPT]);
            hdf::vectorFromH5(group(), "00", host.strings[TestStateChannels::PROMPT]);
        }

        {
            hdf::Group group{H5Gopen(targetG(), "80", H5P_DEFAULT)};
            if(group() < 0) throw hdf::ElementNE("80");
            hdf::vectorFromH5(group(), "times", host.acttimestamps[TestStateChannels::TARGET_LOG]);
            hdf::vectorFromH5(group(), "00", host.strings[TestStateChannels::TARGET_LOG]);
        }

        for(const auto& qual : quals) {
            std::string gname = ToHex(qual.devclass);
            hdf::Group group{H5Gopen(targetG(), gname.c_str(), H5P_DEFAULT)};
            if(group() < 0) throw hdf::ElementNE(gname);

            std::string subgroup = ToHex(qual.id);
            hdf::Group idg{H5Gopen(group(), subgroup.c_str(), H5P_DEFAULT)};
            if(idg() < 0) throw hdf::ElementNE(subgroup);

            hdf::vectorFromH5(idg(), "times", target.timestamps[qual]);

            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR:
            case RCP_DEVCLASS_BOOL_SENSOR: {
                HardwareChannel ch = {qual, 0};
                while(target.uints.contains(ch)) {
                    hdf::vectorFromH5(idg(), ToHex(ch.channel).c_str(), target.uints[ch]);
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
                    hdf::vectorFromH5(idg(), ToHex(ch.channel).c_str(), target.floats[ch]);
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
