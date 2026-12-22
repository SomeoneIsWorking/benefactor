/* raw_disk.cpp — see raw_disk.h.
 *
 * Track format, from the imager's source in WHDLoad's Benefactor package: after
 * the sync word, a long with the track number and the length, the same long
 * inverted, the data, and the inverted sum of the data's longs. Every long is
 * stored as its odd bits, then its even bits. Track 0 of the first disk is an
 * ordinary AmigaDOS track instead.
 *
 * IPF layout, from ipfinfo/ipf.txt in Keir Fraser's public-domain
 * Disk-Utilities. */
#include "platform/raw_disk.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace benefactor::platform {
namespace {

using Bytes = std::span<const std::uint8_t>;

constexpr std::size_t kTracks = 160;
constexpr std::size_t kTrackBytes = 6272;
constexpr std::uint16_t kSync = 0x4489;
constexpr std::uint32_t kDataBits = 0x55555555U;
constexpr std::size_t kDosSectors = 11;
constexpr std::size_t kDosSectorBytes = 512;
// No floppy track is longer; a container that says otherwise is damaged.
constexpr std::size_t kMaxTrackBits = 262144;

/* One track's bits as they lie on the disk, which has no beginning: reading
 * past the end goes on at the start. */
class TrackBits {
  public:
    void push(bool bit) {
        bits_.push_back(bit ? 1U : 0U);
    }
    void push_raw(Bytes bytes, std::size_t count) {
        for (std::size_t at = 0; at < count && at / 8 < bytes.size(); ++at) {
            push(((std::uint32_t{bytes[at / 8]} >> (7U - at % 8)) & 1U) != 0);
        }
    }
    /* MFM: a clock bit goes before each data bit, set only between two zeros. */
    void push_mfm(Bytes bytes, std::size_t count) {
        for (std::size_t at = 0; at < count && at / 8 < bytes.size(); ++at) {
            const bool bit = ((std::uint32_t{bytes[at / 8]} >> (7U - at % 8)) & 1U) != 0;
            const bool before = !bits_.empty() && bits_.back() != 0;
            push(!bit && !before);
            push(bit);
        }
    }
    void push_gap(std::size_t count) {
        bits_.resize(bits_.size() + count, 0);
    }
    [[nodiscard]] std::size_t size() const {
        return bits_.size();
    }
    [[nodiscard]] std::uint32_t read(std::size_t at, unsigned count) const {
        std::uint32_t value = 0;
        for (unsigned bit = 0; bit < count; ++bit) {
            value = (value << 1U) | bits_[(at + bit) % bits_.size()];
        }
        return value;
    }

