#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <fontconfig/fontconfig.h>
#include <png.h>
#include <vector>

#include "LinuxIcon.h"
#endif

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

#include <GLFW/glfw3.h>

#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "headers/MainWindow.h"
#include "imgui.h"

// Entry point of the application. On Windows this is the GUI subsystem build (the WIN32 target in CMakeLists.txt), so
// startup failures are reported with a message box; on Linux they are written to stderr.

#ifdef CTM_WAYLAND_TOPLEVEL_ICON
extern "C" GLFWAPI void ctmSetWaylandIcon(GLFWwindow* window, const GLFWimage* image);
#endif

namespace {

std::string g_lastGlfwError = "unknown error";

// GLFW reports every failure (window, context, monitor, ...) through this callback; the text ends up in the message box.
void glfwErrorCallback(int error, const char* description) {
    g_lastGlfwError = std::to_string(error) + ": " + (description != nullptr ? description : "unknown error");
}

void showError(const std::string& message) {
    const std::string text = "Cool Task Manager\n\n" + message;
#ifdef _WIN32
    MessageBoxA(nullptr, text.c_str(), "Cool Task Manager", MB_OK | MB_ICONERROR);
#else
    std::fputs(text.c_str(), stderr);
    std::fputc('\n', stderr);
#endif
}

// The window and the UI are sized in physical pixels, so they follow the display scaling reported by the platform.
float detectUiScale() {
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    if (monitor == nullptr) return 1.0f;

    float x_scale = 1.0f;
    float y_scale = 1.0f;
    glfwGetMonitorContentScale(monitor, &x_scale, &y_scale);

#ifdef _WIN32
    // Let the window follow the monitor it is moved to; the initial font/style scale above stays as it is.
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
#endif

    return x_scale > 1.0f ? std::min(x_scale, 3.0f) : 1.0f;
}

void applyUiStyle(float ui_scale) {
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark(&style);
    style.WindowPadding = ImVec2(12.0f, 12.0f);
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.CellPadding = ImVec2(6.0f, 2.0f);
    style.SeparatorTextPadding = ImVec2(0.0f, 5.0f);
    style.SeparatorTextBorderSize = 1.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 6.0f;
    style.ChildRounding = 6.0f;
    style.TabRounding = 5.0f;
    style.ScrollbarSize = 12.0f;

    const ImVec4 background(0.07f, 0.09f, 0.13f, 1.0f);
    const ImVec4 surface(0.10f, 0.13f, 0.18f, 1.0f);
    const ImVec4 border(0.17f, 0.21f, 0.28f, 1.0f);
    const ImVec4 control(0.16f, 0.20f, 0.27f, 1.0f);
    const ImVec4 hover(0.20f, 0.28f, 0.39f, 1.0f);
    const ImVec4 selected(0.19f, 0.33f, 0.50f, 1.0f);
    const ImVec4 pressed(0.22f, 0.39f, 0.60f, 1.0f);
    const ImVec4 accent(0.48f, 0.73f, 1.0f, 1.0f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = ImVec4(0.91f, 0.94f, 0.98f, 1.0f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.64f, 0.70f, 0.78f, 1.0f);
    colors[ImGuiCol_WindowBg] = background;
    colors[ImGuiCol_PopupBg] = surface;
    colors[ImGuiCol_Border] = border;
    colors[ImGuiCol_FrameBg] = surface;
    colors[ImGuiCol_FrameBgHovered] = control;
    colors[ImGuiCol_FrameBgActive] = hover;
    colors[ImGuiCol_TitleBg] = surface;
    colors[ImGuiCol_TitleBgActive] = control;
    colors[ImGuiCol_ScrollbarBg] = background;
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.30f, 0.36f, 0.46f, 1.0f);
    colors[ImGuiCol_ScrollbarGrabHovered] = selected;
    colors[ImGuiCol_ScrollbarGrabActive] = pressed;
    colors[ImGuiCol_CheckMark] = accent;
    colors[ImGuiCol_Button] = control;
    colors[ImGuiCol_ButtonHovered] = hover;
    colors[ImGuiCol_ButtonActive] = pressed;
    colors[ImGuiCol_Header] = selected;
    colors[ImGuiCol_HeaderHovered] = hover;
    colors[ImGuiCol_HeaderActive] = pressed;
    colors[ImGuiCol_Separator] = border;
    colors[ImGuiCol_SeparatorHovered] = accent;
    colors[ImGuiCol_SeparatorActive] = accent;
    colors[ImGuiCol_Tab] = surface;
    colors[ImGuiCol_TabHovered] = hover;
    colors[ImGuiCol_TabActive] = selected;
    colors[ImGuiCol_TabUnfocused] = surface;
    colors[ImGuiCol_TabUnfocusedActive] = selected;
    colors[ImGuiCol_PlotLines] = accent;
    colors[ImGuiCol_PlotLinesHovered] = ImVec4(0.72f, 0.87f, 1.0f, 1.0f);
    colors[ImGuiCol_PlotHistogram] = selected;
    colors[ImGuiCol_TableHeaderBg] = control;
    colors[ImGuiCol_TableBorderStrong] = border;
    colors[ImGuiCol_TableBorderLight] = surface;
    colors[ImGuiCol_TableRowBgAlt] = surface;
    colors[ImGuiCol_TextSelectedBg] = selected;
    colors[ImGuiCol_NavHighlight] = accent;

    style.ScaleAllSizes(ui_scale);
}

#ifndef _WIN32
void setLinuxWindowIcon(GLFWwindow* window) {
    const int platform = glfwGetPlatform();
#ifndef CTM_WAYLAND_TOPLEVEL_ICON
    if (platform != GLFW_PLATFORM_X11) return;
#endif

    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&image, kLinuxIcon, sizeof(kLinuxIcon))) return;
    image.format = PNG_FORMAT_RGBA;
    std::vector<unsigned char> pixels(PNG_IMAGE_SIZE(image));
    if (png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr)) {
        const GLFWimage icon{static_cast<int>(image.width), static_cast<int>(image.height), pixels.data()};
        if (platform == GLFW_PLATFORM_X11) glfwSetWindowIcon(window, 1, &icon);
#ifdef CTM_WAYLAND_TOPLEVEL_ICON
        if (platform == GLFW_PLATFORM_WAYLAND) ctmSetWaylandIcon(window, &icon);
#endif
    }
    png_image_free(&image);
}
#endif

