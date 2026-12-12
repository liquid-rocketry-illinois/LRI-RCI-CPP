#include "UI/MotorViewer.h"

#include "imgui.h"

#include "UI/gutils.h"
#include "hardware/hwctrl.h"

namespace LRI::RCI {
    MotorViewer::MotorViewer(const std::set<HardwareQualifier>& quals, bool refreshButton, const EventLog* elog) :
        elog(elog ? elog : hwctrl::getELog()), refreshButton(refreshButton) {
        for(const auto& qual : quals) {
            states[qual] = {MotorViewer::elog->getActuatorFloatData(qual), 0};
        }
    }

    void MotorViewer::render() {
        ImGui::PushID("MotorViewer");
        ImGui::PushID(classid);

        bool lockButtons = hwctrl::buttonTimer.timeSince() < hwctrl::BUTTON_DELAY;

        bool disable = !hwctrl::isTargetReady() || hwctrl::getTestState() == RCP_TEST_RUNNING;
        if(disable) ImGui::BeginDisabled();

        if(refreshButton) {
            if(lockButtons) ImGui::BeginDisabled();
            if(ImGui::Button("Refresh All")) {
                for(const auto& [qual, d] : states) hwctrl::refresh(qual);
                hwctrl::buttonTimer.reset();
            }
            if(lockButtons) ImGui::EndDisabled();
            ImGui::Separator();
        }

        ImDrawList* draw = ImGui::GetWindowDrawList();

        for(auto& [qual, sdata] : states) {
            auto& [data, input] = sdata; // waow i love structured bindings
            ImGui::PushID(qual.id);

            // Status square
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImU32 statusColor = data.values->empty() ? colors::STALEi : colors::ENABLEDi;
            const char* tooltip = data.values->empty() ? "Stale Data" : "Current Data";
            draw->AddRectFilled(pos, pos + scale(STATUS_SQUARE_SIZE), statusColor);
            ImGui::Dummy(scale(STATUS_SQUARE_SIZE));
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tooltip);
            ImGui::SameLine();

            ImGui::Text("Motor %s (%d)", elog->getQualNames().at(qual).c_str(), qual.id);
            if(!data.values->empty()) ImGui::Text("Current Reported Speed: %f", data.values->back());
            else ImGui::Text("Current Reported Speed: 0");
            ImGui::Text("Set value: ");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(75_sc);
            ImGui::InputFloat("##motorinput", &input);
            ImGui::SameLine();

            if(lockButtons || data.values->empty()) ImGui::BeginDisabled();
            if(ImGui::Button("Set")) {
                hwctrl::writeMotor(qual.id, input);
                hwctrl::buttonTimer.reset();
            }
            if(lockButtons || data.values->empty()) ImGui::EndDisabled();

            ImGui::NewLine();
            ImGui::Separator();
            ImGui::PopID();
        }

        if(disable) ImGui::EndDisabled();

        ImGui::PopID();
        ImGui::PopID();
    }
} // namespace LRI::RCI
