#ifndef LRI_CONTROL_PANEL_NFD_HELPER_H
#define LRI_CONTROL_PANEL_NFD_HELPER_H

#include <filesystem>

#include "UI/Window.h"

namespace LRI::RCI {
    struct FilePickResult {
        enum { SUCCESS, CANCELLED, ERR } state = SUCCESS;

        std::filesystem::path outpath;
    };
    // This function is implemented in utils.cpp
    FilePickResult pickRCIFile(Window* owner);

    void nfdHelperInit();
    void nfdHelperCleanup();
} // namespace LRI::RCI

#endif // LRI_CONTROL_PANEL_NFD_HELPER_H