void loadFont(float ui_scale) {
    ImGuiIO& io = ImGui::GetIO();

    static const ImWchar ranges[] = {
        0x0020, 0x00FF, // Basic Latin + Latin Supplement (includes ° and µ)
        0x0400, 0x052F, // Cyrillic + Cyrillic Supplement
        0x2000, 0x206F, // General punctuation: em dash, en dash, quotes, ellipsis (rendered as "?" otherwise)
        0x2DE0, 0x2DFF, // Cyrillic Extended-A
        0xA640, 0xA69F, // Cyrillic Extended-B
        0,
    };

    // Oversampling improves the hinted, downscaled glyphs that DPI scaling produces.
    ImFontConfig config;
    config.OversampleH = 2;
    config.OversampleV = 1;

#ifdef _WIN32
    const char* candidates[] = {
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\tahoma.ttf",
        "C:\\Windows\\Fonts\\arial.ttf",
    };
    for (const char* path : candidates) {
        if (!std::filesystem::exists(path)) continue;
        if (io.Fonts->AddFontFromFileTTF(path, 16.0f * ui_scale, &config, ranges)) return;
    }
#else
    // Match the system sans-serif font with the Cyrillic and punctuation used by the UI.
    if (auto* pattern = FcNameParse(reinterpret_cast<const FcChar8*>("sans-serif:charset=0410 2013 2014"))) {
        FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
        FcDefaultSubstitute(pattern);
        FcResult result{};
        auto* match = FcFontMatch(nullptr, pattern, &result);
        FcPatternDestroy(pattern);
        if (match) {
            FcChar8* file = nullptr;
            FcPatternGetInteger(match, FC_INDEX, 0, &config.FontNo);
            ImFont* font = nullptr;
            if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch &&
                std::filesystem::is_regular_file(reinterpret_cast<const char*>(file))) {
                font = io.Fonts->AddFontFromFileTTF(reinterpret_cast<const char*>(file), 16.0f * ui_scale, &config,
                                                   ranges);
            }
            FcPatternDestroy(match);
            if (font && io.Fonts->Build() && font->FindGlyphNoFallback(0x2014)) return;
            io.Fonts->Clear();
        }
    }
