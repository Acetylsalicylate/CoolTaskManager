#pragma once

#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <pwd.h>
#include <spawn.h>
#include <sstream>
#include <string>
#include <strings.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

#include "ProcessInfo.h"

namespace LinuxProcesses {

inline long clockTicks() {
    static const long ticks = sysconf(_SC_CLK_TCK);
    return ticks;
}

inline bool readStat(const std::filesystem::path& directory, ProcessInfo& process) {
    std::ifstream file(directory / "stat");
    std::string stat;
    if (!std::getline(file, stat, '\0')) return false;
    const auto first = stat.find('(');
    const auto last = stat.rfind(')');
    if (first == std::string::npos || last <= first || last == std::string::npos) return false;

    // comm can contain spaces, parentheses and newlines. The last ')' terminates it.
    std::istringstream fields(stat.substr(last + 1));
    char state = 0;
    pid_t group = 0;
    std::string unused;
    std::uint64_t user_ticks = 0;
    std::uint64_t kernel_ticks = 0;
    std::uint64_t virtual_bytes = 0;
    long long resident_pages = 0;
    if (!(fields >> state >> process.ppid >> group >> process.session)) return false;
    for (int field = 7; field <= 13; ++field) fields >> unused;
    if (!(fields >> user_ticks >> kernel_ticks >> unused >> unused >> unused >> process.priority >>
          process.threads >> unused >> process.creation >> virtual_bytes >> resident_pages)) return false;

    process.name = stat.substr(first + 1, last - first - 1);
    if (clockTicks() <= 0) return false;
    const auto ticks = static_cast<std::uint64_t>(clockTicks());
    const auto cpu_ticks = user_ticks + kernel_ticks;
    process.cpu_time = (cpu_ticks / ticks) * 10'000'000 + (cpu_ticks % ticks) * 10'000'000 / ticks;
    static const long page_size = sysconf(_SC_PAGESIZE);
    if (resident_pages > 0 && page_size > 0) {
        process.working_set = static_cast<std::size_t>(resident_pages) * static_cast<std::size_t>(page_size);
    }
    return true;
}

inline void readStatus(const std::filesystem::path& directory, ProcessInfo& process,
                       std::unordered_map<uid_t, std::string>& users) {
    std::ifstream status(directory / "status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.starts_with("Uid:")) {
            std::istringstream values(line.substr(4));
            uid_t real = 0;
            uid_t effective = 0;
            if (!(values >> real >> effective)) continue;

            auto [entry, inserted] = users.try_emplace(effective);
            if (inserted) {
                const auto* account = getpwuid(effective);
                entry->second = account ? account->pw_name : std::to_string(effective);
            }
            process.user = entry->second;
        } else if (line.starts_with("VmSwap:")) {
            std::istringstream values(line.substr(7));
            std::size_t kib = 0;
            if (values >> kib) process.pagefile_bytes = kib * 1024;
        }
    }
}

inline void collect(std::vector<ProcessInfo>& processes, std::string& error) {
    if (clockTicks() <= 0) {
        error = "Cannot determine the Linux clock tick rate";
        return;
    }

    std::unordered_map<uid_t, std::string> users;
    std::error_code scan_error;
    const std::filesystem::directory_iterator end;
    for (std::filesystem::directory_iterator entry("/proc", scan_error); entry != end && !scan_error;
         entry.increment(scan_error)) {
        const auto directory = entry->path();
        const auto name = directory.filename().native();
        ProcessInfo process;
        const auto result = std::from_chars(name.data(), name.data() + name.size(), process.pid);
        if (result.ec != std::errc{} || result.ptr != name.data() + name.size() || process.pid <= 0) continue;
        if (!readStat(directory, process)) continue;

        std::error_code detail_error;
        process.path = std::filesystem::read_symlink(directory / "exe", detail_error).native();
        readStatus(directory, process, users);
        std::size_t descriptors = 0;
        for (std::filesystem::directory_iterator fd(directory / "fd", detail_error); fd != end && !detail_error;
             fd.increment(detail_error)) {
            ++descriptors;
        }
        if (!detail_error) {
            // Counting our own descriptors opens one extra descriptor for this directory.
            process.handles = (process.pid == getpid() && descriptors > 0) ? descriptors - 1 : descriptors;
        }

        ProcessInfo current;
        if (readStat(directory, current) && current.creation == process.creation) {
            processes.push_back(std::move(process));
        }
    }
    if (scan_error) error = std::format("Cannot read /proc: {}", scan_error.message());
}

