/* lha_archive.cpp — see lha_archive.h. */
#include "platform/lha_archive.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

namespace benefactor::platform {
namespace {

using Bytes = std::span<const std::uint8_t>;

/* Bits from the high end of each byte. Past the end it gives zeros and says so. */
class BitReader {
  public:
    explicit BitReader(Bytes bytes) : bytes_(bytes) {
    }
    std::uint32_t take(unsigned count) {
        std::uint32_t value = 0;
        for (unsigned bit = 0; bit < count; ++bit) {
            value = (value << 1U) | next();
        }
        return value;
    }
    std::uint32_t next() {
        if (at_ >= bytes_.size() * 8) {
            good_ = false;
            return 0;
        }
        const std::uint32_t bit = (std::uint32_t{bytes_[at_ / 8]} >> (7U - at_ % 8)) & 1U;
        ++at_;
        return bit;
    }
    [[nodiscard]] bool good() const {
        return good_;
    }

  private:
    Bytes bytes_;
    std::size_t at_ = 0;
    bool good_ = true;
};

/* A canonical prefix code, given as each symbol's length. */
class PrefixCode {
  public:
    /* Every read gives this symbol and takes no bits. */
    void set_single(std::uint32_t symbol) {
        single_ = symbol;
    }
    bool set_lengths(std::span<const std::uint8_t> lengths) {
        single_.reset();
        count_.fill(0);
        for (const std::uint8_t length : lengths) {
            if (length > kMaxLength) {
                return false;
            }
            count_[length] += 1;
        }
        count_[0] = 0;
        symbols_.clear();
        for (std::size_t length = 1; length <= kMaxLength; ++length) {
            for (std::size_t symbol = 0; symbol < lengths.size(); ++symbol) {
                if (lengths[symbol] == length) {
                    symbols_.push_back(static_cast<std::uint16_t>(symbol));
                }
            }
        }
        return !symbols_.empty();
    }
    std::optional<std::uint32_t> read(BitReader &bits) const {
        if (single_) {
            return single_;
        }
        std::uint32_t code = 0;
        std::uint32_t first = 0;
        std::size_t index = 0;
        for (std::size_t length = 1; length <= kMaxLength; ++length) {
            code |= bits.next();
            if (code < first + count_[length]) {
                return symbols_[index + code - first];
            }
            index += count_[length];
            first = (first + count_[length]) << 1U;
            code <<= 1U;
        }
        return std::nullopt;
    }

  private:
    static constexpr std::size_t kMaxLength = 16;
    std::array<std::uint32_t, kMaxLength + 1> count_{};
    std::vector<std::uint16_t> symbols_;
    std::optional<std::uint32_t> single_;
};

/* A length of 7 or more goes on in ones. */
std::optional<std::uint8_t> read_length(BitReader &bits) {
    std::uint32_t length = bits.take(3);
    if (length == 7) {
        while (bits.next() != 0) {
            if (++length > 16) {
                return std::nullopt;
            }
        }
    }
    return static_cast<std::uint8_t>(length);
}

/* The code for distances, and the one the literal code's lengths are written
 * in; that one (`has_skip`) may leave out symbols 3 to 5. */
bool read_small_code(BitReader &bits, unsigned count_bits, bool has_skip, PrefixCode &code) {
    const std::uint32_t count = bits.take(count_bits);
    if (count == 0) {
        code.set_single(bits.take(count_bits));
        return bits.good();
    }
    std::vector<std::uint8_t> lengths;
    while (lengths.size() < count) {
        const auto length = read_length(bits);
        if (!length || !bits.good()) {
            return false;
        }
        lengths.push_back(*length);
        if (has_skip && lengths.size() == 3) {
            lengths.resize(lengths.size() + bits.take(2), 0);
        }
    }
    return code.set_lengths(lengths);
}

bool read_literal_code(BitReader &bits, const PrefixCode &lengths_code, PrefixCode &code) {
    constexpr unsigned kCountBits = 9;
    const std::uint32_t count = bits.take(kCountBits);
    if (count == 0) {
        code.set_single(bits.take(kCountBits));
        return bits.good();
    }
    std::vector<std::uint8_t> lengths;
    while (lengths.size() < count) {
        const auto symbol = lengths_code.read(bits);
        if (!symbol || !bits.good()) {
            return false;
        }
        switch (*symbol) {
        case 0:
            lengths.push_back(0);
            break;
        case 1:
            lengths.resize(lengths.size() + 3 + bits.take(4), 0);
            break;
        case 2:
            lengths.resize(lengths.size() + 20 + bits.take(kCountBits), 0);
            break;
        default:
            lengths.push_back(static_cast<std::uint8_t>(*symbol - 2));
            break;
        }
    }
    return code.set_lengths(lengths);
}

/* -lh5-, -lh6- and -lh7- differ in how far back a copy may reach. */
bool unpack(Bytes packed, unsigned distance_count_bits, std::vector<std::uint8_t> &out,
            std::size_t size) {
    BitReader bits(packed);
    PrefixCode literals;
    PrefixCode distances;
    std::uint32_t left_in_block = 0;
    out.clear();
    out.reserve(size);
    while (out.size() < size) {
        if (left_in_block == 0) {
            left_in_block = bits.take(16);
            PrefixCode lengths_code;
            if (left_in_block == 0 || !read_small_code(bits, 5, true, lengths_code) ||
                !read_literal_code(bits, lengths_code, literals) ||
                !read_small_code(bits, distance_count_bits, false, distances)) {
                return false;
            }
        }
        --left_in_block;
        const auto symbol = literals.read(bits);
        if (!symbol || !bits.good()) {
            return false;
        }
        if (*symbol < 256) {
            out.push_back(static_cast<std::uint8_t>(*symbol));
            continue;
        }
        const std::size_t length = *symbol - 256 + 3;
        const auto width = distances.read(bits);
        if (!width || *width > 16) {
            return false;
        }
        const std::size_t back =
            1 + (*width == 0 ? 0U : (1U << (*width - 1U)) + bits.take(*width - 1U));
        // Before the start lie spaces, which packers do use.
        for (std::size_t copied = 0; copied < length && out.size() < size; ++copied) {
            out.push_back(back <= out.size() ? out[out.size() - back] : std::uint8_t{' '});
        }
    }
    return bits.good();
}

std::uint16_t crc16(Bytes bytes) {
    std::uint32_t crc = 0;
    for (const std::uint8_t byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1U) != 0 ? (crc >> 1U) ^ 0xA001U : crc >> 1U;
        }
    }
    return static_cast<std::uint16_t>(crc);
}

