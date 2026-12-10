#ifndef LRI_CONTROL_PANEL_WINDOW_H
#define LRI_CONTROL_PANEL_WINDOW_H

#include <functional>
#include <set>
#include <vector>

#include <Windows.h>

#include "glfw/glfw3.h"
#include "imgui.h"

#include "Renderable.h"

#include "hardware/json.h"


namespace LRI::RCI {
    /*
     * Windowlets are the basis of the whole program. These are the individual little windows that appear
     * inside the main window when you launch the program (hence the name "windowlets"). Each windowlet is
     * what contains the different module types, and renders them. In the main function, the only thing needed
     * to render the whole program is to call Windowlet::renderWindowlets, which iterates through each windowlet
     * calling its render function, which in turn iterates through each of its modules and calls its render
     * function.
     */

    class Windowlet : public RenderableGroup {
        // An individual windowlets title, and the vector of its modules. This has to be a vector, since
        // the order of the modules matters. If you use a set, the modules will get ordered by the value
        // of their pointer, which means the exact order of modules is indeterminate.
        const std::string title;

    protected:
        // The individual windowlets renderer
        virtual void render(bool* closed, ImGuiWindowFlags flags);

    public:
        // Windowlet constructor. Takes the windowlet title and its modules
        explicit Windowlet(std::string title, std::vector<Renderable*>&& modules);
        ~Windowlet() override = default;

        void render() override;
    };

    class WindowTitlebarFunctions {
    public:
        virtual void extraTitlebarElements(float textY) = 0;
        virtual void menuPopupElements() = 0;
        virtual bool lockCloseButton() { return false; }

        WindowTitlebarFunctions() = default;
        virtual ~WindowTitlebarFunctions() = default;

        WindowTitlebarFunctions(const WindowTitlebarFunctions&) = delete;
        WindowTitlebarFunctions& operator=(const WindowTitlebarFunctions&) = delete;
    };

    class Window {
        static LRESULT borderlessProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

        GLFWwindow* window;
        WNDPROC oldProc;

        std::set<Windowlet*> windowlets;
        WindowTitlebarFunctions* wtf;
        bool defaultWindowletsActive;
        std::vector<std::function<void()>> preframes;

        std::set<Windowlet*> setupWindowlets;

        bool debugChordPrev;
        bool showDebug;

        void renderTitlebar();
        void renderBackground();
        void renderDebug();

    public:
        static constexpr float CAPTION_SIZE = 40;

        Window();
        ~Window();
        void show();
        void preframe(std::function<void()> func);

        void setWindowlets(WindowTitlebarFunctions* newWtf, std::set<Windowlet*>&& newWindowlets);
        void resetWindowlets();

        HWND getHandle() const;
    };
} // namespace LRI::RCI

#endif // LRI_CONTROL_PANEL_WINDOW_H
