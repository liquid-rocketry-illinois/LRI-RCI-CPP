#include "data/EventLog.h"

#include <filesystem>
#include <string>

#include "data/hdf_utils.h"
#include "data/serializers/EventLogHelpers.h"
#include "utils.h"

namespace {
    using namespace LRI::RCI;
    void serializeHost(const EventLog* elog, const hdf::File& file, const std::vector<hdf::SerializableHWQ>& squals) {
        hdf::Type u8_t = hdf::TypeMaker<uint8_t>::makeType();
        hdf::Type float_t = hdf::TypeMaker<float>::makeType();
        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
        hdf::Type srr_t = hdf::TypeMaker<hdf::SerializableReadReq>::makeType(htime_t);
        hdf::Type stare_t = hdf::TypeMaker<hdf::SerializableTare>::makeType(htime_t);

        hdf::Group hostG{H5Gcreate(file(), "host", H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        hdf::vectorIntoH5(hostG(), "txdata", *elog->getTXBytes(), u8_t);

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
            hdf::Group idg{H5Gcreate(group(), ToHex(c).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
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
                group = hdf::Group{H5Gcreate(hostG(), ToHex(qual.devclass).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
                prevClass = qual.devclass;
            }

            hdf::Group idg{H5Gcreate(group(), ToHex(qual.id).c_str(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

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
            hdf::vectorIntoH5(group(), ToHex(c).c_str(), *testData.values, u8_t, space);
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
                hdf::vectorIntoH5(idg(), "times", *data.times, ctime_t, space);

                while(data.times != nullptr) {
                    hdf::vectorIntoH5(idg(), ToHex(ch.channel).c_str(), *data.values, u8_t, space);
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
                    hdf::vectorIntoH5(idg(), ToHex(ch.channel).c_str(), *data.values, float_t, space);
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

        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type hwq_t = hdf::TypeMaker<hdf::SerializableHWQ>::makeType(vstr_t);
        hdf::Type htime_t = hdf::TypeMaker<HostTime>::makeType();
        hdf::Type serr_t = hdf::TypeMaker<hdf::SerializableError>::makeType(htime_t, vstr_t);

        std::filesystem::path hdfPath = getRoamingFolder() / "exports" / hdf;

        hdf::File file{H5Fcreate(hdfPath.string().c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT)};
        if(file() < 0) throw hdf::FileIOError(hdfPath);

        std::vector<hdf::SerializableHWQ> squals;
        squals.reserve(meta.registeredQuals.size());
        for(auto& qual : meta.registeredQuals) squals.emplace_back(qual, meta.qualNames.at(qual).c_str());
        std::sort(squals.begin(), squals.end());
        hdf::vectorIntoH5(file(), "registeredQuals", squals, hwq_t);

        hdf::addScalarAttribute(file(), "format", hdf::LATEST_FMT_VER, htime_t);
        hdf::addScalarAttribute(file(), "tconfig", meta.jsonText, vstr_t);

        std::vector<hdf::SerializableError> serrs;
        const ErrorList* el = getErrors();
        serrs.reserve(el->size());
        for(const auto& e : *el) serrs.emplace_back(e);
        vectorIntoH5(file(), "errors", serrs, serr_t);

        serializeHost(this, file, squals);
        serializeTarget(this, file, squals);
    }

    EventLog* EventLog::fromFile(const std::filesystem::path& hdf) {
        hdf::disableHDFErrorPrinting();

        hdf::Type vstr_t = hdf::TypeMaker<const char*>::makeType();
        hdf::Type fver_t = hdf::TypeMaker<hdf::FormatVersion>::makeType();

        hdf::File file{H5Fopen(hdf.string().c_str(), H5F_ACC_RDONLY, H5P_DEFAULT)};
        if(file() < 0) throw hdf::FileIOError(hdf);

        hdf::FormatVersion fver;
        hdf::getScalarAttribute(file(), "format", fver, fver_t);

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