  private:
    std::vector<std::uint8_t> bits_;
};

/* A long stored as its odd bits and its even bits, `apart` bits from each other. */
std::uint32_t read_long(const TrackBits &track, std::size_t at, std::size_t apart = 32) {
    return ((track.read(at, 32) & kDataBits) << 1U) | (track.read(at + apart, 32) & kDataBits);
}

void store_long(std::span<std::uint8_t> out, std::size_t at, std::uint32_t value) {
    for (std::size_t byte = 0; byte < 4; ++byte) {
        out[at + byte] = static_cast<std::uint8_t>(value >> (24U - 8U * byte));
    }
}

/* Every place the data after a run of sync words starts. */
std::vector<std::size_t> after_syncs(const TrackBits &track) {
    std::vector<std::size_t> starts;
    std::uint32_t window = 0;
    if (track.size() < 1024) {
        return starts;
    }
    // Sixteen bits of overlap find a sync word that crosses the end.
    for (std::size_t at = 0; at < track.size() + 16; ++at) {
        window = ((window << 1U) | track.read(at, 1)) & 0xFFFFU;
        if (at >= 15 && window == kSync && track.read(at + 1, 16) != kSync) {
            starts.push_back(at + 1);
        }
    }
    return starts;
}

bool decode_game_track(const TrackBits &track, std::size_t at, std::size_t number,
                       std::span<std::uint8_t> out) {
    const std::uint32_t header = read_long(track, at);
    if (read_long(track, at + 64) != ~header || (header & 0xFFFFU) != kTrackBytes ||
        ((header >> 16U) & 0xFFU) != number) {
        return false;
    }
    std::uint32_t sum = 0;
    std::size_t from = at + 128;
    for (std::size_t byte = 0; byte < kTrackBytes; byte += 4, from += 64) {
        const std::uint32_t value = read_long(track, from);
        sum += value;
        store_long(out, byte, value);
    }
    return read_long(track, from) == ~sum;
}

/* One AmigaDOS sector: header, label, two checksums, data. Its number, or nothing. */
std::optional<std::size_t> decode_dos_sector(const TrackBits &track, std::size_t at,
                                             std::span<std::uint8_t> out) {
    const std::uint32_t header = read_long(track, at);
    const std::size_t sector = (header >> 8U) & 0xFFU;
    if (header >> 24U != 0xFFU || ((header >> 16U) & 0xFFU) != 0 || sector >= kDosSectors) {
        return std::nullopt;
    }
    constexpr std::size_t kLabelBits = 256;
    constexpr std::size_t kHalf = kDosSectorBytes * 8;
    const std::size_t sums = at + 64 + kLabelBits;
    const std::size_t data = sums + 128;
    std::uint32_t sum = 0;
    for (std::size_t bit = 0; bit < 2 * kHalf; bit += 32) {
        sum ^= track.read(data + bit, 32) & kDataBits;
    }
    if (read_long(track, sums + 64) != sum) {
        return std::nullopt;
    }
    for (std::size_t byte = 0; byte < kDosSectorBytes; byte += 4) {
        store_long(out, sector * kDosSectorBytes + byte, read_long(track, data + byte * 8, kHalf));
    }
    return sector;
}

bool decode_dos_track(const TrackBits &track, const std::vector<std::size_t> &starts,
                      std::span<std::uint8_t> out) {
    std::array<bool, kDosSectors> have{};
    for (const std::size_t at : starts) {
        if (const auto sector = decode_dos_sector(track, at, out)) {
            have[*sector] = true;
        }
    }
    return std::ranges::all_of(have, [](bool sector) {
        return sector;
    });
}

/* Decode one track into its place in the image. */
bool decode_track(const TrackBits &track, std::size_t number, std::span<std::uint8_t> out) {
    const std::vector<std::size_t> starts = after_syncs(track);
    if (std::ranges::any_of(starts, [&](std::size_t at) {
            return decode_game_track(track, at, number, out);
        })) {
        return true;
    }
    std::ranges::fill(out, std::uint8_t{0});
    return number == 0 && decode_dos_track(track, starts, out);
}

/* Big-endian reads that a short or damaged file cannot run out of. */
class Reader {
  public:
    explicit Reader(Bytes bytes) : bytes_(bytes) {
    }
    [[nodiscard]] bool good() const {
        return good_;
    }
    [[nodiscard]] std::size_t left() const {
        return bytes_.size();
    }
    std::uint32_t number(std::size_t size) {
        std::uint32_t value = 0;
        for (const std::uint8_t byte : take(size)) {
            value = (value << 8U) | byte;
        }
        return value;
    }
    Bytes take(std::size_t size) {
        if (size > bytes_.size()) {
            good_ = false;
            bytes_ = {};
            return {};
        }
        const Bytes taken = bytes_.first(size);
        bytes_ = bytes_.subspan(size);
        return taken;
    }

