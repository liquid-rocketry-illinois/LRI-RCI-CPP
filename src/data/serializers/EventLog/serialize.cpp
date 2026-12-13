#include "data/EventLog.h"

#include <filesystem>
#include <string>

#include "data/hdf_utils.h"
#include "utils.h"

#define U8ToHex(num) std::format("{:02X}", num).c_str()
#define ToHex(devclass) U8ToHex(static_cast<uint8_t>(devclass))

namespace {
    using namespace LRI::RCI;
    void serializeHost(const EventLog* elog, const hdf::File& file, const std::vector<hdf::SerializableHWQ>& squals) {
        hdf::Type u8_t = hdf::TypeMaker<uint8_t>::makeType();
        hdf::Type float_t = hdf::TypeMaker<float>::makeType();
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
        hdf::Type serr_t = hdf::TypeMaker<hdf::SerializableError>::makeType(htime_t, vstr_t);
        hdf::Type srr_t = hdf::TypeMaker<hdf::SerializableReadReq>::makeType(htime_t);
        hdf::Type stare_t = hdf::TypeMaker<hdf::SerializableTare>::makeType(htime_t);

        hdf::Group hostG{H5Gcreate(file(), "host", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        hdf::vectorIntoH5(hostG(), "txdata", *elog->getTXBytes(), u8_t);

        std::vector<hdf::SerializableError> serrs;
        const EventLog::ErrorList* el = elog->getErrors();
        serrs.reserve(el->size());
        for(const auto& e : *el) serrs.emplace_back(e);
        vectorIntoH5(hostG(), "errors", serrs, serr_t);

        std::vector<hdf::SerializableReadReq> reqs;
        const EventLog::ReadRequestsList* rr = elog->getReadRequests();
        reqs.reserve(rr->size());
        for(const auto& r : *rr) reqs.emplace_back(r);
        vectorIntoH5(hostG(), "readRequests", reqs, srr_t);

        std::vector<hdf::SerializableTare> treqs;
        const EventLog::TareList* tl = elog->getRequestedTares();
        treqs.reserve(tl->size());
        for(const auto& t : *tl) treqs.emplace_back(t);
        vectorIntoH5(hostG(), "tares", treqs, stare_t);

        hdf::Group group{H5Gcreate(hostG(), "00", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        for(const auto& c : TestStateChannels::ALL_HCH) {
            if(c == TestStateChannels::H_TEST_ID) continue;
            hdf::Group idg{H5Gcreate(group(), ToHex(c), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
            EventLog::HostUint hudata = elog->getHostTestStateChannel(c);
            hdf::Space space = hdf::spaceFromVector(*hudata.times);
            hdf::vectorIntoH5(idg(), "times", *hudata.times, htime_t, space);
            if(hudata.values != nullptr) hdf::vectorIntoH5(idg(), "values", *hudata.values, u8_t, space);

            if(c == TestStateChannels::H_TEST_RUN_STATE)
                hdf::vectorIntoH5(idg(), "testID", *elog->getRequestedTestStartIDs(), u8_t);
        }

        group = hdf::Group{H5Gcreate(hostG(), "03", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        EventLog::PromptResponse prs = elog->getPromptResponses();
        hdf::Space space = hdf::spaceFromVector(*prs.times);
        hdf::vectorIntoH5(group(), "times", *prs.times, htime_t, space);
        hdf::vectorIntoH5(group(), "00", *prs.floatResp, float_t, space);
        hdf::vectorIntoH5(group(), "01", *prs.boolResp, u8_t, space);

        uint8_t prevClass = RCP_DEVCLASS_AMALGAMATE;
        for(size_t i = 0; i < squals.size(); i++) {
            auto& qual = squals[i];

            // For now, only devclasses with values < 0x80 are writable
            if(qual.devclass >= RCP_DEVCLASS_TARGET_LOG) continue;

            if(qual.devclass != prevClass) {
                group = hdf::Group{H5Gcreate(hostG(), ToHex(qual.devclass), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
                prevClass = qual.devclass;
            }

            hdf::Group idg{H5Gcreate(group(), ToHex(qual.id), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR: {
                EventLog::HostUint hudata = elog->getRequestedDActWrites(qual.id);
                space = hdf::spaceFromVector(*hudata.times);
                hdf::vectorIntoH5(idg(), "times", *hudata.times, htime_t, space);
                hdf::vectorIntoH5(idg(), "00", *hudata.values, u8_t, space);
                break;
            }

            case RCP_DEVCLASS_STEPPER: {
                EventLog::StepperWritesList sdata = elog->getRequestedStepperWrites(qual.id);
                space = hdf::spaceFromVector(*sdata.times);
                hdf::vectorIntoH5(idg(), "times", *sdata.times, htime_t, space);
                hdf::vectorIntoH5(idg(), "00", *sdata.modes, u8_t, space);
                hdf::vectorIntoH5(idg(), "01", *sdata.values, float_t, space);
                break;
            }

            case RCP_DEVCLASS_ANGLED_ACTUATOR:
            case RCP_DEVCLASS_MOTOR: {
                EventLog::HostFloat fdata = qual.devclass == RCP_DEVCLASS_ANGLED_ACTUATOR
                    ? elog->getRequestedAActWrites(qual.id)
                    : elog->getRequestedMotorWrites(qual.id);

                space = hdf::spaceFromVector(*fdata.times);
                hdf::vectorIntoH5(idg(), "times", *fdata.times, htime_t, space);
                hdf::vectorIntoH5(idg(), "00", *fdata.values, float_t, space);
                break;
            }

            default:
                break;
            }
        }
    }

    void serializeTarget(const EventLog* elog, const hdf::File& file, const std::vector<hdf::SerializableHWQ>& squals) {
        hdf::Type u8_t = hdf::TypeMaker<uint8_t>::makeType();
        hdf::Type float_t = hdf::TypeMaker<float>::makeType();
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
        hdf::Type ttime_t = hdf::TypeMaker<TargetTime>::makeType();
        hdf::Type ctime_t = hdf::TypeMaker<CombinedTime>::makeType(htime_t, ttime_t);

        hdf::Group targetG{H5Gcreate(file(), "target", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        hdf::vectorIntoH5(targetG(), "rxdata", *elog->getRXBytes(), u8_t);

        hdf::Group group{H5Gcreate(targetG(), "00", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        // Since all channels have the same number of elements, we can make a common space from the times array
        EventLog::TargetUint testData = elog->getTestInformation(0);
        hdf::Space space = hdf::spaceFromVector(*testData.times);
        hdf::vectorIntoH5(group(), "times", *testData.times, ctime_t, space);
        for(const auto& c : TestStateChannels::ALL_TCH) {
            testData = elog->getTestInformation(c);
            hdf::vectorIntoH5(group(), ToHex(c), *testData.values, u8_t, space);
        }

        group = hdf::Group{H5Gcreate(targetG(), "03", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        EventLog::HostString hsdata = elog->getPromptRequests();
        space = hdf::spaceFromVector(*hsdata.times);
        hdf::vectorIntoH5(group(), "times", *hsdata.times, htime_t, space);
        hdf::vectorIntoH5(group(), "00", hdf::cstrVector(*hsdata.values), vstr_t, space);

        group = hdf::Group{H5Gcreate(targetG(), "80", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        hsdata = elog->getLogs();
        space = hdf::spaceFromVector(*hsdata.times);
        hdf::vectorIntoH5(group(), "times", *hsdata.times, htime_t, space);
        hdf::vectorIntoH5(group(), "00", hdf::cstrVector(*hsdata.values), vstr_t, space);

        // Ordinarily we would need to close the group, however the loop below will close the group on the first
        // iteration
        // H5Gclose(group);

        uint8_t prevclass = RCP_DEVCLASS_AMALGAMATE;
        for(size_t i = 0; i < squals.size(); i++) {
            const auto& qual = squals[i];
            // Since quals is sorted based on devclass first, we will have all quals of a particular class in a
            // contiguous stream

            if(qual.devclass != prevclass) {
                group = hdf::Group{H5Gcreate(targetG(), ToHex(qual.devclass), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
                prevclass = qual.devclass;
            }

            hdf::Group idg{H5Gcreate(group(), U8ToHex(qual.id), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

            // The worst switch youve ever seen, all to dispatch based on the underlying devclass type
            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR:
            case RCP_DEVCLASS_BOOL_SENSOR: {
                HardwareChannel ch = {static_cast<RCP_DeviceClass>(qual.devclass), qual.id, 0};
                EventLog::TargetUint data = elog->getChannelUintData(ch);
                space = hdf::spaceFromVector(*data.times);
                hdf::vectorIntoH5(idg(), "times", *data.times, ctime_t, space);

                while(data.times != nullptr) {
                    hdf::vectorIntoH5(idg(), ToHex(ch.channel), *data.values, u8_t, space);
                    ch.channel++;
                    data = elog->getChannelUintData(ch);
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
                HardwareChannel ch = {static_cast<RCP_DeviceClass>(qual.devclass), qual.id, 0};
                EventLog::TargetFloat data = elog->getChannelFloatData(ch);
                space = hdf::spaceFromVector(*data.times);
                hdf::vectorIntoH5(idg(), "times", *data.times, ctime_t, space);

                while(data.times != nullptr) {
                    hdf::vectorIntoH5(idg(), ToHex(ch.channel), *data.values, float_t, space);
                    ch.channel++;
                    data = elog->getChannelFloatData(ch);
                }

                break;
            }

            default:
                continue;
            }
        }
    }
} // namespace

namespace LRI::RCI {
    void EventLog::serialize(const std::string& hdf) const {
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type hwq_t = hdf::TypeMaker<hdf::SerializableHWQ>::makeType(vstr_t);

        std::filesystem::path hdfPath = getRoamingFolder() / "exports" / hdf;

        hdf::File file{H5Fcreate(hdfPath.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT)};

        std::vector<hdf::SerializableHWQ> squals;
        squals.reserve(registeredQuals.size());
        for(auto& qual : registeredQuals) squals.emplace_back(qual, qualNames.at(qual).c_str());
        std::sort(squals.begin(), squals.end());
        hdf::vectorIntoH5(file(), "registeredQuals", squals, hwq_t);

        hdf::strIntoH5(file(), "tconfig", jsonText, vstr_t);
        hdf::strIntoH5(file(), "format", "0", vstr_t);

        serializeHost(this, file, squals);
        serializeTarget(this, file, squals);
    }

    class ELogBuilder {
    public:
        static void parseHost(EventLog* elog, const hdf::File& file, const std::vector<hdf::SerializableHWQ>& squals) {
            hdf::Type u8_t = hdf::TypeMaker<uint8_t>::makeType();
            hdf::Type float_t = hdf::TypeMaker<float>::makeType();
            hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
            hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
            hdf::Type serr_t = hdf::TypeMaker<hdf::SerializableError>::makeType(htime_t, vstr_t);
            hdf::Type srr_t = hdf::TypeMaker<hdf::SerializableReadReq>::makeType(htime_t);
            hdf::Type stare_t = hdf::TypeMaker<hdf::SerializableTare>::makeType(htime_t);

            hdf::Group hostG{H5Gopen(file(), "host", H5P_DEFAULT)};
            if(hostG() < 0) throw std::runtime_error("No host group");

            hdf::vectorFromH5(hostG(), "txdata", elog->txbytes, u8_t);

            std::vector<hdf::SerializableError> serrs;
            hdf::vectorFromH5(hostG(), "errors", serrs, serr_t);
            elog->errors.reserve(serrs.size());
            for(const auto& se : serrs) elog->errors.emplace_back(se.toError());

            std::vector<hdf::SerializableReadReq> sreqs;
            hdf::vectorFromH5(hostG(), "readRequests", sreqs, srr_t);
            elog->host.readReqs.reserve(sreqs.size());
            for(const auto& rr : sreqs) elog->host.readReqs.emplace_back(rr.toReadReq());

            std::vector<hdf::SerializableTare> stare;
            hdf::vectorFromH5(hostG(), "tares", stare, stare_t);
            elog->host.tares.reserve(stare.size());
            for(const auto& st : stare) elog->host.tares.emplace_back(st.toTareReq());

            hdf::Group group{H5Gopen(hostG(), "00", H5P_DEFAULT)};
            if(group() < 0) throw std::runtime_error("No 00 group");
            for(const auto& c : TestStateChannels::ALL_HCH) {
                if(c == TestStateChannels::H_TEST_ID) continue;
                hdf::Group idg{H5Gopen(group(), ToHex(c), H5P_DEFAULT)};
                if(idg() < 0) throw std::runtime_error(std::format("Could not open 00 group {}", ToHex(c)));

                switch(c) {
                case TestStateChannels::H_TEST_RUN_STATE:
                    hdf::vectorFromH5(idg(), "testID", elog->host.ctrl_uints[TestStateChannels::TESTID], u8_t);
                    [[fallthrough]];

                case TestStateChannels::H_DSTREAM:
                case TestStateChannels::H_HEARTBEAT_TIME: {
                    HardwareChannel ch = {TestStateChannels::TEST_STATE, c};
                    hdf::vectorFromH5(idg(), "values", elog->host.ctrl_uints[ch], u8_t);
                    [[fallthrough]];
                }

                case TestStateChannels::H_HEARTBEAT:
                case TestStateChannels::H_TIME_RESET:
                case TestStateChannels::H_DEV_RESET: {
                    HardwareChannel ch = {TestStateChannels::TEST_STATE, c};
                    hdf::vectorFromH5(idg(), "times", elog->host.ctrltimestamps[ch], htime_t);
                    break;
                }

                default:
                    break;
                }
            }

            group = hdf::Group{H5Gopen(hostG(), "03", H5P_DEFAULT)};
            if(group() < 0) throw std::runtime_error("No 03 group");
            hdf::vectorFromH5(group(), "times", elog->host.ctrltimestamps[TestStateChannels::PROMPT], htime_t);
            hdf::vectorFromH5(group(), "00", elog->host.act_floats[TestStateChannels::PROMPT], float_t);
            hdf::vectorFromH5(group(), "01", elog->host.act_uints[TestStateChannels::PROMPT], u8_t);

            for(const auto& qual : elog->registeredQuals) {
                if(qual.devclass >= RCP_DEVCLASS_TARGET_LOG) continue;

                group = hdf::Group{H5Gopen(hostG(), ToHex(qual.devclass), H5P_DEFAULT)};
                if(group() < 0) throw std::runtime_error(std::format("No {} group", ToHex(qual.devclass)));

                hdf::Group idg{H5Gopen(group(), ToHex(qual.id), H5P_DEFAULT)};
                if(idg() < 0) throw std::runtime_error(std::format("No host entry for {}", qual));

                hdf::vectorFromH5(idg(), "times", elog->host.acttimestamps[qual], htime_t);

                switch(qual.devclass) {
                case RCP_DEVCLASS_DISCRETE_ACTUATOR: {
                    hdf::vectorFromH5(idg(), "00", elog->host.act_uints[qual], u8_t);
                    break;
                }

                case RCP_DEVCLASS_STEPPER: {
                    hdf::vectorFromH5(idg(), "00", elog->host.act_uints[qual], u8_t);
                    hdf::vectorFromH5(idg(), "01", elog->host.act_floats[qual], float_t);
                    break;
                }

                case RCP_DEVCLASS_ANGLED_ACTUATOR:
                case RCP_DEVCLASS_MOTOR: {
                    hdf::vectorFromH5(idg(), "00", elog->host.act_floats[qual], float_t);
                    break;
                }

                default:
                    break;
                }
            }
        }

        static void parseTarget(EventLog* elog, const hdf::File& file,
                                const std::vector<hdf::SerializableHWQ>& squals) {
            hdf::Type u8_t = hdf::TypeMaker<uint8_t>::makeType();
            hdf::Type float_t = hdf::TypeMaker<float>::makeType();
            hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
            hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
            hdf::Type ttime_t = hdf::TypeMaker<TargetTime>::makeType();
            hdf::Type ctime_t = hdf::TypeMaker<CombinedTime>::makeType(htime_t, ttime_t);

            hdf::Group targetG{H5Gopen(file(), "target", H5P_DEFAULT)};
            if(targetG() < 0) throw std::runtime_error("No target group");

            hdf::vectorFromH5(targetG(), "rxdata", elog->rxbytes, u8_t);

            {
                hdf::Group group{H5Gopen(targetG(), "00", H5P_DEFAULT)};
                if(group() < 0) throw std::runtime_error("No target group 00");

                HardwareChannel ch = {TestStateChannels::TEST_STATE, 0};
                hdf::vectorFromH5(group(), "times", elog->target.timestamps[ch], ctime_t);

                for(const auto& c : TestStateChannels::ALL_TCH) {
                    ch.channel = c;
                    hdf::vectorFromH5(group(), ToHex(c), elog->target.uints[ch], u8_t);
                }
            }

            {
                hdf::Group group{H5Gopen(targetG(), "03", H5P_DEFAULT)};
                if(group() < 0) throw std::runtime_error("No target group 03");
                hdf::vectorFromH5(group(), "times", elog->host.acttimestamps[TestStateChannels::PROMPT], htime_t);
                hdf::vectorFromH5(group(), "00", elog->host.strings[TestStateChannels::PROMPT], vstr_t);
            }

            {
                hdf::Group group{H5Gopen(targetG(), "80", H5P_DEFAULT)};
                if(group() < 0) throw std::runtime_error("No target group 80");
                hdf::vectorFromH5(group(), "times", elog->host.acttimestamps[TestStateChannels::TARGET_LOG], htime_t);
                hdf::vectorFromH5(group(), "00", elog->host.strings[TestStateChannels::TARGET_LOG], vstr_t);
            }

            for(const auto& qual : elog->registeredQuals) {
                hdf::Group group{H5Gopen(targetG(), ToHex(qual.devclass), H5P_DEFAULT)};
                if(group() < 0) throw std::runtime_error(std::format("No {} group", ToHex(qual.devclass)));

                hdf::Group idg{H5Gopen(group(), ToHex(qual.id), H5P_DEFAULT)};
                if(idg() < 0) throw std::runtime_error(std::format("No target entry for {}", qual));

                hdf::vectorFromH5(idg(), "times", elog->target.timestamps[qual], ctime_t);

                switch(qual.devclass) {
                case RCP_DEVCLASS_DISCRETE_ACTUATOR:
                case RCP_DEVCLASS_BOOL_SENSOR: {
                    HardwareChannel ch = {qual, 0};
                    while(elog->target.uints.contains(ch)) {
                        hdf::vectorFromH5(idg(), ToHex(ch.channel), elog->target.uints[ch], u8_t);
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
                    while(elog->target.floats.contains(ch)) {
                        hdf::vectorFromH5(idg(), ToHex(ch.channel), elog->target.floats[ch], float_t);
                        ch.channel++;
                    }
                    break;
                }

                default:
                    break;
                }
            }
        }

        static void fromFile(EventLog* elog, const std::filesystem::path& hdf) {
            hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
            hdf::Type hwq_t = hdf::TypeMaker<hdf::SerializableHWQ>::makeType(vstr_t);

            hdf::File file{H5Fopen(hdf.string().c_str(), H5F_ACC_RDONLY, H5P_DEFAULT)};
            if(file() < 0) throw std::runtime_error("Failed to open file");

            try {
                std::string fver;
                hdf::strFromH5(file(), "format", fver, vstr_t);
                if(fver != "0") throw std::runtime_error(std::format("Unknown format version: {}", fver));
            }

            catch(const std::runtime_error& e) {
                throw std::runtime_error(std::format("Error parsing version format: {}", e.what()));
            }

            std::vector<hdf::SerializableHWQ> squals;
            hdf::vectorFromH5(file(), "registeredQuals", squals, hwq_t);
            for(const auto& sq : squals) elog->createDevice(sq.toQual(), std::string(sq.name));

            hdf::strFromH5(file(), "tconfig", elog->jsonText, vstr_t);

            parseHost(elog, file, squals);
            parseTarget(elog, file, squals);
        }
    };

    EventLog::EventLog(const std::filesystem::path& hdf) : EventLog() { ELogBuilder::fromFile(this, hdf); }
} // namespace LRI::RCI


/*
HDF Format:
root/
 |- registeredQuals (qual type)
 |- tconfig (string)
 |- format (string) = "0"
 |- host/
   |- txdata (uint8)
   |- errors
   |- readRequests
   |- tares/ - missing for now
     |- times (htime)
     |- offsets (float)
   |- 0/
     |- <for each test state channel>/
       |- times (htime)
       |- data (if necessary, uint8)
   |- 3/
     |- times (htime)
     |- float response
     |- uint response
   |- <all other device classes>/
     |- times (htime)
     |- control values
 |- target/
   |- rxdata (uint8)
   |- 0/
     |- <for each test state channel>
       |- times (ctime)
       |- value
   |- 3/
     |- times (ctime)
     |- value (string)
   |- 80/
     |- times (ctime)
     |- value (string)
   |- <for all other classes>/
     |- times (ctime)
     |- value (uint, float)
 */
