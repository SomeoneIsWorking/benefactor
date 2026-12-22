// Disks kept as raw tracks give back the image they were made from. The test
// writes made-up images, one like the game's first disk and one like the other
// two, as each container. Given real images after the scratch directory, it does
// the same with those and leaves the containers there.
#include "platform/raw_disk.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr std::size_t kTracks = 160;
constexpr std::size_t kTrackBytes = 6272;

void require(bool condition, std::string_view what, std::string_view detail = {}) {
    if (!condition) {
        std::cerr << "FAIL raw disk: " << what << ' ' << detail << '\n';
        std::exit(1);
    }
}

void put(Bytes &out, std::uint32_t value, unsigned size) {
    for (unsigned byte = size; byte-- > 0;) {
        out.push_back(static_cast<std::uint8_t>(value >> (8U * byte)));
    }
}

std::uint32_t get(const Bytes &in, std::size_t at) {
    return (std::uint32_t{in[at]} << 24U) | (std::uint32_t{in[at + 1]} << 16U) |
           (std::uint32_t{in[at + 2]} << 8U) | in[at + 3];
}

// The data bits of a long, odd ones first: what the disk holds between clock bits.
std::uint32_t half(std::uint32_t value, bool odd) {
    std::uint32_t bits = 0;
    for (unsigned bit = 0; bit < 16; ++bit) {
        bits |= ((value >> (2 * bit + (odd ? 1U : 0U))) & 1U) << bit;
    }
    return bits;
}

void put_long(Bytes &data, std::uint32_t value) {
    put(data, half(value, true), 2);
    put(data, half(value, false), 2);
}

// One block of a track: what follows its two sync words, clock bits left out.
using Blocks = std::vector<Bytes>;

Blocks game_track(const Bytes &image, std::size_t number) {
    Bytes data;
    const std::uint32_t header = static_cast<std::uint32_t>(number << 16U) | kTrackBytes;
    put_long(data, header);
    put_long(data, ~header);
    std::uint32_t sum = 0;
    for (std::size_t at = 0; at < kTrackBytes; at += 4) {
        const std::uint32_t value = get(image, number * kTrackBytes + at);
        sum += value;
        put_long(data, value);
    }
    put_long(data, ~sum);
    return {data};
}

Blocks dos_track(const Bytes &image) {
    Blocks blocks;
    for (std::uint32_t sector = 0; sector < 11; ++sector) {
        Bytes data;
        put_long(data, 0xFF000000U | (sector << 8U) | (11 - sector));
        data.resize(data.size() + 16);
        put_long(data, 0); // the header's checksum, which the reader does not need
        std::uint32_t sum = 0;
        Bytes odd;
        Bytes even;
        for (std::size_t at = 0; at < 512; at += 4) {
            const std::uint32_t value = get(image, std::size_t{sector} * 512 + at);
            sum ^= ((value >> 1U) ^ value) & 0x55555555U;
            put(odd, half(value, true), 2);
            put(even, half(value, false), 2);
        }
        put_long(data, sum);
        data.insert(data.end(), odd.begin(), odd.end());
        data.insert(data.end(), even.begin(), even.end());
        blocks.push_back(data);
    }
    return blocks;
}

Blocks track_blocks(const Bytes &image, std::size_t number, bool dos) {
    return number == 0 && dos ? dos_track(image) : game_track(image, number);
}

Bytes as_ipf(const Bytes &image, bool dos, bool counts_bits) {
    Bytes file;
    const auto record = [&](std::string_view name, const Bytes &body) {
        file.insert(file.end(), name.begin(), name.end());
        put(file, static_cast<std::uint32_t>(12 + body.size()), 4);
        put(file, 0, 4);
        file.insert(file.end(), body.begin(), body.end());
    };
    record("CAPS", {});
    Bytes info;
    put(info, 1, 4);
    put(info, counts_bits ? 2 : 1, 4);
    info.resize(84);
    record("INFO", info);
    for (std::uint32_t number = 0; number < kTracks; ++number) {
        Bytes body;
        put(body, number / 2, 4);
        put(body, number % 2, 4);
        body.resize(40);
        put(body, static_cast<std::uint32_t>(track_blocks(image, number, dos).size()), 4);
        put(body, 0, 4);
        put(body, 0, 4);
        put(body, number + 1, 4);
        body.resize(68);
        record("IMGE", body);
    }
    for (std::uint32_t number = 0; number < kTracks; ++number) {
        const Blocks blocks = track_blocks(image, number, dos);
        Bytes table;
        Bytes streams;
        for (const Bytes &block : blocks) {
            const auto bits = static_cast<std::uint32_t>(32 + block.size() * 16);
            put(table, bits, 4);
            put(table, 400, 4); // gap
            table.resize(table.size() + 12);
            put(table, counts_bits ? 4 : 0, 4);
            put(table, 0, 4);
            put(table, static_cast<std::uint32_t>(blocks.size() * 32 + streams.size()), 4);
            put(streams, 0x21, 1);
            put(streams, counts_bits ? 32 : 4, 1);
            put(streams, 0x44894489, 4);
            put(streams, 0x62, 1);
            put(streams, static_cast<std::uint32_t>(block.size() * (counts_bits ? 8 : 1)), 3);
            streams.insert(streams.end(), block.begin(), block.end());
            streams.push_back(0);
        }
        table.insert(table.end(), streams.begin(), streams.end());
        Bytes body;
        put(body, static_cast<std::uint32_t>(table.size()), 4);
        put(body, static_cast<std::uint32_t>(table.size() * 8), 4);
        put(body, 0, 4);
        put(body, number + 1, 4);
        record("DATA", body);
        file.insert(file.end(), table.begin(), table.end());
    }
    return file;
}

