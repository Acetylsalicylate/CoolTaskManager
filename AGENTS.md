# Repository Guidelines

## Project Structure & Module Organization

CoolTaskManager is a C++23 desktop application built with Dear ImGui, GLFW, and OpenGL. `main.cpp` initializes the window, renderer, and application loop. `headers/MainWindow.h` owns the tabs, `headers/HardwareTab.h` handles hardware monitoring, and `headers/ProcessTab.h` and `headers/ProcessIcons.h` handle Windows process management and icons. Linux supports hardware monitoring and displays a placeholder in the Processes tab. `CoolTaskManager.rc` embeds the Windows application asset, `icon.ico`. GLFW and hwinfo live in Git submodules under `third_party/`.

## Build & Run

Use CMake 3.22 or newer and a C++23-capable toolchain. On Linux, install OpenGL development libraries and the X11 or Wayland development dependencies required by GLFW. The first CMake configure fetches Dear ImGui v1.90.4.

- `git submodule update --init --recursive` populates dependencies in an existing clone.
- `cmake -S . -B build` configures the application.
- `cmake --build build --config Release` builds it. Set `-DCMAKE_BUILD_TYPE=Release` at configure time for single-config generators.
- Run `build/Release/CoolTaskManager.exe` with the Visual Studio generator or `./build/CoolTaskManager` with a Linux single-config generator. Keep the hwinfo DLLs beside the Windows executable.

## Coding Style & Naming

Match the surrounding C++ code. Use four-space indentation, opening braces on the same line, PascalCase types and matching header names, and lowerCamelCase functions. Follow the surrounding convention for local names. Guard Windows APIs with `_WIN32` and keep shared headers buildable on Linux.

## Testing

The application has no automated test suite or coverage target. Build and smoke-test the affected platform. For shared UI or hardware changes, launch on Windows and Linux and check Hardware tab navigation and live updates. For Windows process changes, verify the affected behavior with a disposable process. The hwinfo submodule maintains its own GoogleTest suite under `third_party/hwinfo/test/`.

## Commits & Pull Requests

Open an issue before coding. Branch from current `main` using `feature/42` or `bugfix/15`. Follow recent history with short, imperative commit subjects such as “Add process sorting and content-sized columns.”

Target `main`, explain what changed and why, link the issue with `Closes #42`, and summarize manual verification. Attach screenshots or a GIF for UI changes. See `CONTRIBUTING.md` for the full workflow.