inline std::string formatStartTime(std::uint64_t creation) {
    static const auto boot_time = [] {
        std::ifstream stat("/proc/stat");
        std::string line;
        while (std::getline(stat, line)) {
            if (!line.starts_with("btime ")) continue;
            std::istringstream value(line.substr(6));
            std::time_t seconds = 0;
            if (value >> seconds) return seconds;
        }
        return std::time_t{};
    }();

    if (boot_time == 0 || clockTicks() <= 0) return "-";
    const auto seconds = boot_time + static_cast<std::time_t>(creation / clockTicks());
    std::tm local{};
    char date[32]{};
    if (!localtime_r(&seconds, &local) || std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &local) == 0) {
        return "-";
    }
    return date;
}

inline std::string terminate(pid_t pid, std::uint64_t creation, int signal) {
    if (pid <= 1) return "The system init process cannot be ended here";
#if defined(SYS_pidfd_open) && defined(SYS_pidfd_send_signal)
    // Pin the kernel process identity before checking the snapshot's start time.
    const int fd = static_cast<int>(syscall(SYS_pidfd_open, pid, 0));
    if (fd < 0) {
        return std::format("Cannot open PID {}: {}", pid, std::strerror(errno));
    }
    ProcessInfo current;
    if (!readStat(std::filesystem::path("/proc") / std::to_string(pid), current) || current.creation != creation) {
        close(fd);
        return std::format("PID {} is no longer the selected process", pid);
    }
    const auto result = syscall(SYS_pidfd_send_signal, fd, signal, nullptr, 0);
    const int error = errno;
    close(fd);
    if (result < 0) return std::format("Cannot end PID {}: {}", pid, std::strerror(error));
    return {};
#else
    (void)creation;
    (void)signal;
    return "Ending tasks requires pidfd support";
#endif
}

struct Child {
    pid_t pid;
    const char* action;
};

inline std::string startTask(char* command, std::vector<Child>& children) {
    pid_t child = 0;
    char shell[] = "/bin/sh";
    char option[] = "-c";
    char* args[] = {shell, option, command, nullptr};
    const int error = posix_spawn(&child, shell, nullptr, nullptr, args, environ);
    if (error != 0) return std::format("Cannot start command: {}", std::strerror(error));
    children.push_back({child, "Command"});
    return {};
}

inline std::string openFolder(const std::string& path, std::vector<Child>& children) {
    std::string folder = std::filesystem::path(path).parent_path().native();
    if (folder.empty() || folder.front() != '/') return "Executable folder is unavailable";

    pid_t child = 0;
    char opener[] = "xdg-open";
    char* args[] = {opener, folder.data(), nullptr};
    const int error = posix_spawnp(&child, opener, nullptr, nullptr, args, environ);
    if (error != 0) return std::format("Cannot open the executable folder: {}", std::strerror(error));
    children.push_back({child, "File manager opener"});
    return {};
}

inline void reapChildren(std::vector<Child>& children, std::string& message) {
    std::erase_if(children, [&](const Child& child) {
        int status = 0;
        const auto result = waitpid(child.pid, &status, WNOHANG);
        if (result == child.pid && WIFEXITED(status) && WEXITSTATUS(status) != 0) {
            message = std::format("{} exited with status {}", child.action, WEXITSTATUS(status));
        }
        return result == child.pid || (result < 0 && errno == ECHILD);
    });
}

}  // namespace LinuxProcesses
