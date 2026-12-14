#include "UI/HDFViewer.h"

#include "UI/gutils.h"

#include <filesystem>
#include <format>
#include <utility>

#include "UI/SensorViewer.h"
#include "data/hdf_utils.h"
#include "implot_internal.h"
#include "nfd_helper.h"

namespace {
    using namespace LRI::RCI;

    class HDFViewerWTF : public WindowTitlebarFunctions {
        Window* const owner;
        const std::string name;

    public:
        HDFViewerWTF(Window* owner, std::string name) : owner(owner), name(std::move(name)) {}
        ~HDFViewerWTF() override = default;

        void extraTitlebarElements(float textY) override {
            ImGui::SetCursorPosY(textY);
            ImGui::Text("%s", name.c_str());
        }

        void menuPopupElements() override {
            WindowTitlebarFunctions::menuPopupElements();
            if(ImGui::Button("Close")) owner->resetWindowlets();
        }
    };

    class HDFViewer : public Windowlet {
        static std::string timestr(HostTime htime) {
            char strfbuf[64];
            time_t unixtime = static_cast<time_t>(htime / 1000000);
            unsigned micros = htime % 1000000;
            tm tm;

            (void) localtime_s(&tm, &unixtime);
            strftime(strfbuf, 64, "%e/%m %I:%M:%S", &tm);
            return std::format("{}.{}", strfbuf, micros);
        }

        class HDFText : public Renderable {
            const std::string text;

        public:
            explicit HDFText(std::string text = "Select a device from the side panel") : text(std::move(text)) {}
            ~HDFText() override = default;
            void render() override { ImGui::TextUnformatted(text.c_str()); }
        };

        class HDFTestState : public Renderable {
            const std::vector<EventLog::TargetUint> data;

            static std::vector<EventLog::TargetUint> makeData(const EventLog* elog) {
                std::vector<EventLog::TargetUint> data;
                for(uint8_t i = 0; i < 6; i++) data.push_back(elog->getTestInformation(i));
                return data;
            }

        public:
            explicit HDFTestState(const EventLog* elog) : data(makeData(elog)) {}
            ~HDFTestState() override = default;

