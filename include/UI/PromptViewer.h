#ifndef PROMPTVIEWER_H
#define PROMPTVIEWER_H

#include "Renderable.h"

// Window module for showing prompts
namespace LRI::RCI {
    class PromptViewer : public Renderable {
        bool bprompt = false;
        float fprompt = 0;

    public:
        explicit PromptViewer() = default;
        ~PromptViewer() override = default;

        void render() override;
    };
} // namespace LRI::RCI

#endif // PROMPTVIEWER_H
