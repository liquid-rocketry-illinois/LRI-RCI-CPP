#include "data/EventLog.h"

#include <filesystem>
#include <string>

#include "data/hdf_utils.h"
#include "data/serializers/EventLogHelpers.h"
#include "utils.h"

namespace {
    using namespace LRI::RCI;
    void serializeHost(const EventLog* elog, const hdf::File& file, const std::vector<HardwareQualifier>& sortedQuals) {
        hdf::Group hostG{H5Gcreate(file(), "host", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        hdf::vectorIntoH5(hostG(), "txdata", *elog->getTXBytes());
        hdf::vectorIntoH5(hostG(), "readRequests", *elog->getReadRequests());
        hdf::vectorIntoH5(hostG(), "tares", *elog->getRequestedTares());

        hdf::Group group{H5Gcreate(hostG(), "00", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        for(const auto& c : TestStateChannels::ALL_HCH) {
            if(c == TestStateChannels::H_TEST_ID) continue;
            hdf::Group idg{H5Gcreate(group(), ToHex(c).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
            EventLog::HostUint hudata = elog->getHostTestStateChannel(c);
            hdf::Space space = hdf::spaceFromVector(*hudata.times);
            hdf::vectorIntoH5(idg(), "times", *hudata.times, space);
            if(hudata.values != nullptr) hdf::vectorIntoH5(idg(), "values", *hudata.values, space);

            if(c == TestStateChannels::H_TEST_RUN_STATE)
                hdf::vectorIntoH5(idg(), "testID", *elog->getRequestedTestStartIDs());
        }

        group = hdf::Group{H5Gcreate(hostG(), "03", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        EventLog::PromptResponse prs = elog->getPromptResponses();
        hdf::Space space = hdf::spaceFromVector(*prs.times);
        hdf::vectorIntoH5(group(), "times", *prs.times, space);
        hdf::vectorIntoH5(group(), "00", *prs.floatResp, space);
        hdf::vectorIntoH5(group(), "01", *prs.boolResp, space);

        uint8_t prevClass = RCP_DEVCLASS_AMALGAMATE;
        for(size_t i = 0; i < sortedQuals.size(); i++) {
            auto& qual = sortedQuals[i];

            // For now, only devclasses with values < 0x80 are writable
            if(qual.devclass >= RCP_DEVCLASS_TARGET_LOG) continue;

            if(qual.devclass != prevClass) {
                group = hdf::Group{H5Gcreate(hostG(), ToHex(qual.devclass).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
                prevClass = qual.devclass;
            }

            hdf::Group idg{H5Gcreate(group(), ToHex(qual.id).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR: {
                EventLog::HostUint hudata = elog->getRequestedDActWrites(qual.id);
                space = hdf::spaceFromVector(*hudata.times);
                hdf::vectorIntoH5(idg(), "times", *hudata.times, space);
                hdf::vectorIntoH5(idg(), "00", *hudata.values, space);
                break;
            }

            case RCP_DEVCLASS_STEPPER: {
                EventLog::StepperWritesList sdata = elog->getRequestedStepperWrites(qual.id);
                space = hdf::spaceFromVector(*sdata.times);
                hdf::vectorIntoH5(idg(), "times", *sdata.times, space);
                hdf::vectorIntoH5(idg(), "00", *sdata.modes, space);
                hdf::vectorIntoH5(idg(), "01", *sdata.values, space);
                break;
            }

            case RCP_DEVCLASS_ANGLED_ACTUATOR:
            case RCP_DEVCLASS_MOTOR: {
                EventLog::HostFloat fdata = qual.devclass == RCP_DEVCLASS_ANGLED_ACTUATOR
                    ? elog->getRequestedAActWrites(qual.id)
                    : elog->getRequestedMotorWrites(qual.id);

                space = hdf::spaceFromVector(*fdata.times);
                hdf::vectorIntoH5(idg(), "times", *fdata.times, space);
                hdf::vectorIntoH5(idg(), "00", *fdata.values, space);
                break;
            }

            default:
                break;
            }
        }
    }

    void serializeTarget(const EventLog* elog, const hdf::File& file, const std::vector<HardwareQualifier>& sortedQuals) {
        hdf::Group targetG{H5Gcreate(file(), "target", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        hdf::vectorIntoH5(targetG(), "rxdata", *elog->getRXBytes());

        hdf::Group group{H5Gcreate(targetG(), "00", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        // Since all channels have the same number of elements, we can make a common space from the times array
        EventLog::TargetUint testData = elog->getTestInformation(0);
        hdf::Space space = hdf::spaceFromVector(*testData.times);
        hdf::vectorIntoH5(group(), "times", *testData.times, space);
        for(const auto& c : TestStateChannels::ALL_TCH) {
            testData = elog->getTestInformation(c);
            hdf::vectorIntoH5(group(), ToHex(c).c_str(), *testData.values, space);
        }

        group = hdf::Group{H5Gcreate(targetG(), "03", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        EventLog::HostString hsdata = elog->getPromptRequests();
        space = hdf::spaceFromVector(*hsdata.times);
        hdf::vectorIntoH5(group(), "times", *hsdata.times, space);
        hdf::vectorIntoH5(group(), "00", *hsdata.values, space);

        group = hdf::Group{H5Gcreate(targetG(), "80", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        hsdata = elog->getLogs();
        space = hdf::spaceFromVector(*hsdata.times);
        hdf::vectorIntoH5(group(), "times", *hsdata.times, space);
        hdf::vectorIntoH5(group(), "00", *hsdata.values, space);

        // Ordinarily we would need to close the group, however the loop below will close the group on the first
        // iteration
        // H5Gclose(group);

        uint8_t prevclass = RCP_DEVCLASS_AMALGAMATE;
        for(size_t i = 0; i < sortedQuals.size(); i++) {
            const auto& qual = sortedQuals[i];
            // Since quals is sorted based on devclass first, we will have all quals of a particular class in a
            // contiguous stream

            if(qual.devclass != prevclass) {
                group = hdf::Group{H5Gcreate(targetG(), ToHex(qual.devclass).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
                prevclass = qual.devclass;
            }

            hdf::Group idg{H5Gcreate(group(), U8ToHex(qual.id).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

            // The worst switch youve ever seen, all to dispatch based on the underlying devclass type
            switch(qual.devclass) {
            case RCP_DEVCLASS_DISCRETE_ACTUATOR:
            case RCP_DEVCLASS_BOOL_SENSOR: {
                HardwareChannel ch = {static_cast<RCP_DeviceClass>(qual.devclass), qual.id, 0};
                EventLog::TargetUint data = elog->getChannelUintData(ch);
                space = hdf::spaceFromVector(*data.times);
                hdf::vectorIntoH5(idg(), "times", *data.times, space);

                while(data.times != nullptr) {
                    hdf::vectorIntoH5(idg(), ToHex(ch.channel).c_str(), *data.values, space);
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
                hdf::vectorIntoH5(idg(), "times", *data.times, space);

                while(data.times != nullptr) {
                    hdf::vectorIntoH5(idg(), ToHex(ch.channel).c_str(), *data.values, space);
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
        hdf::disableHDFErrorPrinting();

        std::filesystem::path hdfPath = getRoamingFolder() / "exports" / hdf;

        hdf::File file{H5Fcreate(hdfPath.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT)};
        if(file() < 0) throw hdf::FileIOError(hdfPath);

        hdf::qualsIntoH5(file(), "registeredQuals", meta.registeredQuals, meta.qualNames);

        hdf::addScalarAttribute(file(), "format", hdf::LATEST_FMT_VER);
        hdf::addScalarAttribute(file(), "tconfig", meta.jsonText);

        hdf::vectorIntoH5(file(), "errors", meta.errors);

        std::vector<HardwareQualifier> sortedQuals;
        sortedQuals.reserve(meta.registeredQuals.size());
        for(const auto& qual : meta.registeredQuals) sortedQuals.push_back(qual);
        std::sort(sortedQuals.begin(), sortedQuals.end());

        serializeHost(this, file, sortedQuals);
        serializeTarget(this, file, sortedQuals);
    }

    EventLog* EventLog::fromFile(const std::filesystem::path& hdf) {
        hdf::disableHDFErrorPrinting();

        hdf::File file{H5Fopen(hdf.string().c_str(), H5F_ACC_RDONLY, H5P_DEFAULT)};
        if(file() < 0) throw hdf::FileIOError(hdf);

        hdf::FormatVersion fver;
        hdf::getScalarAttribute(file(), "format", fver);

        // Dispatch to the correct version handler

        if(fver != 1) throw hdf::FormatError(fver);
        return new EventLogBuilder_F1(file);
    }
} // namespace LRI::RCI


/*
HDF Format:
root/
 |- registeredQuals (qual type)
 |- tconfig (string, attribute)
 |- format (u64, attribute) = 1
 |- errors
 |- host/
   |- txdata (uint8)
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
