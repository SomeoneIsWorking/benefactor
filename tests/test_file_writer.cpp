#include "port/file_writer.h"

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {

std::string content_of(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

void require(bool condition, const char *what) {
    if (!condition) {
        std::cerr << "failed: " << what << '\n';
        std::exit(1);
    }
}

} // namespace

int main(int argc, char **argv) {
    require(argc == 2, "usage: test_file_writer DIRECTORY");
    const std::filesystem::path directory(argv[1]);
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);

    std::atomic<int> written{};
    std::atomic<int> failed{};
    {
        benefactor::FileWriter writer([&](const std::filesystem::path &, bool good) {
            good ? ++written : ++failed;
        });
        for (int i = 0; i <= 500; i++) {
            writer.write(directory / "profile.json", std::to_string(i));
        }
        writer.write(directory / "settings.json", "settings");
        writer.write(directory / "missing" / "file.json", "nowhere");
        writer.flush();
        require(content_of(directory / "profile.json") == "500", "flush leaves nothing waiting");
        require(written + failed >= 3, "flush waits for every file");
        writer.flush();
    }
    require(content_of(directory / "profile.json") == "500", "the newest content is kept");
    require(content_of(directory / "settings.json") == "settings", "leaving writes what waits");
    require(written >= 2 && failed == 1, "each file is reported");
    require(!std::filesystem::exists(directory / "profile.json.part"), "no partial file is left");

    require(!benefactor::FileWriter::replace(directory / "missing" / "a", "x"),
            "a missing folder is a failure");
    require(benefactor::FileWriter::replace(directory / "profile.json", "now"), "replace");
    require(content_of(directory / "profile.json") == "now", "replaced at once");
    return 0;
}
