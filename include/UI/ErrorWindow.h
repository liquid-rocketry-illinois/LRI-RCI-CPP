#ifndef LRI_CONTROL_PANEL_ERRORWINDOW_H
#define LRI_CONTROL_PANEL_ERRORWINDOW_H

#include "Renderable.h"

#include "hardware/EventLog.h"
#include "hardware/hwctrl.h"

namespace LRI::RCI {
    class ErrorWindow : public Renderable {
        const EventLog* const elog;

    public:
        explicit ErrorWindow(const EventLog* elog = nullptr) : elog(elog ? elog : hwctrl::getELog()) {}
        ~ErrorWindow() override = default;

        void render() override;
    };
} // namespace LRI::RCI

#endif // LRI_CONTROL_PANEL_ERRORWINDOW_H