std::size_t little(Bytes bytes, std::size_t at, std::size_t size) {
    std::size_t value = 0;
    for (std::size_t byte = size; byte-- > 0;) {
        value = (value << 8U) | bytes[at + byte];
    }
    return value;
}

struct Entry {
    std::string_view method;
    std::size_t size = 0;
    std::uint16_t sum = 0;
    Bytes packed;
};

constexpr std::size_t kFixedHeader = 22;

/* The entry at the start of `file`, which moves on to the next one. */
std::optional<Entry> next_entry(Bytes &file) {
    if (file.size() < kFixedHeader) {
        return std::nullopt;
    }
    Entry entry;
    entry.method = {reinterpret_cast<const char *>(file.data()) + 2, 5};
    std::size_t packed = little(file, 7, 4);
    entry.size = little(file, 11, 4);
    const std::uint8_t level = file[20];
    std::size_t header = level == 2 ? little(file, 0, 2) : std::size_t{file[0]} + 2;
    if (level > 2 || header < kFixedHeader || header > file.size()) {
        return std::nullopt;
    }
    std::size_t sum_at = 21;
    if (level != 2) {
        sum_at = kFixedHeader + file[21];
    }
    if (sum_at + 2 > header) {
        return std::nullopt;
    }
    entry.sum = static_cast<std::uint16_t>(little(file, sum_at, 2));
    if (level == 1) {
        // Each further header ends with the size of the next; they count as packed bytes.
        std::size_t extra = little(file, header - 2, 2);
        while (extra != 0) {
            if (extra < 3 || extra > packed || header + extra > file.size()) {
                return std::nullopt;
            }
            header += extra;
            packed -= extra;
            extra = little(file, header - 2, 2);
        }
    }
    if (packed > file.size() - header) {
        return std::nullopt;
    }
    entry.packed = file.subspan(header, packed);
    file = file.subspan(header + packed);
    return entry;
}

bool unpack_entry(const Entry &entry, std::vector<std::uint8_t> &content) {
    bool done = false;
    if (entry.method == "-lh0-") {
        content.assign(entry.packed.begin(), entry.packed.end());
        done = content.size() == entry.size;
    } else if (entry.method == "-lh5-") {
        done = unpack(entry.packed, 4, content, entry.size);
    } else if (entry.method == "-lh6-" || entry.method == "-lh7-") {
        done = unpack(entry.packed, 5, content, entry.size);
    }
    return done && crc16(content) == entry.sum;
}

} // namespace

bool is_lha_archive(std::span<const std::uint8_t> file) {
    return file.size() >= kFixedHeader && file[2] == '-' && file[3] == 'l' && file[4] == 'h' &&
           file[6] == '-';
}

bool unpack_lha(std::span<const std::uint8_t> file,
                const std::function<bool(std::size_t size)> &wanted,
                const std::function<void(std::vector<std::uint8_t> content)> &take,
                std::string &reason) {
    // A single zero byte ends the archive; some packers leave it out.
    while (!file.empty() && file[0] != 0) {
        const auto entry = next_entry(file);
        if (!entry) {
            reason = "the archive is damaged or cut short";
            return false;
        }
        if (entry->method == "-lhd-" || !wanted(entry->size)) {
            continue;
        }
        std::vector<std::uint8_t> content;
        if (!unpack_entry(*entry, content)) {
            reason = "a file in the archive is damaged or packed in a way the game does not know";
            return false;
        }
        take(std::move(content));
    }
    return true;
}

} // namespace benefactor::platform