#endif
    // The built-in font has no em dash. Add one to its atlas for systems without a usable UI font.
    config.FontNo = 0;
    config.SizePixels = 13.0f * ui_scale;
    ImFont* font = io.Fonts->AddFontDefault(&config);
    const int width = static_cast<int>(config.SizePixels);
    const int thickness = std::max(1, static_cast<int>(ui_scale));
    const int dash = io.Fonts->AddCustomRectFontGlyph(font, 0x2014, width, thickness, static_cast<float>(width),
                                                     ImVec2(0.0f, config.SizePixels * 0.55f));
    unsigned char* pixels = nullptr;
    int atlas_width = 0;
    int atlas_height = 0;
    io.Fonts->GetTexDataAsAlpha8(&pixels, &atlas_width, &atlas_height);
    const auto* rect = io.Fonts->GetCustomRectByIndex(dash);
    if (!pixels || !rect->IsPacked()) return;
    for (int y = 0; y < rect->Height; ++y) {
        std::fill_n(pixels + (rect->Y + y) * atlas_width + rect->X, rect->Width, 255);
    }
}

int runApplication() {
#ifdef _WIN32
    // SHOpenFolderAndSelectItems (the "Open" button of the process tab) needs COM on the calling thread; the shell
    // expects a single-threaded apartment. GLFW and Dear ImGui do not use COM, so this does not interfere with them.
    const HRESULT com_result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    (void)com_result;
#endif

    glfwSetErrorCallback(glfwErrorCallback);

    if (glfwInit() == GLFW_FALSE) {
        showError("Could not initialize GLFW: " + g_lastGlfwError);
        return 1;
    }

    const float ui_scale = detectUiScale();

#ifndef _WIN32
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "cooltaskmanager");
    glfwWindowHintString(GLFW_X11_CLASS_NAME, "cooltaskmanager");
    glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "cooltaskmanager");
#endif
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(static_cast<int>(1000.0f * ui_scale), static_cast<int>(700.0f * ui_scale),
                                          "Cool Task Manager", nullptr, nullptr);
    if (window == nullptr) {
        showError("Could not create the application window: " + g_lastGlfwError);
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync

#ifdef _WIN32
    // GLFW registers its window class with the icon named GLFW_ICON from the executable (CoolTaskManager.rc embeds it)
    // but never sets the small (16 px) class icon, which the title bar and Alt-Tab prefer. Fill it from the same
    // resource, so window creation has no chance to show GLFW's stock icon.
    if (HICON small_icon = static_cast<HICON>(LoadImageW(nullptr, MAKEINTRESOURCEW(32512), IMAGE_ICON,
                                                         GetSystemMetrics(SM_CXSMICON),
                                                         GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR))) {
        SetClassLongPtrW(reinterpret_cast<HWND>(glfwGetWin32Window(window)), GCLP_HICONSM,
                         reinterpret_cast<LONG_PTR>(small_icon));
    }

    // Creating a window replaces the class icons with GLFW's generic ones. An empty image list puts the icons of the
    // window class back (GCLP_HICON / GCLP_HICONSM), i.e. IDI_APP = 32512 embedded from icon.ico by
    // CoolTaskManager.rc. Without this the taskbar, Alt-Tab and the title bar show the default application icon.
    glfwSetWindowIcon(window, 0, nullptr);
#else
    setLinuxWindowIcon(window);
#endif

    // Init ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;  // fixed full-window layout: nothing to persist in imgui.ini

    applyUiStyle(ui_scale);
    loadFont(ui_scale);

    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
        showError("Could not initialize the GLFW backend.");
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    const char* glsl_version = "#version 130";
    if (!ImGui_ImplOpenGL3_Init(glsl_version)) {
        showError("Could not initialize the OpenGL 3 backend.");
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    MainWindow mainWindow;

    // One ImGui frame per swap; glfwSwapInterval(1) ties the loop to the display refresh rate.
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        mainWindow.pollTasks();

        // A minimized window has a zero-sized framebuffer and a zero DisplaySize. Building a frame from that produces
        // negative widget sizes (the hardware graphs and children would get a negative width/height), so wait until
        // the window is restored instead of rendering.
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0) {
            glfwWaitEventsTimeout(0.1);
            continue;
        }

        // New frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        mainWindow.render();

        // Render. The viewport uses the framebuffer size (not the window size) so the image is not stretched on
        // displays with a fractional scaling factor.
        ImGui::Render();
        int display_w = 0;
        int display_h = 0;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        const ImVec4& background = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
        glClearColor(background.x, background.y, background.z, background.w);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    mainWindow.releaseGpuResources();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

#ifdef _WIN32
    if (SUCCEEDED(com_result)) CoUninitialize();
#endif

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

}  // namespace

#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE /*instance*/, HINSTANCE /*previous_instance*/, PWSTR /*command_line*/,
                    int /*show_command*/) {
    return runApplication();
}
#else
int main(int /*argc*/, char** /*argv*/) { return runApplication(); }
#endif
