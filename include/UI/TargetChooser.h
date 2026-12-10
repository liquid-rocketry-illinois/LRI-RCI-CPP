#ifndef TARGETCHOOSER_H
#define TARGETCHOOSER_H

#include "UI/Window.h"

namespace LRI::RCI {
    class TargetChooser : public Windowlet {
    public:
        explicit TargetChooser(Window* owner);
        ~TargetChooser() override = default;
        void render() override;
    };
} // namespace LRI::RCI

#endif // TARGETCHOOSER_H
