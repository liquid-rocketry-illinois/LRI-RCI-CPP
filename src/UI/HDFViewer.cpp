#include "UI/HDFViewer.h"

#include "UI/gutils.h"

#include <format>
#include "UI/vscode_icons.h"
#include "hardware/EventLog.h"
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
            if(ImGui::Button("Close")) owner->resetWindowlets();
        }
    };

    class HDFViewer : public Windowlet {
        class HDFViewerWM : public WModule {
            static constexpr size_t DISPLAY_POINTS = 2000;
            const EventLog* const elog;
            const std::vector<const HardwareQualifier*> sortedQuals;
            std::vector<uint8_t> forceGraphAxes;

            long selectedItem;
            bool wallTime;

            static std::vector<const HardwareQualifier*> makeSortedQuals(const std::set<HardwareQualifier>& quals) {
                std::vector<const HardwareQualifier*> squals;
                for(const auto& q : quals) squals.push_back(&q);
                std::ranges::sort(squals, [](auto& l, auto& r) { return *l < *r; });
                return squals;
            }

            std::string timestr(HostTime htime) {
                char strfbuf[64];
                time_t unixtime = static_cast<time_t>(htime / 1000000);
                unsigned micros = htime % 1000000;
                tm tm;

                (void) localtime_s(&tm, &unixtime);
                strftime(strfbuf, 64, "%e/%m %I:%M:%S", &tm);
                return std::format("{}.{}", strfbuf, micros);
            }

            void showGraph(const HardwareQualifier& qual, const std::string& yname, uint8_t& forceAxes) {
                if(ImGui::Checkbox("Show wall time", &wallTime)) forceGraphAxes.assign(forceGraphAxes.size(), 1);

                EventLog::TargetFloat data = elog->getChannelFloatData(HardwareChannel{qual, 0});

                ImPlot::GetStyle().UseLocalTime = true;

                if(forceAxes) ImPlot::SetNextAxesToFit();
                ImVec2 psize = ImGui::GetWindowSize() - ImVec2(350_sc, 50_sc);
                if(ImPlot::BeginPlot(qual.name.c_str(), psize)) {
                    ImPlot::SetupAxes(wallTime ? "Local Time" : "Stand Time (seconds since power-on)", yname.c_str());
                    if(wallTime) ImPlot::SetupAxisScale(ImAxis_X1, ImPlotScale_Time);

                    TargetFloatPlotData pd;

                    if(forceAxes) {
                        pd = TargetFloatPlotData(&data, DISPLAY_POINTS, 0, UINT64_MAX, true, wallTime);
                    }
                    else {
                        auto plotDims = ImPlot::GetPlotLimits();
                        // Need to *1000 to undo the /1000 in implotTargetFloat
                        auto min = static_cast<size_t>(std::max(0., plotDims.X.Min) * (wallTime ? 1000000. : 1000.));
                        auto max = static_cast<size_t>(std::max(0., plotDims.X.Max) * (wallTime ? 1000000. : 1000.));
                        pd = TargetFloatPlotData(&data, DISPLAY_POINTS, min, max, true, wallTime);
                    }

                    ImPlot::PlotLineG(yname.c_str(), implotTargetFloat, &pd, pd.numPoints);
                    ImPlot::EndPlot();
                }

                forceAxes = 0;
            }

            void renderTestStateInfo() {
                ImGui::PushID("log");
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

                std::vector<EventLog::TargetUint> data;
                for(uint8_t i = 0; i < 6; i++) data.push_back(elog->getTestInformation(i));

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

            void renderLog() {
                ImGui::PushID("log");
                SCOPE_EXIT { ImGui::PopID(); };

                if(!ImGui::BeginChild("##rchildlog")) return;
                SCOPE_EXIT { ImGui::EndChild(); };

                if(!ImGui::BeginTable("##logtable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) return;
                SCOPE_EXIT { ImGui::EndTable(); };

                ImGui::TableSetupColumn("Time");
                ImGui::TableSetupColumn("Message");
                ImGui::TableHeadersRow();

                EventLog::HostString data = elog->getLogs();

                for(size_t i = 0; i < data.times->size(); i++) {
                    ImGui::TableNextRow();

                    ImGui::TableNextColumn();
                    ImGui::Text("%s", timestr(data.times->at(i)).c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%s", data.values->at(i).c_str());
                }
            }
            void renderPrompts() { ImGui::Text("Not yet supported (shameful) " ICON_VS_THUMBSDOWN); }

            void renderDActs(const HardwareQualifier& qual, uint8_t& forceAxes) {
                ImGui::PushID(qual.id);
                SCOPE_EXIT { ImGui::PopID(); };
                if(!ImGui::BeginChild("##rchild")) return;
                SCOPE_EXIT { ImGui::EndChild(); };
                if(!ImGui::BeginTable("##dactviewer", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) return;
                SCOPE_EXIT { ImGui::EndTable(); };

                ImGui::TableSetupColumn("Wall Time");
                ImGui::TableSetupColumn("Stand Time");
                ImGui::TableSetupColumn("State");
                ImGui::TableHeadersRow();

                EventLog::TargetUint data = elog->getActuatorUintData(qual);
                ImPlotDateTimeSpec dts{ImPlotDateFmt_DayMo, ImPlotTimeFmt_HrMinSMs, false, false};
                for(size_t i = 0; i < data.times->size(); i++) {
                    CombinedTime timepoint = data.times->at(i);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text("%s", timestr(timepoint.htime).c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%.3f", timepoint.ttime / 1000.);
                    ImGui::TableNextColumn();
                    ImGui::Text(data.values->at(i) ? "Actuate" : "Kill");
                }
            }

        public:
            explicit HDFViewerWM(const EventLog* elog) :
                elog(elog), sortedQuals(makeSortedQuals(elog->getRegisteredQuals())), selectedItem(-1),
                wallTime(false) {
                forceGraphAxes.assign(sortedQuals.size(), 1);
            }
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
                    if(ImGui::Selectable("Test State Information", selectedItem == 0)) selectedItem = 0;
                    if(ImGui::Selectable("Log", selectedItem == 1)) selectedItem = 1;
                    if(ImGui::Selectable("Prompts", selectedItem == 2)) selectedItem = 2;
                    ImGui::TreePop();
                }

                RCP_DeviceClass prevclass = RCP_DEVCLASS_AMALGAMATE;
                bool treeNodeOpen = false;

                int i = 2;
                for(const auto& qual : sortedQuals) {
                    i++;
                    if(qual->devclass != prevclass) {
                        if(treeNodeOpen) ImGui::TreePop();
                        prevclass = qual->devclass;
                        treeNodeOpen = ImGui::TreeNode(devclassToString(qual->devclass).c_str());
                    }
                    if(!treeNodeOpen) continue;
                    if(ImGui::Selectable(qual->name.c_str(), i == selectedItem)) selectedItem = i;
                }

                if(treeNodeOpen) ImGui::TreePop();

                ImGui::TableSetColumnIndex(1);

                if(selectedItem == -1) {
                    ImGui::Text("Select a device from the side panel");
                }
                else if(selectedItem == 0) renderTestStateInfo();
                else if(selectedItem == 1) renderLog();
                else if(selectedItem == 2) renderPrompts();
                else {
                    const HardwareQualifier& qual = *sortedQuals[selectedItem - 3];
                    uint8_t& fa = forceGraphAxes[selectedItem - 3];
                    switch(qual.devclass) {
                    case RCP_DEVCLASS_DISCRETE_ACTUATOR:
                        renderDActs(qual, fa);
                        break;

                    case RCP_DEVCLASS_PRESSURE_TRANSDUCER:
                        showGraph(qual, "pressure", fa);
                        break;

                    case RCP_DEVCLASS_LOAD_CELL:
                        showGraph(qual, "mass (kg)", fa);
                        break;

                    case RCP_DEVCLASS_TEMPERATURE:
                        showGraph(qual, "Temperature (c)", fa);
                        break;

                    default:
                        ImGui::Text("Not yet supported (shameful) " ICON_VS_THUMBSDOWN);
                        break;
                    }
                }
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

    class HDFPickerWM : public WModule {
        Window* const owner;

    public:
        explicit HDFPickerWM(Window* owner) : owner(owner) {}
        ~HDFPickerWM() override = default;

        std::string msg;

        void render() override {
            ImGui::PushID("HDFPicker");
            ImGui::PushID(classid);

            SCOPE_EXIT {
                ImGui::PopID();
                ImGui::PopID();
            };

            ImGui::Text("Examine saved RCI test logs");
            if(ImGui::Button("Browse")) {
                FilePickResult fpr = pickRCIFile(owner);

                if(fpr.state == FilePickResult::SUCCESS) {
                    try {
                        EventLog* elog = new EventLog(fpr.outpath);
                        owner->setWindowlets(new HDFViewerWTF(owner, "Log Viewer"), {new HDFViewer(elog)});
                        msg = "";
                    }

                    catch(const std::runtime_error& e) {
                        msg = std::string("Error opening RCI log: ") + e.what();
                    }
                }

                else if(fpr.state == FilePickResult::CANCELLED) {
                    msg = "";
                }

                else {
                    msg = "Internal error. Retry.";
                }
            }

            ImGui::Text("%s", msg.c_str());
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
