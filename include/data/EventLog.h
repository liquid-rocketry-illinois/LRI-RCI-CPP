#ifndef LRI_CONTROL_PANEL_EVENTLOG_H
#define LRI_CONTROL_PANEL_EVENTLOG_H

#include <chrono>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "hardware/HardwareQualifier.h"
#include "RCP_Host/RCP_Host.h"

namespace LRI::RCI {
    namespace TestStateChannels {
        enum Channels : uint8_t {
            T_INITED = 0,
            T_DSTREAM = 1,
            T_HEARTBEAT_TIME = 2,
            T_TEST_RUN_STATE = 3,
            T_RUNNING_TEST = 4,
            T_TEST_PROGRESS = 5,

            H_HEARTBEAT = 0,
            H_DSTREAM = 1,
            H_HEARTBEAT_TIME = 2,
            H_TEST_RUN_STATE = 3,
            H_TEST_ID = 4,
            H_TIME_RESET = 5,
            H_DEV_RESET = 6
        };

        // Oh man if only there was some kind of reflective introspection system...
        constexpr Channels ALL_TCH[] = {
            T_INITED, T_DSTREAM, T_HEARTBEAT_TIME, T_TEST_RUN_STATE, T_RUNNING_TEST, T_TEST_PROGRESS,
        };

        constexpr Channels ALL_HCH[] = {
            H_HEARTBEAT, H_DSTREAM, H_HEARTBEAT_TIME, H_TEST_RUN_STATE, H_TEST_ID, H_TIME_RESET, H_DEV_RESET,
        };

        constexpr bool hostChannelHasMeta(Channels c) {
            return !(c == H_HEARTBEAT || c == H_DEV_RESET || c == H_TIME_RESET);
        }

        extern const HardwareChannel TEST_STATE;
        extern const HardwareQualifier TARGET_LOG;
        extern const HardwareChannel PROMPT;

        extern const HardwareChannel HEARTBEAT;
        extern const HardwareChannel DSTREAM;
        extern const HardwareChannel HBTIME;
        extern const HardwareChannel RUNSTATE;
        extern const HardwareChannel TESTID;
        extern const HardwareChannel TIMERST;
        extern const HardwareChannel DEVRST;
    } // namespace TestStateChannels

    using HostTime = uint64_t;
    using TargetTime = uint32_t;

    inline uint64_t getHostTime() {
        using namespace std::chrono_literals;
        return std::chrono::system_clock::now().time_since_epoch() / 1us;
    }

    inline std::chrono::system_clock::time_point tpFromHt(const HostTime& ht) {
        return std::chrono::system_clock::time_point(std::chrono::microseconds(ht));
    }

    struct Error {
        HostTime htime;
        std::string error;
        enum Level {
            LWARNING,
            LERROR,
        } level;

        Error(Level level, std::string error, HostTime htime = getHostTime()) :
            htime(htime), error(std::move(error)), level(level) {}

        template<typename... Args>
        Error(Level level, std::format_string<Args...> fmt, Args&&... args) :
            htime(getHostTime()), error(std::format(fmt, std::forward<Args>(args)...)), level(level) {}
    };

    struct CombinedTime {
        TargetTime ttime;
        HostTime htime;
        explicit CombinedTime(TargetTime ttime, const HostTime& htime = getHostTime()) : ttime(ttime), htime(htime) {}
        CombinedTime() : CombinedTime(0) {}
        auto operator<=>(const CombinedTime& other) const = default;
    };

    struct TareReq {
        HostTime htime;
        HardwareChannel ch;
        float offset;
    };

    class EventLog {
    public:
#define RETTYPE(name, timetype, valtype)                                                                               \
    struct name {                                                                                                      \
        const std::vector<timetype>* times = nullptr;                                                                  \
        const std::vector<valtype>* values = nullptr;                                                                  \
    };

        RETTYPE(TargetFloat, CombinedTime, float);
        RETTYPE(TargetUint, CombinedTime, uint8_t);
        RETTYPE(HostString, HostTime, std::string);
        RETTYPE(HostFloat, HostTime, float);
        RETTYPE(HostUint, HostTime, uint8_t);

#undef RETTYPE

        struct PromptResponse {
            const std::vector<HostTime>* times;
            const std::vector<float>* floatResp;
            const std::vector<uint8_t>* boolResp;
        };
        using TimePointList = std::vector<HostTime>;
        struct StepperWritesList {
            const std::vector<HostTime>* times;
            const std::vector<uint8_t>* modes;
            const std::vector<float>* values;
        };
        using ReadRequestsList = std::vector<std::pair<HostTime, HardwareQualifier>>;
        using UintList = std::vector<uint8_t>;
        using ErrorList = std::vector<Error>;
        using TareList = std::vector<TareReq>;

    protected:
        struct TargetData {
            // Timestamps are stored separately from the data channel data, since for up to 4 channels in one single
            // device, we would be storing the time information 4 separate times. Timepoints are associated to
            // datapoints based on array index, since all datapoints are added to along with the time point at the
            // same time
            std::map<HardwareQualifier, std::vector<CombinedTime>> timestamps;
            std::map<HardwareChannel, std::vector<float>> floats;
            std::map<HardwareChannel, std::vector<uint8_t>> uints;
            std::vector<uint8_t> rxbytes;
        } target;

