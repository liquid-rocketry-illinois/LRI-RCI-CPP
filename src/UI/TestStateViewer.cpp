#include "UI/TestStateViewer.h"

#include <iostream>
#include "UI/gutils.h"
#include "hardware/hwctrl.h"
#include "improgress.h"

// Module for viewing and controlling test state
namespace LRI::RCI {
    TestStateViewer::TestStateViewer(const EventLog* elog) :
        elog(elog ? elog : hwctrl::getELog()), inputHeartbeatRate(0), inputHeartbeatThresh(0), activeTest(0), dstream(false),
        doHeartbeats(false), resetTimeOnTestStart(false) {}

    void TestStateViewer::render() {
        ImGui::PushID("TestStateViewer");
        ImGui::PushID(classid);
        if(!hwctrl::isTargetReady()) ImGui::BeginDisabled();

        ImGui::Text("Test Control");

        bool lockButtons = hwctrl::buttonTimer.timeSince() < hwctrl::BUTTON_DELAY;
        if(lockButtons) ImGui::BeginDisabled();

        // Display controls for starting, stopping, pausing, estopping, and selecting a test
        RCP_TestRunningState state = hwctrl::getTestState();

        // For each type of button, they can only be pushed in certain states. The lock variable is reused
        bool lock = state != RCP_TEST_STOPPED;

        // Track if the button is being held for later
        bool pushed = false;

        if(lock) ImGui::BeginDisabled();
        if(ImGui::TimedButton("Start", startTimer)) {
            pushed = true;
            if(startTimer.timeSince() > CONFIRM_HOLD_TIME) {
                hwctrl::startTest(activeTest, resetTimeOnTestStart);
                hwctrl::buttonTimer.reset();
            }
        }

        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Hold to confirm");
        if(lock) ImGui::EndDisabled();

        lock = state != RCP_TEST_RUNNING && state != RCP_TEST_PAUSED;
        if(lock) ImGui::BeginDisabled();
        ImGui::SameLine();
        if(ImGui::Button("End")) {
            hwctrl::stopTest();
            hwctrl::buttonTimer.reset();
        }
        if(lock) ImGui::EndDisabled();

        lock = state == RCP_TEST_ESTOP || state == RCP_TEST_STOPPED;
        if(lock) ImGui::BeginDisabled();
        ImGui::SameLine();
        if(ImGui::Button(state == RCP_TEST_PAUSED ? "Resume" : "Pause")) {
            hwctrl::pauseTest();
            hwctrl::buttonTimer.reset();
        }
        if(lock) ImGui::EndDisabled();

        if(lockButtons) ImGui::EndDisabled();

        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1, 0, 0, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.9f, 0, 0, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0, 0, 1));

        if(ImGui::Button("E-STOP")) hwctrl::ESTOP();

        ImGui::PopStyleColor(3);

        // If the start button is being pushed, show the little circle thingy
        if(pushed) {
            ImGui::SameLine();
            ImGui::CircleProgressBar("##startlabel", 7_sc, 2_sc, colors::WHITEi,
                                     startTimer.timeSince() / CONFIRM_HOLD_TIME);
        }

        // Display the test number chooser. If there are tests defined in the target
        // json, display a dropdown chooser, otherwise display text saying no tests available
        const auto& tests = hwctrl::getTests();
        ImGui::Text("Select Test: ");
        ImGui::PushID("testselectcombo");
        if(tests.empty()) {
            ImGui::SameLine();
            ImGui::PushFont(font_italic, 0);
            ImGui::Text("No Available Tests");
            ImGui::PopFont();
        }
        else if(ImGui::SetNextItemWidth(ImGui::GetWindowWidth() * 0.95f),
                ImGui::BeginCombo("##testselect", tests[activeTest].name.c_str())) {
            for(const auto& test : tests) {
                bool selected = test.id == activeTest;
                ImGui::PushID(test.id);
                if(ImGui::Selectable(test.name.c_str(), &selected)) activeTest = test.id;
                ImGui::PopID();
                if(selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::PopID();

        // Enabling data streaming means that sensor values are streamed back to the host. It is not necessary for
        // a test to be running for this to occur
        ImGui::Text("Enable Data Streaming: ");
        ImGui::SameLine();
        if(lockButtons) ImGui::BeginDisabled();
        dstream = hwctrl::isDataStreaming();
        if(ImGui::Checkbox("##datastreamingcheckbox", &dstream)) {
            hwctrl::setDataStreaming(dstream);
            hwctrl::buttonTimer.reset();
        }
        if(lockButtons) ImGui::EndDisabled();

        ImGui::Text("Send Heartbeat Packets: ");
        ImGui::SameLine();
        if(ImGui::Checkbox("##doheartbeats", &doHeartbeats)) {
            if(doHeartbeats) inputHeartbeatRate = 0;
            else {
                hwctrl::setHeartbeatTime(0);
                hwctrl::buttonTimer.reset();
            }
        }

        // Only show this part if heartbeats are enabled
        if(doHeartbeats) {
            ImGui::Text("Time between heartbeats (seconds): ");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(75_sc);
            ImGui::InputInt("##heartbeatrate", &inputHeartbeatRate);
            if(inputHeartbeatRate < 0) inputHeartbeatRate = 0;
            if(inputHeartbeatRate > 14) inputHeartbeatRate = 14;

            if(lockButtons) ImGui::BeginDisabled();

            int curHeart = hwctrl::getHeartbeatTime();
            bool changed = inputHeartbeatRate != curHeart;
            if(changed) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 1, 0, 1));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0.9f, 0, 1));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0.7f, 0, 1));
            }

            ImGui::Text("Heartbeat Threshold: ");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(75_sc);
            ImGui::InputFloat("##hbthresh", &inputHeartbeatThresh);
            ImGui::SetItemTooltip("Percentage of heartbeat time to actually wait between heartbeats");
            // Clamp to 0-1
            if(inputHeartbeatThresh < 0) inputHeartbeatThresh = 0;
            else if(inputHeartbeatThresh > 1) inputHeartbeatThresh = 1;

            if(ImGui::Button("Confirm##heartbeatconfirm")) {
                if(changed) {
                    hwctrl::setHeartbeatTime(inputHeartbeatRate);
                    hwctrl::buttonTimer.reset();
                }
                hwctrl::setHeartbeatThreshold(inputHeartbeatThresh);
            }

            if(changed) ImGui::PopStyleColor(3);

            if(lockButtons) ImGui::EndDisabled();
        }

        ImGui::Text("Reset sensor time base on start: ");
        ImGui::SameLine();
        ImGui::Checkbox("##resettimebox", &resetTimeOnTestStart);

        if(lockButtons) ImGui::BeginDisabled();

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1, 0, 0, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.9f, 0, 0, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0, 0, 1));

        pushed = false;
        if(ImGui::TimedButton("Hardware Reset", dResetTimer)) {
            pushed = true;
            if(dResetTimer.timeSince() > CONFIRM_HOLD_TIME) {
                hwctrl::deviceReset();
                hwctrl::buttonTimer.reset();
            }
        }

        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Hold to confirm");
        ImGui::PopStyleColor(3);

        if(lockButtons) ImGui::EndDisabled();

        if(pushed) {
            ImGui::SameLine();
            ImGui::CircleProgressBar("##dresetspinnny", 7_sc, 2_sc, colors::WHITEi,
                                     dResetTimer.timeSince() / CONFIRM_HOLD_TIME);
        }

        if(ImGui::Button("Write Data To File")) {
            auto now = std::chrono::system_clock::now();
            elog->serialize(std::format("{:%d-%m-%Y-%H-%M-%OS}.rci", now));
        }

        if(!hwctrl::isTargetReady()) ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::PopID();
    }
} // namespace LRI::RCI
