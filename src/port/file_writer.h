/* file_writer.h — writes small files on a thread of its own, so the game never
 * stands still for the disk. */
#pragma once

#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace benefactor {

/* Whole files, the newest content for a path winning over one still waiting. A
 * file is replaced only once its new content is complete. The destructor writes
 * what is waiting. */
class FileWriter final {
  public:
    /* Told of each file after its attempt, on the writing thread. */
    using Report = std::function<void(const std::filesystem::path &, bool written)>;

    explicit FileWriter(Report report);
    ~FileWriter();
    FileWriter(const FileWriter &) = delete;
    FileWriter &operator=(const FileWriter &) = delete;
    FileWriter(FileWriter &&) = delete;
    FileWriter &operator=(FileWriter &&) = delete;

    void write(const std::filesystem::path &path, std::string content);

    /* Returns once everything given so far is written. */
    void flush();

    /* The same write, here and now. */
    [[nodiscard]] static bool replace(const std::filesystem::path &path,
                                      const std::string &content);

  private:
    void run();

    Report report_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::map<std::filesystem::path, std::string> waiting_;
    bool writing_{};
    bool closing_{};
    std::thread thread_;
};

} // namespace benefactor
