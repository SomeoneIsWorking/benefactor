#include "port/state_file.h"

#include "port/lockstep_digest.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <ctime>
#include <fstream>

namespace benefactor::state {
namespace {

constexpr std::uint32_t kMagic = 0x42454E53U; /* 'BENS' */
constexpr std::uint32_t kVersion = 9;
constexpr std::uint32_t kPictureMax = 2048;
constexpr std::uint64_t kPatchMax = 64U * 1024U * 1024U;

/* Then the picture as RGB565, then the patch that makes the image from zeroes. */
struct Header {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t layout;
    std::uint32_t image_size;
    std::uint32_t picture_width;
    std::uint32_t picture_height;
    std::int64_t saved_at;
    std::uint64_t patch_size;
    std::uint64_t patch_hash;
    std::array<char, 64> title;
};

std::uint16_t pack(std::uint32_t rgb) {
    return static_cast<std::uint16_t>(((rgb >> 8U) & 0xF800U) | ((rgb >> 5U) & 0x07E0U) |
                                      ((rgb >> 3U) & 0x001FU));
}

std::uint32_t unpack(std::uint16_t pixel) {
    const std::uint32_t r = (pixel >> 11U) & 31U;
    const std::uint32_t g = (pixel >> 5U) & 63U;
    const std::uint32_t b = pixel & 31U;
    return (((r << 3U) | (r >> 2U)) << 16U) | (((g << 2U) | (g >> 4U)) << 8U) |
           ((b << 3U) | (b >> 2U));
}

template <typename T> bool read_into(std::ifstream &file, T *data, std::size_t count) {
    return static_cast<bool>(
        file.read(reinterpret_cast<char *>(data), static_cast<std::streamsize>(count * sizeof(T))));
}

template <typename T> void write_from(std::ofstream &file, const T *data, std::size_t count) {
    file.write(reinterpret_cast<const char *>(data),
               static_cast<std::streamsize>(count * sizeof(T)));
}

bool read_header(std::ifstream &file, Header &header) {
    return read_into(file, &header, 1) && header.magic == kMagic && header.version == kVersion &&
           header.picture_width <= kPictureMax && header.picture_height <= kPictureMax &&
           header.patch_size <= kPatchMax;
}

bool fits(const Header &header) {
    return header.layout == layout() && header.image_size == image_size();
}

} // namespace

bool write_file(const std::filesystem::path &path, const std::string &title,
                const Picture &picture) {
    Bytes head;
    capture_head(head);
    const auto memory = live_memory();
    Bytes patch;
    append_patch(patch, 0, {}, memory);
    append_patch(patch, memory.size(), {}, head);

    Header header{};
    header.magic = kMagic;
    header.version = kVersion;
    header.layout = layout();
    header.image_size = static_cast<std::uint32_t>(image_size());
    header.picture_width = static_cast<std::uint32_t>(picture.width);
    header.picture_height = static_cast<std::uint32_t>(picture.height);
    header.saved_at = static_cast<std::int64_t>(std::time(nullptr));
    header.patch_size = patch.size();
    header.patch_hash = lockstep_hash(patch.data(), patch.size());
    title.copy(header.title.data(), header.title.size() - 1);

    std::vector<std::uint16_t> pixels(picture.pixels.size());
    std::transform(picture.pixels.begin(), picture.pixels.end(), pixels.begin(), pack);

    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    auto partial = path;
    partial += ".part";
    {
        std::ofstream file(partial, std::ios::binary | std::ios::trunc);
        write_from(file, &header, 1);
        write_from(file, pixels.data(), pixels.size());
        write_from(file, patch.data(), patch.size());
        file.close();
        if (!file) {
            std::filesystem::remove(partial, error);
            return false;
        }
    }
    std::filesystem::rename(partial, path, error);
    return !error;
}

std::optional<Label> read_label(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    Header header{};
    if (!read_header(file, header)) {
        return std::nullopt;
    }
    std::vector<std::uint16_t> pixels(std::size_t{header.picture_width} * header.picture_height);
    if (!read_into(file, pixels.data(), pixels.size())) {
        return std::nullopt;
    }
    Label label;
    header.title.back() = '\0';
    label.title = header.title.data();
    label.saved_at = header.saved_at;
    label.loadable = fits(header);
    label.picture.width = static_cast<int>(header.picture_width);
    label.picture.height = static_cast<int>(header.picture_height);
    label.picture.pixels.resize(pixels.size());
    std::transform(pixels.begin(), pixels.end(), label.picture.pixels.begin(), unpack);
    return label;
}

Bytes read_image(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    Header header{};
    if (!read_header(file, header) || !fits(header)) {
        return {};
    }
    file.seekg(static_cast<std::streamoff>(std::size_t{header.picture_width} *
                                           header.picture_height * sizeof(std::uint16_t)),
               std::ios::cur);
    Bytes patch(header.patch_size);
    if (!read_into(file, patch.data(), patch.size()) ||
        lockstep_hash(patch.data(), patch.size()) != header.patch_hash) {
        return {};
    }
    Bytes image(header.image_size);
    if (!apply_patch(patch, image)) {
        return {};
    }
    return image;
}

} // namespace benefactor::state
