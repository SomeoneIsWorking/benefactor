#include "port/save_import.h"

#include <array>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

namespace {

constexpr const char *kProgress = "{\"completed\": [1, 2]}";

void write(const fs::path &file, const std::string &text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

std::string read(const fs::path &file) {
    std::ifstream stream(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}

} // namespace

int main(int argc, char **argv) {
    assert(argc == 2);
    const fs::path root(argv[1]);
    fs::remove_all(root);
    const fs::path to = root / "launcher", own = root / "own", old = root / "old",
                   other = root / "other";
    const std::array<fs::path, 4> from{root / "absent", other, own, old};
    std::string error;

    /* Another program's files are not ours. */
    write(other / "profile.json", "{\"name\": \"somebody\"}");
    write(other / "states" / "notes.txt", "text");
    assert(benefactor::saves::import(to, from, error).empty() && error.empty());
    assert(!fs::exists(to / "profile.json"));

    /* The first folder with saves is copied whole; the settings the launcher wrote stay. */
    write(own / "profile.json", kProgress);
    write(own / "benefactor.json", "own settings");
    write(own / "states" / "quick.state", "quick");
    write(own / "states" / "slot-3.state", "three");
    write(old / "profile.json", "{\"completed\": [9]}");
    write(to / "benefactor.json", "launcher settings");
    /* Left by a copy that was interrupted: started over. */
    write(to / "saves-copying" / "profile.json", "{\"completed\": [");
    assert(benefactor::saves::import(to, from, error) == own && error.empty());
    assert(read(to / "profile.json") == kProgress);
    assert(read(to / "states" / "quick.state") == "quick");
    assert(read(to / "states" / "slot-3.state") == "three");
    assert(read(to / "benefactor.json") == "launcher settings");
    assert(read(own / "profile.json") == kProgress && fs::exists(own / "states" / "quick.state"));
    assert(!fs::exists(to / "saves-copying") && !fs::exists(to / "saves-copied"));

    /* A folder with saves is left as it is. */
    write(own / "profile.json", "{\"completed\": [1, 2, 3]}");
    assert(benefactor::saves::import(to, from, error).empty());
    assert(read(to / "profile.json") == kProgress);

    /* A whole copy, interrupted while it was put in place: finished, nothing replaced. */
    fs::remove(to / "states" / "slot-3.state");
    write(to / "saves-copied" / "profile.json", "{\"completed\": [7]}");
    write(to / "saves-copied" / "states" / "slot-3.state", "three");
    assert(benefactor::saves::import(to, from, error).empty() && error.empty());
    assert(read(to / "profile.json") == kProgress);
    assert(read(to / "states" / "slot-3.state") == "three");
    assert(!fs::exists(to / "saves-copied"));

    /* Older saves alone, settings included. */
    fs::remove_all(to);
    fs::remove_all(own);
    write(old / "benefactor.json", "old settings");
    assert(benefactor::saves::import(to, from, error) == old);
    assert(read(to / "benefactor.json") == "old settings");
    fs::remove_all(root);
}
