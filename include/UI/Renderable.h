#ifndef LRI_CONTROL_PANEL_RENDERABLE_H
#define LRI_CONTROL_PANEL_RENDERABLE_H

#include <vector>

namespace LRI::RCI {
    class Renderable {
        static int CLASSID;

    protected:
        const int classid;

    public:
        Renderable();
        virtual ~Renderable() = default;

        virtual void render() = 0;
    };

    class RenderableGroup : public Renderable {
        const std::vector<Renderable*> items;
        const bool separators;

    public:
        explicit RenderableGroup(std::vector<Renderable*>&& items, bool separators = true);
        ~RenderableGroup() override;

        void render() override;
    };
} // namespace LRI::RCI

#endif // LRI_CONTROL_PANEL_RENDERABLE_H
