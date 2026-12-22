// What the setup says about files that are not the game's disks: each kind is
// named, and the player is told what is needed instead.
#include "platform/disk_identity.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace {

using namespace std::string_view_literals;

struct Refused {
    const char *name;
    std::string_view start;
    std::uintmax_t size;
    std::string_view says;
};

constexpr auto kRefused = std::to_array<Refused>({
    {"one.ipf", "CAPS"sv, 2000, "IPF"},
    {"one.scp", "SCP"sv, 2000, "flux"},
    {"one.dms", "DMS!"sv, 2000, "DMS"},
    {"game.lha", "\x20\x30-lh5-"sv, 2000, "LHA"},
    {"disks.zip", "PK\x03\x04"sv, 2000, "archive on its own"},
    {"disks.7z", "7z\xBC\xAF\x27\x1C"sv, 2000, "7z"},
    {"disks.rar", "Rar!"sv, 2000, "RAR"},
    {"disk.adz", "\x1F\x8B"sv, 2000, "gzip"},
    {"game.adf", "DOS\0"sv, 901120, "ordinary Amiga disk"},
    {"custom.adf", ""sv, 901120, "ordinary ADF"},
    {"extended.adf", "UAE-1ADF"sv, 1200000, "extended ADF"},
    {"Disk.1", ""sv, 1003520, "(CRC B48F5F50): it is altered"},
    {"notes.txt", "hello"sv, 1234567, "(1,234,567 bytes)"},
    {"empty", ""sv, 0, "(0 bytes)"},
});

void require(bool condition, const char *what, const std::string &detail) {
    if (!condition) {
        std::cerr << "FAIL disk identity: " << what << ": " << detail << '\n';
        std::exit(1);
    }
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape)
int main(int argc, char **argv) {
    require(argc == 2, "one argument: the scratch directory", "");
    const std::filesystem::path root(argv[1]);
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    for (const Refused &refused : kRefused) {
        const auto path = root / refused.name;
        std::ofstream(path, std::ios::binary) << refused.start;
        std::filesystem::resize_file(path, refused.size);
        std::string reason;
        require(!benefactor::platform::identify_disk(path, reason), "accepted", refused.name);
        require(reason.starts_with(refused.name), "does not name the file", reason);
        require(reason.find(refused.says) != std::string::npos, "does not say what it is", reason);
        require(reason.find("Needed: ") != std::string::npos, "does not say what is needed",
                reason);
    }
    std::string reason;
    require(!benefactor::platform::identify_disk(root, reason) && !reason.empty(),
            "a folder is refused", reason);
    std::filesystem::remove_all(root);
    return 0;
}
