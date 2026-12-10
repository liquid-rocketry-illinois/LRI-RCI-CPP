#include "UI/Renderable.h"
#include "imgui.h"

namespace LRI::RCI {
    int Renderable::CLASSID = 0;
    Renderable::Renderable() : classid(CLASSID++) {}

    RenderableGroup::RenderableGroup(std::vector<Renderable*>&& items, bool separators) :
        items(std::move(items)), separators(separators) {}

    RenderableGroup::~RenderableGroup() {
        for(const auto& i : items) delete i;
    }

    void RenderableGroup::render() {
        size_t i = 0;
        for(const auto& item : items) {
            if(i++ != 0) ImGui::Separator();
            item->render();
        }
    }
} // namespace LRI::RCI
