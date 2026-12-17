/* SPDX-License-Identifier: MPL-2.0
 * Source form available with this repository. See https://mozilla.org/MPL/2.0/.
 */
#pragma once
#include <filesystem>
#include <string>
#include <system_error>
#include <unistd.h>

namespace kirimotion {
namespace fs = std::filesystem;

struct StartupProject {
    std::string path;
    const char *kind = "root";
    const char *error = nullptr;
};

inline bool same_ascii_name(const std::string &a, const std::string &b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        auto lower = [](unsigned char c) {
            return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
        };
        if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
}

struct Candidate {
    fs::path path;
    const char *error = nullptr;
};

// Only direct children of the registered folder are considered.
// Follow the app's existing staging symlinks for type checks; do not change
// storage permissions, open script contents, or interpret Windows executables.
inline Candidate unique_child(const fs::path &folder, const char *name, bool directory) {
    std::error_code ec;
    fs::directory_iterator it(folder, ec), end;
    if (ec) return {{}, "directory scan failed"};
    Candidate result;
    for (; it != end; it.increment(ec)) {
        if (ec) return {{}, "directory scan failed"};
        if (!same_ascii_name(it->path().filename().string(), name)) continue;
        auto status = it->status(ec);
        if (ec) return {{}, "candidate type unavailable"};
        if (directory ? !fs::is_directory(status) : !fs::is_regular_file(status)) continue;
        if (::access(it->path().c_str(), directory ? R_OK | X_OK : R_OK) != 0)
            return {{}, "candidate not readable"};
        if (!result.path.empty()) return {{}, "ambiguous case-insensitive project name"};
        result.path = it->path();
    }
    if (ec) return {{}, "directory scan failed"};
    return result;
}

inline StartupProject select_startup_project(const std::string &root) {
    // Windows-derived ordinary layouts, restricted to standard, explicit
    // startup candidates. An asset-only folder must not steal the root project.
    auto loose_folder = [&](const char *name) -> StartupProject {
        auto folder = unique_child(root, name, true);
        if (folder.error) return {{}, name, folder.error};
        if (folder.path.empty()) return {{}, name, nullptr};
        auto startup = unique_child(folder.path, "startup.tjs", false);
        if (startup.error) return {{}, name, startup.error};
        if (startup.path.empty()) return {{}, name, nullptr};
        return {folder.path.string() + "/", name, nullptr};
    };
    auto content = loose_folder("content-data");
    if (content.error || !content.path.empty()) return content;
    auto archive = unique_child(root, "data.xp3", false);
    if (archive.error) return {{}, "archive", archive.error};
    if (!archive.path.empty()) return {archive.path.string(), "archive", nullptr};
    auto data = loose_folder("data");
    if (data.error || !data.path.empty()) return data;
    return {root, "root", nullptr};
}
} // namespace kirimotion
