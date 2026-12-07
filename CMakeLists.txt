# hwinfo requires CMake 3.22, so the project cannot advertise an older minimum.
cmake_minimum_required(VERSION 3.22)
project(CoolTaskManager LANGUAGES CXX)

# hwinfo's public API uses C++23 (<expected>, std::to_underlying), so the application is built as C++23 as well.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The parts of GLFW the application does not use.
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# glfw and hwinfo are git submodules: clone with --recursive or run
# `git submodule update --init --recursive` inside an existing clone.
# On Linux GLFW needs the X11 development packages (libx11-dev, libxrandr-dev, libxinerama-dev, libxcursor-dev,
# libxi-dev) or the Wayland equivalents.
add_subdirectory(third_party/glfw)
add_subdirectory(third_party/hwinfo)

# ImGui is not vendored: it is cloned by the first configure, which therefore needs network access.
include(FetchContent)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.90.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui_backend
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.h
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.h
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
)
target_include_directories(imgui_backend PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui_backend PRIVATE glfw)

find_package(OpenGL REQUIRED)

if(WIN32)
    # The resource compiler builds the .res that carries the application icon (rc.exe from the Windows SDK).
    # Without enable_language(RC) CMake silently ignores the .rc file listed in add_executable().
    enable_language(RC)

    # WIN32: GUI subsystem, so no console window is opened next to the application window.
    # CoolTaskManager.rc embeds icon.ico into the executable; the window class of GLFW then shows it in the taskbar.
    add_executable(CoolTaskManager WIN32
        main.cpp
        CoolTaskManager.rc
    )
else()
    include(GNUInstallDirs)
    find_package(Fontconfig REQUIRED)
    find_package(PNG REQUIRED)

    set(icon_file "${CMAKE_CURRENT_SOURCE_DIR}/assets/cooltaskmanager.png")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${icon_file}")
    file(READ "${icon_file}" icon_bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," icon_bytes "${icon_bytes}")
    file(CONFIGURE OUTPUT generated/LinuxIcon.h CONTENT
        "inline constexpr unsigned char kLinuxIcon[] = {@icon_bytes@};\n" @ONLY)

    add_executable(CoolTaskManager main.cpp)
    target_include_directories(CoolTaskManager PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_link_libraries(CoolTaskManager PRIVATE Fontconfig::Fontconfig PNG::PNG)

    if(GLFW_BUILD_WAYLAND)
        pkg_get_variable(wayland_protocols wayland-protocols pkgdatadir)
        set(icon_protocol "${wayland_protocols}/staging/xdg-toplevel-icon/xdg-toplevel-icon-v1.xml")
        if(EXISTS "${icon_protocol}")
            set(protocol_header "${CMAKE_CURRENT_BINARY_DIR}/generated/xdg-toplevel-icon-client.h")
            set(protocol_code "${CMAKE_CURRENT_BINARY_DIR}/generated/xdg-toplevel-icon-code.h")
            add_custom_command(OUTPUT "${protocol_header}" "${protocol_code}"
                COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" client-header "${icon_protocol}" "${protocol_header}"
                COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" private-code "${icon_protocol}" "${protocol_code}"
                DEPENDS "${icon_protocol}"
                VERBATIM)
            add_custom_target(ctm_wayland_icon_protocol DEPENDS "${protocol_header}" "${protocol_code}")
            add_dependencies(glfw ctm_wayland_icon_protocol)
            target_sources(glfw PRIVATE desktop/WaylandIcon.c)
            target_include_directories(glfw PRIVATE third_party/glfw/src "${CMAKE_CURRENT_BINARY_DIR}/generated")
            target_compile_definitions(CoolTaskManager PRIVATE CTM_WAYLAND_TOPLEVEL_ICON)
        endif()
    endif()

    file(RELATIVE_PATH lib_from_bin "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
    set_target_properties(CoolTaskManager PROPERTIES INSTALL_RPATH "\$ORIGIN/${lib_from_bin}")
    install(TARGETS CoolTaskManager RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(FILES assets/cooltaskmanager.desktop
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES "${icon_file}"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps")
endif()

if(MSVC)
    # Sources are UTF-8: keep the degree sign and other non-ASCII literals intact.
    target_compile_options(CoolTaskManager PRIVATE /utf-8)
endif()

if(WIN32)
    # windows.h must not include the legacy winsock.h: HardwareTab.h needs winsock2.h + ws2ipdef.h for GetIfEntry2.
    target_compile_definitions(CoolTaskManager PRIVATE WIN32_LEAN_AND_MEAN)
endif()

target_link_libraries(CoolTaskManager PRIVATE
    glfw
    hwinfo
    OpenGL::GL
    imgui_backend
)

if(WIN32)
    target_link_libraries(CoolTaskManager PRIVATE
        advapi32  # process token queries (OpenProcessToken, LookupAccountSidW) in ProcessTab
        iphlpapi  # GetIfEntry2 (link speed and traffic counters) in HardwareTab
        shell32   # SHGetFileInfoW (process icons) and SHOpenFolderAndSelectItems ("open folder") in ProcessTab
        ole32     # CoInitializeEx (required by SHOpenFolderAndSelectItems) in main.cpp
    )
endif()