  private:
    Bytes bytes_;
    bool good_ = true;
};

using Tracks = std::vector<TrackBits>;

/* Append one IPF block's data stream: chunks of sync, data, gap or raw bits. */
bool append_stream(Bytes stream, bool in_bits, TrackBits &track) {
    enum Kind : std::uint8_t { End, Sync, Data, Gap, Raw, Weak };
    Reader reader(stream);
    while (reader.good() && reader.left() != 0) {
        const std::uint32_t head = reader.number(1);
        const std::uint32_t kind = head & 0x1FU;
        if (head == End) {
            return true;
        }
        const std::size_t length = reader.number(head >> 5U);
        if (length > kMaxTrackBits) {
            return false;
        }
        const std::size_t bits = in_bits ? length : length * 8;
        if (kind == Weak) {
            // Weak bits read differently each time and carry no bytes.
            track.push_gap(bits * 2);
            continue;
        }
        const Bytes bytes = reader.take((bits + 7) / 8);
        if (kind == Sync || kind == Raw) {
            track.push_raw(bytes, bits);
        } else if (kind == Data || kind == Gap) {
            track.push_mfm(bytes, bits);
        } else {
            return false;
        }
        if (track.size() > kMaxTrackBits) {
            return false;
        }
    }
    return reader.good();
}

struct IpfTrack {
    std::size_t number;
    std::uint32_t blocks;
    std::uint32_t key;
};

/* A track's blocks: descriptors of 32 bytes, then the streams they point to. */
bool append_blocks(Bytes data, std::uint32_t blocks, bool counts_bits, TrackBits &track) {
    Reader reader(data);
    for (std::uint32_t block = 0; block < blocks; ++block) {
        reader.number(4); // the block's length, which the stream gives too
        const std::size_t gap_bits = reader.number(4);
        reader.take(12);
        const std::uint32_t flags = reader.number(4);
        reader.number(4);
        const std::size_t offset = reader.number(4);
        if (!reader.good() || offset > data.size() || gap_bits > kMaxTrackBits) {
            return false;
        }
        const bool in_bits = counts_bits && (flags & 4U) != 0;
        if (offset != 0 && !append_stream(data.subspan(offset), in_bits, track)) {
            return false;
        }
        track.push_gap(gap_bits);
    }
    return true;
}

bool read_ipf(Bytes file, Tracks &tracks) {
    constexpr std::size_t kHeaderBytes = 12;
    Reader reader(file);
    std::vector<IpfTrack> listed;
    bool counts_bits = false;
    while (reader.left() >= kHeaderBytes) {
        const Bytes id = reader.take(4);
        const std::string_view name(reinterpret_cast<const char *>(id.data()), id.size());
        const std::size_t length = reader.number(4);
        reader.number(4); // checksum: the image's own contents are checked instead
        if (length < kHeaderBytes) {
            return false;
        }
        Reader record(reader.take(length - kHeaderBytes));
        if (name == "INFO") {
            record.number(4);
            counts_bits = record.number(4) == 2; // the encoder: 1 is the older one
        } else if (name == "IMGE") {
            const std::size_t cylinder = record.number(4);
            const std::size_t head = record.number(4);
            record.take(32);
            const std::uint32_t blocks = record.number(4);
            record.take(8);
            listed.push_back({cylinder * 2 + head, blocks, record.number(4)});
        } else if (name == "DATA") {
            const std::size_t size = record.number(4);
            record.take(8);
            const std::uint32_t key = record.number(4);
            const Bytes data = reader.take(size);
            const auto track = std::ranges::find(listed, key, &IpfTrack::key);
            if (track != listed.end() && track->number < tracks.size() &&
                !append_blocks(data, track->blocks, counts_bits, tracks[track->number])) {
                return false;
            }
        }
        if (!record.good() || !reader.good()) {
            return false;
        }
    }
    return true;
}

/* An extended ADF: a table of tracks, then each track's bytes, either raw bits
 * or eleven decoded AmigaDOS sectors, which go straight into the image. */
bool read_extended_adf(Bytes file, Tracks &tracks, std::vector<std::uint8_t> &image,
                       std::vector<bool> &decoded) {
    struct Entry {
        std::uint32_t sync;
        bool raw;
        std::size_t bytes;
        std::size_t bits;
    };
    Reader reader(file);
    const Bytes signature = reader.take(8);
    const bool newer = signature.size() == 8 && signature[4] == '1';
    std::size_t count = kTracks;
    if (newer) {
        reader.number(2);
        count = reader.number(2);
    }
    std::vector<Entry> entries(count);
    for (Entry &entry : entries) {
        if (newer) {
            reader.number(2);
            entry.sync = 0;
            entry.raw = reader.number(2) != 0;
            entry.bytes = reader.number(4);
            entry.bits = reader.number(4);
        } else {
            entry.sync = reader.number(2);
            entry.raw = entry.sync != 0;
            entry.bytes = reader.number(2);
            entry.bits = entry.bytes * 8;
        }
    }
    for (std::size_t number = 0; number < std::min(count, kTracks); ++number) {
        const Entry &entry = entries[number];
        const Bytes bytes = reader.take(entry.bytes);
        if (!reader.good() || entry.bits > kMaxTrackBits) {
            return false;
        }
        if (entry.raw) {
            if (entry.sync != 0) {
                // The older kind leaves out the sync word each track starts with.
                const std::array<std::uint8_t, 2> sync = {
                    static_cast<std::uint8_t>(entry.sync >> 8U),
                    static_cast<std::uint8_t>(entry.sync & 0xFFU)};
                tracks[number].push_raw(sync, 16);
            }
            tracks[number].push_raw(bytes, entry.bits);
        } else if (number == 0 && bytes.size() >= kDosSectors * kDosSectorBytes) {
            std::ranges::copy(bytes.first(kDosSectors * kDosSectorBytes), image.begin());
            decoded[number] = true;
        }
    }
    return true;
}

bool starts_with(Bytes file, std::string_view magic) {
    return file.size() >= magic.size() &&
           std::ranges::equal(file.first(magic.size()), magic, {}, [](std::uint8_t byte) {
               return static_cast<char>(byte);
           });
}

} // namespace

bool is_raw_disk(std::span<const std::uint8_t> file) {
    return starts_with(file, "CAPS") || starts_with(file, "UAE-1ADF") ||
           starts_with(file, "UAE--ADF");
}

std::optional<std::vector<std::uint8_t>> image_from_raw_disk(std::span<const std::uint8_t> file,
                                                             std::string &reason) {
    Tracks tracks(kTracks);
    std::vector<std::uint8_t> image(kTracks * kTrackBytes);
    std::vector<bool> decoded(kTracks);
    const bool readable = starts_with(file, "CAPS")
                              ? read_ipf(file, tracks)
                              : read_extended_adf(file, tracks, image, decoded);
    if (!readable) {
        reason = "the file is damaged or cut short";
        return std::nullopt;
    }
    for (std::size_t number = 0; number < kTracks; ++number) {
        const auto out = std::span(image).subspan(number * kTrackBytes, kTrackBytes);
        if (!decoded[number] && !decode_track(tracks[number], number, out)) {
            reason = "track " + std::to_string(number) + " is not in this game's format";
            return std::nullopt;
        }
    }
    return image;
}

} // namespace benefactor::platform
