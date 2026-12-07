<p align="right">
  🇷🇺 <a href="README_RU.md">Русский</a> | 🇬🇧 <b>English</b>
</p>

# Cool Task Manager

A lightweight, modern system monitoring and task management application for Windows and Linux, built with C++23, Dear ImGui, GLFW, and OpenGL.

## Features

* **Process Viewer Tab:**
  * Displays a comprehensive list of running system processes, with executable icons on Windows.
  * Tracks **PID**, **PPID**, owner **user**, **session**, **CPU usage**, **RAM**, **thread** and **handle** counts, **priority**, and the executable **path**. Linux shows open file descriptors and the nice value.
  * Hovering a process name shows its start time, total CPU time, and memory counters (working set, plus swap on Linux or private bytes and pagefile usage on Windows).
  * **Open** in the Path column shows the executable in Explorer on Windows and opens its parent folder via `xdg-open` on Linux.
  * **Group: PPID** switches between a flat list and a parent/child tree built from parent process IDs; a group row shows the summed CPU, RAM, thread and handle or file descriptor counts of its whole branch.
  * The search field above the table filters by executable name, PID or PPID; the row under the cursor is highlighted.
  * Click a row to select it. **End task** terminates the selected process after a confirmation, **New task** opens a "Create task" dialog and starts the entered command line. On Linux, commands run through `/bin/sh`. **End task** sends SIGTERM by default and offers **Force quit** (SIGKILL). The usual Linux permissions apply.
  * Click a column header to sort by it (the order is applied inside every group as well); columns are auto-fitted to their content and can be resized.
  * Manual refresh via the **Update** button, plus an optional automatic refresh every second (**Auto** toggle).
  * If Windows starts the application at low integrity (a sandboxed launcher), Explorer integration is blocked: the toolbar warns about it and offers **Restart as administrator**. An elevated run also reveals details of protected system processes.
* **Hardware Monitoring Tab:**
  * The left pane lists every component separately: computer, operating system, mainboard, each CPU, RAM with its modules, each disk and its volumes, each GPU, each network adapter, and the battery.
  * The details pane shows everything hwinfo reports for the selected component: vendor, model, serial numbers, firmware, caches, memory modules, PCI IDs, driver versions, link speeds.
  * **CPU:** average load, per-thread utilization, clock rates, a load graph and per-thread load history.
  * **RAM:** used and available memory with a usage graph.
  * **Disks:** free and total space of every volume with a usage bar.
  * **GPU:** utilization, memory usage, temperature, power draw, fan, clocks, PCIe link, plus utilization, memory and temperature graphs.
  * **Network:** link speed and receive/transmit throughput, sampled through WinAPI (`GetIfEntry2`) on Windows and sysfs and procfs on Linux and plotted over time.
  * Hardware data is collected on a background thread, so the window stays responsive while the system is polled.
* **Modern UI:** Sleek dark-themed graphical interface powered by Dear ImGui.

## Tech Stack & Dependencies

* **Language:** C++23 (utilizing modern features like `std::format`, `std::chrono` and `std::expected`)
* **GUI Framework:** [Dear ImGui](https://github.com/ocornut/imgui) (v1.90.4, fetched by CMake)
* **Windowing & Rendering:** [GLFW](https://github.com/glfw/glfw) & OpenGL
* **Hardware Information:** [hwinfo](https://github.com/lfreist/hwinfo) library
* **Platform API:** Win32 on Windows, procfs and pidfds on Linux

## System Requirements

* **Operating System:** Windows or Linux. Ending tasks on Linux requires kernel 5.3 or newer and access to pidfd syscalls.
* **Compiler:** A C++23 compatible compiler (for example, MSVC with Visual Studio 2022 or GCC 14+ with libstdc++)
* **Build System:** CMake 3.22 or higher
* **Network:** the first CMake configure clones Dear ImGui; later builds work offline.

## Building and Running

1. Clone the repository with submodules:

   ```bash
   git clone --recursive https://github.com/Acetylsalicylate/CoolTaskManager.git
   cd CoolTaskManager
   ```

   For an existing clone, fetch the submodules with:

   ```bash
   git submodule update --init --recursive
   ```

2. Configure and build the project:

   ```bash
   cmake -S . -B build
   cmake --build build --config Release
   ```

3. Run `build/Release/CoolTaskManager.exe` (Visual Studio generator) or `./build/CoolTaskManager` (Linux, single-config generator).

On Linux, install the OpenGL, Fontconfig, and libpng development libraries and the GLFW development dependencies for X11 and/or Wayland. Both GLFW backends are enabled by default. To build on a system with only one set of dependencies, configure with `-DGLFW_BUILD_WAYLAND=OFF` or `-DGLFW_BUILD_X11=OFF`. Install `xdg-utils` to use the **Open** action.

On Linux, the X11 window icon is embedded in the binary. Wayland compositors that support xdg-toplevel-icon also receive the embedded image when built with the corresponding wayland-protocols XML. Application launchers and older Wayland compositors use the desktop entry. To install the executable, desktop entry, and icon for the current user, configure with `-DCMAKE_INSTALL_PREFIX="$HOME/.local"`, rebuild, then run `cmake --install build`.

> hwinfo is linked as shared libraries, so the `hwinfo_*.dll` files have to stay next to the executable. CMake already puts them into the same output directory as the application.

### Windows application icon

The window, taskbar and Explorer icon comes from `icon.ico` and is embedded into the executable by the resource script `CoolTaskManager.rc`; CMake compiles it with the Windows SDK resource compiler (enabled by `enable_language(RC)`). The script stores the same file under two names: `IDI_APP` for the executable and `GLFW_ICON`, which GLFW loads as its window class icon. To change the icon, replace `icon.ico` and rebuild — nothing else needs to be edited. Keep the `.rc` file name ASCII-only: resource compilers older than 14.4x reject non-ASCII paths.

> If the old icon stays in the taskbar after a rebuild, unpin the application: Windows caches icons of pinned and recently used items.
