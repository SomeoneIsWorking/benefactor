#include "port/file_writer.h"

#include <fstream>
#include <system_error>
#include <utility>

namespace benefactor {

FileWriter::FileWriter(Report report) : report_(std::move(report)) {
}

FileWriter::~FileWriter() {
    {
        const std::lock_guard lock(mutex_);
        closing_ = true;
    }
    changed_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
}

void FileWriter::write(const std::filesystem::path &path, std::string content) {
    {
        const std::lock_guard lock(mutex_);
        waiting_.insert_or_assign(path, std::move(content));
        if (!thread_.joinable()) {
            thread_ = std::thread([this] {
                run();
            });
        }
    }
    changed_.notify_all();
}

void FileWriter::flush() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] {
        return waiting_.empty() && !writing_;
    });
}

bool FileWriter::replace(const std::filesystem::path &path, const std::string &content) {
    std::error_code error;
    /* A link to the file stays a link. */
    auto target = std::filesystem::weakly_canonical(path, error);
    if (error) {
        target = path;
    }
    auto partial = target;
    partial += ".part";
    std::ofstream file(partial, std::ios::binary | std::ios::trunc);
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    file.close();
    if (!file) {
        std::filesystem::remove(partial, error);
        return false;
    }
    std::filesystem::rename(partial, target, error);
    return !error;
}

void FileWriter::run() {
    std::unique_lock lock(mutex_);
    while (true) {
        changed_.wait(lock, [this] {
            return closing_ || !waiting_.empty();
        });
        if (waiting_.empty()) {
            return;
        }
        const auto next = waiting_.extract(waiting_.begin());
        writing_ = true;
        lock.unlock();
        const bool written = replace(next.key(), next.mapped());
        report_(next.key(), written);
        lock.lock();
        writing_ = false;
        changed_.notify_all();
    }
}

} // namespace benefactor
