#include "port/save_import.h"

#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace benefactor::saves {
namespace {

constexpr std::string_view kProgress = "profile.json";
constexpr std::string_view kSettings = "benefactor.json";
constexpr std::string_view kStates = "states";
constexpr std::string_view kStateSuffix = ".state";
/* The copy is made under the first name and gets the second when it is whole. */
constexpr std::string_view kCopying = "saves-copying";
constexpr std::string_view kCopied = "saves-copied";

/* Other programs have a profile.json too, and an old folder may be anyone's. */
bool is_progress(const fs::path &file) {
    std::ifstream stream(file, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(stream)), {});
    return text.find("\"completed\"") != std::string::npos;
}

bool is_state(const fs::path &file) {
    const std::string name = file.filename().string();
    return file.extension() == kStateSuffix &&
           (name.starts_with("quick.") || name.starts_with("slot-"));
}

/* What there is to copy, as paths inside `folder`. */
std::vector<fs::path> saves_in(const fs::path &folder) {
    std::vector<fs::path> found;
    std::error_code problem;
    if (is_progress(folder / kProgress)) {
        found.emplace_back(kProgress);
    }
    fs::directory_iterator entry(folder / kStates, problem);
    for (; !problem && entry != fs::directory_iterator(); entry.increment(problem)) {
        if (is_state(entry->path())) {
            found.push_back(fs::path(kStates) / entry->path().filename());
        }
    }
    return found;
}

/* Moves a whole copy into place; what is there already stays. */
void settle(const fs::path &to) {
    const fs::path copied = to / kCopied;
    std::vector<fs::path> files = saves_in(copied);
    files.emplace_back(kSettings);
    for (const fs::path &file : files) {
        if (fs::exists(copied / file) && !fs::exists(to / file)) {
            fs::create_directories((to / file).parent_path());
            fs::rename(copied / file, to / file);
        }
    }
    fs::remove_all(copied);
}

} // namespace

bool present(const fs::path &folder) {
    return !saves_in(folder).empty();
}

fs::path import(const fs::path &to, std::span<const fs::path> from, std::string &error) {
    try {
        fs::remove_all(to / kCopying);
        if (fs::exists(to / kCopied)) {
            settle(to);
        }
        if (present(to)) {
            return {};
        }
        for (const fs::path &folder : from) {
            std::vector<fs::path> files = saves_in(folder);
            if (files.empty()) {
                continue;
            }
            if (fs::is_regular_file(folder / kSettings)) {
                files.emplace_back(kSettings);
            }
            const fs::path copying = to / kCopying;
            for (const fs::path &file : files) {
                fs::create_directories((copying / file).parent_path());
                fs::copy_file(folder / file, copying / file);
            }
            fs::rename(copying, to / kCopied);
            settle(to);
            return folder;
        }
    } catch (const fs::filesystem_error &problem) {
        error = problem.what();
    }
    return {};
}

} // namespace benefactor::saves