            void render() override {
                ImGui::PushID(classid);
                SCOPE_EXIT { ImGui::PopID(); };

                if(!ImGui::BeginChild("##rchildlog")) return;
                SCOPE_EXIT { ImGui::EndChild(); };

                if(!ImGui::BeginTable("##logtable", 8, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) return;
                SCOPE_EXIT { ImGui::EndTable(); };

                ImGui::TableSetupColumn("Wall Time");
                ImGui::TableSetupColumn("Stand Time");
                ImGui::TableSetupColumn("Stand Init");
                ImGui::TableSetupColumn("Datastreaming");
                ImGui::TableSetupColumn("Heartbeat Time");
                ImGui::TableSetupColumn("Run State");
                ImGui::TableSetupColumn("Running Test");
                ImGui::TableSetupColumn("Progress");
                ImGui::TableHeadersRow();

                size_t len = data[0].times->size();
                for(size_t i = 0; i < len; i++) {
                    CombinedTime timestamp = data[0].times->at(i);
                    ImGui::TableNextRow();

                    ImGui::TableNextColumn();
                    ImGui::Text("%s", timestr(timestamp.htime).c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%.3f", timestamp.ttime / 1000.);
                    ImGui::TableNextColumn();
                    ImGui::Text(data[0].values->at(i) ? "Inited" : "Not Ready");
                    ImGui::TableNextColumn();
                    ImGui::Text(data[1].values->at(i) ? "Enabled" : "Disabled");
                    ImGui::TableNextColumn();
                    ImGui::Text("%u", data[2].values->at(i));
                    ImGui::TableNextColumn();
                    switch(data[3].values->at(i)) {
                    case RCP_TEST_ESTOP:
                        ImGui::Text("ESTOPPED");
                        break;

                    case RCP_TEST_RUNNING:
                        ImGui::Text("RUNNING");
                        break;

                    case RCP_TEST_STOPPED:
                        ImGui::Text("STOPPED");
                        break;

                    case RCP_TEST_PAUSED:
                        ImGui::Text("PAUSED");
                        break;

                    default:
                        ImGui::Text("Unknown");
                    }
                    ImGui::TableNextColumn();
                    ImGui::Text("%u", data[4].values->at(i));
                    ImGui::TableNextColumn();
                    ImGui::Text("%u", data[5].values->at(i));
                }
            }
        };

        class HDFLog : public Renderable {
            const EventLog::HostString data;

        public:
            explicit HDFLog(const EventLog* elog) : data(elog->getLogs()) {}
            ~HDFLog() override = default;

            void render() override {
                ImGui::PushID(classid);
                SCOPE_EXIT { ImGui::PopID(); };

                if(!ImGui::BeginChild("##rchildlog")) return;
                SCOPE_EXIT { ImGui::EndChild(); };

                if(!ImGui::BeginTable("##logtable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) return;
                SCOPE_EXIT { ImGui::EndTable(); };

                ImGui::TableSetupColumn("Time");
                ImGui::TableSetupColumn("Message");
                ImGui::TableHeadersRow();

                for(size_t i = 0; i < data.times->size(); i++) {
                    ImGui::TableNextRow();

                    ImGui::TableNextColumn();
                    ImGui::Text("%s", timestr(data.times->at(i)).c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%s", data.values->at(i).c_str());
                }
            }
        };

        class HDFDA : public Renderable {
            const EventLog::TargetUint tdata;
            const EventLog::HostUint hdata;

        public:
            HDFDA(const EventLog* elog, const HardwareQualifier& qual) :
                tdata(elog->getActuatorUintData(qual)), hdata(elog->getRequestedDActWrites(qual.id)) {}
            ~HDFDA() override = default;

            void render() override {
                ImGui::PushID(classid);
                SCOPE_EXIT { ImGui::PopID(); };

                if(!ImGui::BeginChild("##rchild")) return;
                SCOPE_EXIT { ImGui::EndChild(); };

                if(!ImGui::BeginTabBar("##tabs")) return;
                SCOPE_EXIT { ImGui::EndTabBar(); };

                if(ImGui::BeginTabItem("Reported States")) {
                    if(ImGui::BeginTable("##dactviewer", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                        ImGui::TableSetupColumn("Wall Time");
                        ImGui::TableSetupColumn("Stand Time");
                        ImGui::TableSetupColumn("State");
                        ImGui::TableHeadersRow();

                        for(size_t i = 0; i < tdata.times->size(); i++) {
                            CombinedTime timepoint = tdata.times->at(i);
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::Text("%s", timestr(timepoint.htime).c_str());
                            ImGui::TableNextColumn();
                            ImGui::Text("%.3f", timepoint.ttime / 1000.);
                            ImGui::TableNextColumn();
                            ImGui::Text(tdata.values->at(i) ? "Actuate" : "Kill");
                        }

                        ImGui::EndTable();
                    }

                    if(tdata.times->empty()) ImGui::Text("No Data");
                    ImGui::EndTabItem();
                }

                if(ImGui::BeginTabItem("Requested States")) {
                    if(ImGui::BeginTable("##reqs", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                        ImGui::TableSetupColumn("Wall Time");
                        ImGui::TableSetupColumn("State");
                        ImGui::TableHeadersRow();

                        for(size_t i = 0; i < hdata.times->size(); i++) {
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::Text("%s", timestr(hdata.times->at(i)).c_str());
                            ImGui::TableNextColumn();
                            ImGui::Text(hdata.values->at(i) ? "Actuate" : "Kill");
                        }

                        ImGui::EndTable();
                    }

                    if(hdata.times->empty()) ImGui::Text("No Data");
                    ImGui::EndTabItem();
                }
            }
        };

        class HDFBoolSensor : public Renderable {
            const EventLog::TargetUint data;

        public:
            HDFBoolSensor(const EventLog* elog, const HardwareQualifier& qual) :
                data(elog->getChannelUintData({qual, 0})) {}
            ~HDFBoolSensor() override = default;

            void render() override {
                ImGui::PushID(classid);
                SCOPE_EXIT { ImGui::PopID(); };

                if(!ImGui::BeginChild("##rchild")) return;
                SCOPE_EXIT { ImGui::EndChild(); };
                if(!ImGui::BeginTable("##dactviewer", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) return;

                ImGui::TableSetupColumn("Wall Time");
                ImGui::TableSetupColumn("Stand Time");
                ImGui::TableSetupColumn("State");
                ImGui::TableHeadersRow();

                for(size_t i = 0; i < data.times->size(); i++) {
                    CombinedTime timepoint = data.times->at(i);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text("%s", timestr(timepoint.htime).c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%.3f", timepoint.ttime / 1000.);
                    ImGui::TableNextColumn();
                    ImGui::Text(data.values->at(i) ? "TRUE" : "FALSE");
                }

                ImGui::EndTable();

                if(data.times->empty()) ImGui::Text("No Data");
            }
        };


        class HDFViewerWM : public Renderable {
            const EventLog* const elog;
            const std::vector<const HardwareQualifier*> sortedQuals;
            const std::vector<Renderable*> viewers;

            size_t selectedItem;

            static std::vector<const HardwareQualifier*> makeSortedQuals(const std::set<HardwareQualifier>& quals) {
                std::vector<const HardwareQualifier*> squals;
                for(const auto& q : quals) squals.push_back(&q);
                std::ranges::sort(squals, [](auto& l, auto& r) { return *l < *r; });
                return squals;
            }

            static std::vector<Renderable*> makeViewers(const EventLog* elog,
                                                        const std::vector<const HardwareQualifier*>& sortedQuals) {
                std::vector<Renderable*> v;
                v.push_back(new HDFText());
                v.push_back(new HDFTestState(elog));
                v.push_back(new HDFLog(elog));
                v.push_back(new HDFText("Not yet implemented"));

                for(const auto& qual : sortedQuals) {
                    switch(qual->devclass) {
                    case RCP_DEVCLASS_DISCRETE_ACTUATOR:
                        v.push_back(new HDFDA(elog, *qual));
                        break;

                    case RCP_DEVCLASS_STEPPER:
                        v.push_back(new HDFText("Not yet implemented"));
                        break;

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
                    case RCP_DEVCLASS_QUATERNION:
                        v.push_back(new SensorViewer({*qual}, false, elog));
                        break;

                    case RCP_DEVCLASS_BOOL_SENSOR:
                        v.push_back(new HDFBoolSensor(elog, *qual));
                        break;

                    case RCP_DEVCLASS_TEST_STATE:
                    case RCP_DEVCLASS_PROMPT:
                    case RCP_DEVCLASS_TARGET_LOG:
                    case RCP_DEVCLASS_AMALGAMATE:
                    default:
                        v.push_back(new HDFText("If you're reading this, something has gone very wrong :("));
                        break;
                    }
                }

                return v;
            }

        public:
            explicit HDFViewerWM(const EventLog* elog) :
                elog(elog), sortedQuals(makeSortedQuals(elog->getRegisteredQuals())),
                viewers(makeViewers(elog, sortedQuals)), selectedItem(0) {}
            ~HDFViewerWM() override { delete elog; }

            void render() override {
                ImGui::Separator();
                ImGui::PushStyleColor(ImGuiCol_TableBorderLight, colors::TEXT);
                SCOPE_EXIT { ImGui::PopStyleColor(); };

                if(!ImGui::BeginTable("##hdfviewertable", 2,
                                      ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg |
                                          ImGuiTableFlags_SizingFixedFit,
                                      ImVec2{0, ImGui::GetWindowSize().y - 10_sc}))
                    return;
                SCOPE_EXIT { ImGui::EndTable(); };

                ImGui::TableSetupColumn("##left", ImGuiTableColumnFlags_NoResize, 300_sc);
                ImGui::TableSetupColumn("##right", ImGuiTableColumnFlags_NoResize, ImGui::GetWindowSize().x - 300_sc);

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);

                if(ImGui::TreeNode("System")) {
                    if(ImGui::Selectable("Test State Information", selectedItem == 1)) selectedItem = 1;
                    if(ImGui::Selectable("Log", selectedItem == 2)) selectedItem = 2;
                    if(ImGui::Selectable("Prompts", selectedItem == 3)) selectedItem = 3;
                    ImGui::TreePop();
                }

                RCP_DeviceClass prevclass = RCP_DEVCLASS_AMALGAMATE;
                bool treeNodeOpen = false;

                size_t i = 3;
                for(const auto& qual : sortedQuals) {
                    i++;
                    if(qual->devclass != prevclass) {
                        if(treeNodeOpen) ImGui::TreePop();
                        prevclass = qual->devclass;
                        treeNodeOpen = ImGui::TreeNode(devclassToString(qual->devclass).c_str());
                    }
                    if(!treeNodeOpen) continue;
                    if(ImGui::Selectable(elog->getQualNames().at(*qual).c_str(), i == selectedItem)) selectedItem = i;
                }

                if(treeNodeOpen) ImGui::TreePop();

                ImGui::TableSetColumnIndex(1);
                viewers[selectedItem]->render();
            }
        };

    public:
        explicit HDFViewer(const EventLog* elog) : Windowlet("Event Log View", {new HDFViewerWM(elog)}) {}
        ~HDFViewer() override = default;

        void render() override {
            ImVec2 wsize = ImGui::GetMainViewport()->Size;
            ImVec2 wpos = ImGui::GetMainViewport()->Pos;
            float capsize = scale(Window::CAPTION_SIZE);
            ImGui::SetNextWindowSize(wsize - ImVec2{0, capsize});
            ImGui::SetNextWindowPos(wpos + ImVec2{0, capsize});
            ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);

            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
            Windowlet::render(nullptr,
                              ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoDecoration);
            ImGui::PopStyleVar();
        }
    };

    class HDFPickerWM : public Renderable {
        Window* const owner;

        bool hadError;
        std::string msg;
        std::string advanced_msg;

    public:
        explicit HDFPickerWM(Window* owner) : owner(owner), hadError(false) {}
        ~HDFPickerWM() override = default;

        void render() override {
            ImGui::PushID("HDFPicker");
            ImGui::PushID(classid);

            SCOPE_EXIT {
                ImGui::PopID();
                ImGui::PopID();
            };

            ImGui::Text("Examine saved RCI test logs: ");
            ImGui::SameLine();
            if(ImGui::Button("Browse")) {
                FilePickResult fpr = pickRCIFile(owner);

                if(fpr.state == FilePickResult::SUCCESS) {
                    hadError = true;

                    try {
                        EventLog* elog = EventLog::fromFile(fpr.outpath);
                        owner->setWindowlets(new HDFViewerWTF(owner, "Log Viewer"), {new HDFViewer(elog)});
                        hadError = false;
                    }

                    catch(const hdf::FileIOError& e) {
                        msg = std::format("Could not open file: {}", e.errpath.string());

#ifdef RCIDEBUG
                        advanced_msg = std::format("File path: {}\n\nHDF Error:\n{}\n\nStack Trace:\n{}",
                                                   e.errpath.string(), e.hdf_error, e.strace);
#else
                        advanced_msg = std::format("File path: {}\n\nHDF Error:\n{}", e.errpath.string(), e.hdf_error);
#endif
                    }

                    catch(const hdf::FormatError& e) {
                        msg = "Bad file format";

#ifdef RCIDEBUG
                        advanced_msg = std::format("Bad file format version number: {}\n\nStack Trace:\n{}",
                                                   e.formatVersion, e.strace);
#else
                        advanced_msg = std::format("Bad file format version number: {}", e.formatVersion);
#endif
                    }

                    catch(const hdf::ElementNE& e) {
                        msg = "Bad file groups";

#ifdef RCIDEBUG
                        advanced_msg = std::format("Missing HDF element: {}\n\nStack Trace:\n{}", e.elmName, e.strace);
#else
                        advanced_msg = std::format("Missing HDF element: {}", e.elmName);
#endif
                    }

                    catch(const hdf::DimensionMismatch& e) {
                        msg = "Bad file dimensions";

#ifdef RCIDEBUG
                        advanced_msg = std::format("Mismatched dimensions: {} expected but got {}\n\nStack Trace:\n{}",
                                                   e.expected, e.real, e.strace);
#else
                        advanced_msg = std::format("Mismatched dimensions: {} expected but got {}", e.expected, e.real);
#endif
                    }

                    catch(const hdf::TypeMismatch& e) {
                        msg = "Bad file types";

#ifdef RCIDEBUG
                        advanced_msg = std::format("Mismatched dataset types\n\nStack Trace:\n{}", e.strace);
#else
                        advanced_msg = std::format("Mismatched dataset types");
#endif
                    }
                }

                else if(fpr.state == FilePickResult::CANCELLED) {
                    msg = "";
                    advanced_msg = "";
                }

                else {
                    hadError = true;
                    msg = "Internal error. Retry.";
                    advanced_msg = "File picker error";
                }
            }

            if(hadError) {
                ImGui::TextWrapped("Error opening RCI Log: %s", msg.c_str());
                if(ImGui::TreeNode("Advanced Info")) {
                    if(ImGui::Button("Copy")) ImGui::SetClipboardText(advanced_msg.c_str());

                    ImGui::BeginChild("##advanced_text", ImGui::GetContentRegionAvail());
                    style::fontItalic();
                    ImGui::PushStyleColor(ImGuiCol_Text, colors::TEXT_DIM);
                    ImGui::TextWrapped("%s", advanced_msg.c_str());
                    ImGui::PopStyleColor();
                    ImGui::PopFont();
                    ImGui::EndChild();

                    ImGui::TreePop();
                }
            }
        }
    };
} // namespace

namespace LRI::RCI {
    HDFPicker::HDFPicker(Window* owner) : Windowlet("RCI File Viewer", {new HDFPickerWM(owner)}) {}

    void HDFPicker::render() {
        ImGui::SetNextWindowSize({550_sc, 225_sc}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos({50_sc, 365_sc}, ImGuiCond_FirstUseEver);

        ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);
        Windowlet::render();
    }
} // namespace LRI::RCI
