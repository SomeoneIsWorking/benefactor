// The player's files become the game's three disks, or a reason why not. The
// game's data is not in the repository, so what is checked here without it is
// that nothing else is taken for a disk. Given real files after the scratch
// directory, one archive or several disks, all together must make the set.
#include "platform/disk_forms.h"
#include "platform/disk_identity.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using benefactor::platform::DiskCollection;
using Bytes = std::vector<std::uint8_t>;

void require(bool condition, std::string_view what, std::string_view detail = {}) {
    if (!condition) {
        std::cerr << "FAIL disk forms: " << what << ' ' << detail << '\n';
        std::exit(1);
    }
}

Bytes noise(std::size_t size) {
    Bytes bytes(size);
    std::uint32_t state = 1;
    for (std::uint8_t &byte : bytes) {
        state = state * 1103515245U + 12345U;
        byte = static_cast<std::uint8_t>(state >> 16U);
    }
    return bytes;
}

void write(const std::filesystem::path &path, const Bytes &bytes) {
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
}

void check_real(const std::filesystem::path &root, char **files, int count) {
    DiskCollection disks;
    std::string reason;
    for (int at = 0; at < count; ++at) {
        const std::filesystem::path path = files[at];
        if (auto disk = benefactor::platform::read_disk(path, reason)) {
            disks.add(std::move(*disk));
        } else {
            const std::string failure = disks.add_archive(path, root / "unpacked");
            require(failure.empty(), path.string(), reason + " / " + failure);
        }
    }
    std::array<std::filesystem::path, 3> stored;
    const std::string missing = disks.store(root, stored);
    require(missing.empty(), "the real files do not make the set:", missing);
    require(benefactor::platform::validate_set(stored, reason), "the stored set", reason);
    std::cout << "the real files make the set\n";
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape)
int main(int argc, char **argv) {
    require(argc >= 2, "needs the scratch directory");
    const std::filesystem::path root(argv[1]);
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    std::string reason;

    for (const Bytes &adf :
         {Bytes(benefactor::platform::kAdfBytes), noise(benefactor::platform::kAdfBytes)}) {
        write(root / "other.adf", adf);
        require(!benefactor::platform::read_disk(root / "other.adf", reason),
                "another game's ADF is taken");
        require(reason.find("none of this game's data") != std::string::npos, "its reason", reason);
        benefactor::platform::AdfCopies copies;
        copies.add(adf);
        for (std::size_t disk = 0; disk < 3; ++disk) {
            require(copies.found(disk) == 0 && !copies.image(disk), "an image without its data");
        }
    }

    std::array<std::filesystem::path, 3> stored;
    require(DiskCollection().store(root, stored) == "Not found: Disk.1, Disk.2, Disk.3.",
            "what is missing from nothing");
    DiskCollection spoiled;
    write(root / "bad.zip", {'P', 'K', 3, 4, 0, 0, 0, 0});
    reason = spoiled.add_archive(root / "bad.zip", root / "unpacked");
    require(reason.starts_with("The ZIP could not be read"), "a broken ZIP:", reason);
    require(!std::filesystem::exists(root / "unpacked"), "the unpacked files stay");

    if (argc > 2) {
        check_real(root, argv + 2, argc - 2);
    }
    std::filesystem::remove_all(root);
    return 0;
}
