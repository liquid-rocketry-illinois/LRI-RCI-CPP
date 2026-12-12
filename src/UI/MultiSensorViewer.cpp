#include <filesystem>
#include <format>
#include <ranges>

#include "UI/MultiSensorViewer.h"
#include "UI/gutils.h"
#include "hardware/hwctrl.h"
#include "implot.h"
#include "implot_internal.h"

// Module for displaying sensor values. Most complicated viewer class
namespace LRI::RCI {
    std::vector<MultiSensorViewer::GraphMeta> MultiSensorViewer::makeGraphMeta(const std::vector<GraphData>& graphs) {
        std::vector<GraphMeta> gms;
        for(const auto& graph : graphs) {
            if(graph.channels.empty()) {
                hwctrl::addError(Error::LWARNING, "Empty multisensors graph");
                continue;
            }

            GraphMeta gm;
            gm.title = graph.title;
            gm.channels = graph.channels; // All entries in graph.channels should have the same devclass and channel
            const auto& ch = graph.channels.front();

            const size_t axis = GraphInfo::GRAPHINFO.at(ch.devclass).lines.at(ch.channel).axis;
            gm.axis = GraphInfo::GRAPHINFO.at(ch.devclass).axes.at(axis).name;
            gms.emplace_back(std::move(gm));
        }

        return gms;
    }

    std::map<HardwareChannel, MultiSensorViewer::ChannelData>
    MultiSensorViewer::makeChannelData(const std::vector<GraphData>& graphs, const EventLog* elog) {
        std::map<HardwareChannel, ChannelData> data;
        for(const auto& graph : graphs) {
            for(const auto& ch : graph.channels) {
                if(data.contains(ch)) continue;
                data[ch] = {elog->getChannelFloatData(ch),
                            std::format("{} {}", elog->getQualNames().at(ch),
                                        GraphInfo::GRAPHINFO.at(ch.devclass).lines.at(ch.channel).legend)};
            }
        }

        return data;
    }

    // Store the abridged state
    // Add the qualifiers to track and their associated state pointer to the map
    MultiSensorViewer::MultiSensorViewer(const std::vector<GraphData>& graphs, const EventLog* elog) :
        elog(elog ? elog : hwctrl::getELog()), graphs(makeGraphMeta(graphs)),
        channelData(makeChannelData(graphs, MultiSensorViewer::elog)) {}

    void MultiSensorViewer::render() {
        ImGui::PushID("SensorViewer");
        ImGui::PushID(classid);

        const ImVec2 plotsize = GraphInfo::calcPlotSize();

        if(graphs.empty()) ImGui::Text("No graphs!");

        for(size_t i = 0; i < graphs.size(); i++) {
            ImGui::PushID(static_cast<int>(i));

            const auto& graph = graphs[i];

            if(!ImPlot::BeginPlot(graph.title.c_str(), plotsize)) {
                ImGui::PopID();
                continue;
            }

            ImPlot::SetupAxes("Time (s)", graph.axis.c_str(),
                              ImPlotAxisFlags_AutoFit | ImPlotAxisFlags_AutoFollowSlider, ImPlotAxisFlags_AutoFit);

            bool autofit = ImPlot::GetCurrentContext()->CurrentPlot->Axes[ImAxis_X1].Flags & ImPlotAxisFlags_AutoFit;

            for(const auto& channel : graph.channels) {
                const auto& line = channelData.at(channel);

                TargetFloatPlotData pd;
                if(autofit) {
                    float aft = ImPlot::GetAxisFollowDistance();
                    if(aft == 0) pd = TargetFloatPlotData(&line.data, NUM_GRAPH_POINTS);
                    else {
                        auto millisFollowDistance = static_cast<uint32_t>(aft * 1000);
                        uint32_t displayStart = 0;
                        if(!line.data.times->empty()) {
                            uint32_t lastAvailableTime = line.data.times->back().ttime;
                            if(lastAvailableTime > millisFollowDistance)
                                displayStart = lastAvailableTime - millisFollowDistance;
                        }
                        pd = TargetFloatPlotData(&line.data, NUM_GRAPH_POINTS, displayStart, UINT32_MAX);
                    }
                }

                else {
                    auto plotDims = ImPlot::GetPlotLimits();
                    // Need to *1000 to undo the /1000 in implotTargetFloat
                    auto min = static_cast<uint32_t>(std::max(0., plotDims.X.Min * 1000));
                    auto max = static_cast<uint32_t>(std::max(0., plotDims.X.Max * 1000));
                    pd = TargetFloatPlotData(&line.data, NUM_GRAPH_POINTS, min, max);
                }

                ImPlot::PlotLineG(line.lineName.c_str(), implotTargetFloat, &pd, pd.numPoints);
            }

            ImPlot::EndPlot();
            ImGui::PopID();
        }

        ImGui::PopID();
        ImGui::PopID();
    }
} // namespace LRI::RCI