// The track's bits starting in the middle of a block, as a real dump may.
Bytes raw_track(const Blocks &blocks) {
    Bytes bits;
    const auto push = [&](std::uint32_t value, unsigned count) {
        for (unsigned bit = count; bit-- > 0;) {
            bits.push_back((value >> bit) & 1U);
        }
    };
    for (const Bytes &block : blocks) {
        push(0x44894489, 32);
        for (const std::uint8_t byte : block) {
            for (unsigned bit = 8; bit-- > 0;) {
                const std::uint8_t value =
                    static_cast<std::uint8_t>((std::uint32_t{byte} >> bit) & 1U);
                bits.push_back(value == 0 && bits.back() == 0 ? 1 : 0);
                bits.push_back(value);
            }
        }
        push(0xAAAA, 16);
    }
    std::rotate(bits.begin(), bits.begin() + 5003, bits.end());
    Bytes packed(bits.size() / 8);
    for (std::size_t at = 0; at < packed.size() * 8; ++at) {
        packed[at / 8] =
            static_cast<std::uint8_t>((std::uint32_t{packed[at / 8]} << 1U) | bits[at]);
    }
    return packed;
}

Bytes as_extended_adf(const Bytes &image, bool dos) {
    Bytes file;
    for (const char letter : std::string_view{"UAE-1ADF"}) {
        file.push_back(static_cast<std::uint8_t>(letter));
    }
    put(file, 0, 2);
    put(file, kTracks, 2);
    Bytes tracks;
    for (std::size_t number = 0; number < kTracks; ++number) {
        const bool plain = number == 0 && dos;
        const Bytes track = plain ? Bytes(image.begin(), image.begin() + 5632)
                                  : raw_track(track_blocks(image, number, dos));
        put(file, plain ? 0 : 1, 4);
        put(file, static_cast<std::uint32_t>(track.size()), 4);
        put(file, static_cast<std::uint32_t>(track.size() * 8), 4);
        tracks.insert(tracks.end(), track.begin(), track.end());
    }
    file.insert(file.end(), tracks.begin(), tracks.end());
    return file;
}

void check(const Bytes &image, bool dos, const std::string &name,
           const std::filesystem::path &keep = {}) {
    const std::array<std::pair<std::string, Bytes>, 3> files = {{
        {name + " as ipf", as_ipf(image, dos, false)},
        {name + " as newer ipf", as_ipf(image, dos, true)},
        {name + " as extended adf", as_extended_adf(image, dos)},
    }};
    for (const auto &[what, file] : files) {
        if (!keep.empty()) {
            std::ofstream(keep / what, std::ios::binary)
                .write(reinterpret_cast<const char *>(file.data()),
                       static_cast<std::streamsize>(file.size()));
        }
        std::string reason;
        require(benefactor::platform::is_raw_disk(file), what, "is not recognised");
        const auto read = benefactor::platform::image_from_raw_disk(file, reason);
        require(read.has_value(), what, reason);
        require(read.value_or(Bytes{}) == image, what, "gives other contents");
        Bytes cut(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(file.size() / 2));
        require(!benefactor::platform::image_from_raw_disk(cut, reason) && !reason.empty(), what,
                "cut in half is accepted");
        Bytes spoiled = file;
        spoiled[file.size() - 3000] ^= 0x3FU;
        require(!benefactor::platform::image_from_raw_disk(spoiled, reason), what,
                "with a wrong byte is accepted");
        require(reason.find("track 159") != std::string::npos, what, reason);
    }
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape)
int main(int argc, char **argv) {
    Bytes image(kTracks * kTrackBytes);
    std::uint32_t state = 1;
    for (std::uint8_t &byte : image) {
        state = state * 1103515245U + 12345U;
        byte = static_cast<std::uint8_t>(state >> 16U);
    }
    check(image, false, "a disk");
    std::fill(image.begin() + 5632, image.begin() + kTrackBytes, std::uint8_t{0});
    check(image, true, "a first disk");
    for (int at = 2; at < argc; ++at) {
        const std::filesystem::path real = argv[at];
        std::ifstream file(real, std::ios::binary);
        check(Bytes(std::istreambuf_iterator<char>(file), {}), at == 2, real.filename().string(),
              argv[1]);
    }
    return 0;
}