        struct HostData {
            std::map<HardwareQualifier, std::vector<HostTime>> acttimestamps;
            std::map<HardwareQualifier, std::vector<std::string>> strings; // For prompts and logs
            std::map<HardwareQualifier, std::vector<uint8_t>> act_uints;
            std::map<HardwareQualifier, std::vector<float>> act_floats;

            std::map<HardwareChannel, std::vector<HostTime>> ctrltimestamps;
            std::map<HardwareChannel, std::vector<uint8_t>> ctrl_uints;

            TareList tares;
            ReadRequestsList readReqs;
            std::vector<uint8_t> txbytes;
        } host;

        struct Meta {
            ErrorList errors;
            std::set<HardwareQualifier> registeredQuals;
            std::map<HardwareQualifier, std::string> qualNames;
            std::string jsonText;
        } meta;

    public:
        EventLog();
        ~EventLog() = default;

        static EventLog* fromFile(const std::filesystem::path& hdf);

        void createDevice(const HardwareQualifier& qual, std::string name);
        void setJSONText(std::string text);
        void clear();
        void serialize(const std::string& hdf) const;

        // Received from target
        void addTestState(const RCP_TestData& td);
        void addPromptRequest(const RCP_PromptInputRequest& preq);
        void addTargetLog(const RCP_TargetLogData& log);
        void addByteData(const RCP_ByteData& data);
        void add1F(const RCP_1F& f1);
        void add2F(const RCP_2F& f2);
        void add3F(const RCP_3F& f3);
        void add4F(const RCP_4F& f4);

        // Sent from host
        void addTestStart(uint8_t testnum);
        void addTestStop();
        void addTestPauseUnpause();
        void addHeartbeatSet(uint8_t time);
        void addHeartbeat();
        void addDStreamChange(bool streaming);
        void addESTOP();
        void addHWRST();
        void addTMRST();

        void addPromptResponse(float val);
        void addPromptResponse(bool val);

        void addAActWrite(uint8_t id, float val);
        void addMotorWrite(uint8_t id, float val);
        void addStepperWrite(uint8_t id, RCP_StepperControlMode mode, float val);
        void addDActWrite(uint8_t id, uint8_t val);

        void addReadReq(const HardwareQualifier& qual);
        void addTare(const HardwareChannel& ch, float off);

        void addError(const Error& e);
        void addError(Error&& e);
        template<typename... Args>
        void addError(Error::Level level, std::format_string<Args...> fmt, Args&&... args) {
            addError(Error(level, fmt, std::forward<Args>(args)...));
        }

        // Logs all raw RCP data sent and received for later inspection
        void addReceived(const void* data, size_t length);
        void addSent(const void* data, size_t length);

        // Getters
        [[nodiscard]] const std::set<HardwareQualifier>& getRegisteredQuals() const;
        [[nodiscard]] const std::map<HardwareQualifier, std::string>& getQualNames() const;
        [[nodiscard]] const std::string& getJSONText() const;
        [[nodiscard]] TargetUint getReportedTestStateChannel(TestStateChannels::Channels ch) const;

        [[nodiscard]] HostString getPromptRequests() const;
        [[nodiscard]] PromptResponse getPromptResponses() const;

        [[nodiscard]] HostString getLogs() const;

        [[nodiscard]] TargetUint getChannelUintData(const HardwareChannel& ch) const;
        [[nodiscard]] TargetFloat getChannelFloatData(const HardwareChannel& ch) const;
        [[nodiscard]] TargetFloat getActuatorFloatData(const HardwareQualifier& qual) const;
        [[nodiscard]] TargetUint getActuatorUintData(const HardwareQualifier& qual) const;
        [[nodiscard]] std::vector<TargetFloat> getAllChannels(const HardwareQualifier& qual) const;
        [[nodiscard]] TargetUint getTestInformation(uint8_t channel) const;

        [[nodiscard]] HostUint getRequestedRunningStates() const;
        [[nodiscard]] const UintList* getRequestedTestStartIDs() const;
        [[nodiscard]] HostUint getRequestedHeartbeatTimeSet() const;
        [[nodiscard]] const TimePointList* getHeartbeats() const;
        [[nodiscard]] HostUint getRequestedDStreams() const;
        [[nodiscard]] const TimePointList* getRequestedHWResets() const;
        [[nodiscard]] const TimePointList* getRequestedTimeResets() const;
        [[nodiscard]] HostUint getHostTestStateChannel(uint8_t channel) const;
        [[nodiscard]] HostFloat getRequestedAActWrites(uint8_t id) const;
        [[nodiscard]] HostFloat getRequestedMotorWrites(uint8_t id) const;
        [[nodiscard]] StepperWritesList getRequestedStepperWrites(uint8_t id) const;
        [[nodiscard]] HostUint getRequestedDActWrites(uint8_t id) const;
        [[nodiscard]] const TareList* getRequestedTares() const;

        [[nodiscard]] const ReadRequestsList* getReadRequests() const;

        [[nodiscard]] const UintList* getRXBytes() const;
        [[nodiscard]] const UintList* getTXBytes() const;
        [[nodiscard]] const ErrorList* getErrors() const;
    };
} // namespace LRI::RCI

#endif // LRI_CONTROL_PANEL_EVENTLOG_H
