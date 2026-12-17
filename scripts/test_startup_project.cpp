/* SPDX-License-Identifier: MPL-2.0 */
#include "startup_project.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <unistd.h>
namespace fs = std::filesystem;
int main(int argc, char **argv) {
    assert(argc == 2);
    const fs::path tmp = fs::path(argv[1]);
    const fs::path work = tmp / "workspace";
    const auto root = work.string() + "/";
    auto reset = [&] { fs::remove_all(work); fs::create_directories(work); };
    auto file = [&](const fs::path &p) { std::ofstream(p) << "// synthetic fixture"; };
    auto selected = [&] { return kirimotion::select_startup_project(root); };
    auto want = [&](const char *label, const std::string &path, const char *kind) {
        const auto r = selected();
        assert(!r.error && r.path == path && std::string(r.kind) == kind);
        std::cout << "PASS " << label << "\n";
    };
    reset(); want("root fallback", root, "root");
    for (const char *name : {"data.xp3", "Data.xp3", "DATA.XP3", "dAtA.Xp3"}) {
        reset(); file(work / name); want(name, root + name, "archive");
    }
    reset(); fs::create_directory(work / "data.xp3"); want("wrong type ignored", root, "root");
    reset(); fs::create_directory(work / "content-data"); file(work / "content-data/startup.tjs");
    want("content-data loose startup", root + "content-data/", "content-data");
    file(work / "data.xp3"); want("content-data priority", root + "content-data/", "content-data");
    reset(); fs::create_directory(work / "CoNtEnT-DaTa"); file(work / "CoNtEnT-DaTa/STARTUP.TJS");
    want("mixed-case loose startup", root + "CoNtEnT-DaTa/", "content-data");
    reset(); fs::create_directory(work / "data"); file(work / "data/startup.tjs");
    want("data loose startup", root + "data/", "data");
    file(work / "data.xp3"); want("archive before data", root + "data.xp3", "archive");
    reset(); fs::create_directory(work / "data"); file(work / "data/image.png");
    file(work / "startup.tjs"); want("asset-only folder does not steal root", root, "root");
    reset(); file(work / "data.xp3"); file(work / "dAtA.Xp3");
    assert(selected().error); std::cout << "PASS ambiguous archive rejected\n";
    reset(); fs::create_directory(work / "content-data"); file(work / "content-data/startup.tjs");
    file(work / "content-data/STARTUP.TJS"); assert(selected().error);
    std::cout << "PASS ambiguous loose startup rejected\n";
    reset(); const auto source = tmp / "source.xp3"; file(source);
    fs::create_symlink(source, work / "dAtA.Xp3");
    want("existing staging symlink", root + "dAtA.Xp3", "archive");
    // Nonexistent root must not be silently treated as a valid project.
    fs::remove_all(work); assert(selected().error); std::cout << "PASS inaccessible root rejected\n";
}
