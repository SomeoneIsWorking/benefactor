/* adf_disks.cpp — see adf_disks.h. */
#include "platform/adf_disks.h"

#include "platform/disk_identity.h"

#include <lucent/content.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <string_view>

namespace benefactor::platform {
namespace {

/* One block the game reads. `start` is the rolling_start of its first bytes,
 * `sha256` that of all of it. */
struct Block {
    std::size_t disk;
    std::size_t offset;
    std::size_t length;
    std::uint64_t start;
    std::string_view sha256;
};

constexpr std::size_t kStartBytes = 64;
constexpr std::uint64_t kStep = 0x100000001B3ULL;

/* What the game loads: the calls of src/engine/overlay_load.c and the world
 * table of its level loader. The program at $1880 of Disk.1 and the level code
 * at $689BE are those of the CLS version, the only two blocks a known copy
 * changed: it reads its own tracks there, in routines this port replaces, and
 * is otherwise the original (docs/plans/0065). */
constexpr auto kBlocks = std::to_array<Block>({
    {0, 0x001880, 0x23D4C, 0xCB14A8D880184ED8ULL,
     "28c2719f79f4ce8f7926cc944918fd3256f4ad829b66b40e620220538d1ac3d8"},
    {0, 0x026270, 0x2E2E4, 0x6A59C90949C44801ULL,
     "a1a5aa18888cb7943c8e4c8dc017fc44d9be6d414114f0dae161af6ea369cc80"},
    {0, 0x0548A0, 0x01D1A, 0xCE3BB4CEA198A050ULL,
     "9f76b2e13679c0f69bf9cfae6e5f5454efd9b3bccfb00607ae2c6141fe39ef46"},
    {0, 0x0565BA, 0x12404, 0xCD8A2DA6E6206AD4ULL,
     "d054d7eb4cd5406009d0be1c457427dce29692d0547311f36df890cf1ea8f88b"},
    {0, 0x0689BE, 0x129EE, 0x56FFFDB48E461FFBULL,
     "a48ee253acd96872fd7378855dbdc080d626872672dbbf6c6dfefc101a8baa60"},
    {0, 0x07F438, 0x147B6, 0x25C13A4ADB01CB48ULL,
     "781a6489d5f261f3375af2fd984885f9ad37e9e24fa867c6d2971bf15b19b31f"},
    {0, 0x093BEE, 0x107CA, 0x60A0D3804198FEBCULL,
     "6849f22eafa9e2041c91254579c022e8e0d2b75fd10518799a4de37ad917c367"},
    {0, 0x0A43B8, 0x0EEAA, 0xCAF741CD9DE95C3CULL,
     "57eb8d728bcf47435bfa5b0c225e4d7c3f9f1fd83964bda61d6cf86a496cdf3e"},
    {0, 0x0B3262, 0x07236, 0xD40C3647C204FA78ULL,
     "48faa505a9c370721e88e7b448a9f07940746f72f179a8afb225eb9397620990"},
    {0, 0x0BA498, 0x060F6, 0xFC9886C29BCF16B1ULL,
     "8b0ea0b550c209b97e159a93d87d07419306282863a1ef92513a400d1330605e"},
    {0, 0x0C058E, 0x03506, 0x6843C32659BFCD7CULL,
     "2dcca50d639a8036171620e3835daf7cb984df3ec1ad0224921d90089b3899e3"},
    {0, 0x0C3A94, 0x05B54, 0xF6135D1A69EF69C3ULL,
     "e09250c4458bc816141ce641fab78a8208a1ea61fe1d008e70b17a86c4034675"},
    {0, 0x0C95E7, 0x03DA4, 0x728541261FA287B3ULL,
     "7e8dad49ca6bf94846c4b1c903846dd401674849401d29bd8c4617534b818050"},
    {0, 0x0F3780, 0x01880, 0x69D73C8D9ACD31C8ULL,
     "d73a29c8d4db22589b953ee5010a02fd25430ae08cf86883f39684a700f0fe34"},
    {1, 0x000000, 0x0A9E2, 0xE69DE8B1D3830A73ULL,
     "6c0f506df25fdb628f3d2038f0e36f935c4231b38f5bc33746fb5645c0693db2"},
    {1, 0x00A9E2, 0x0FFAA, 0x1773512674454D9BULL,
     "6ac1e2eba85b9562c2683e5493c18a4f90759eca1d8d5871f63d7a60d2405e1e"},
    {1, 0x01A98C, 0x0AA18, 0xF8B94C7D0977B6A3ULL,
     "c3cc2844aaab82f8dd409adc4bf9f5176d9b436b93f44a4ca46b62507e836422"},
    {1, 0x0253A4, 0x06AE6, 0x1DA161EFDA5AB63AULL,
     "d6241aaa1709ee614dccddaf8937b8b6f998f23c41c7fbf1cbc0432283aadc6b"},
    {1, 0x02BE8A, 0x06408, 0xB0485C79866CDE1FULL,
     "e19b37d1e297442ddcd1425366f487179dba6ddcaa1d7fa88e5871774f7bff60"},
    {1, 0x032291, 0x04798, 0xC51DEEA5E13670D9ULL,
     "31da247edf9100635d05430f1f47ec8065bbee68da1d240f263d87dc2e2e01e6"},
    {1, 0x036A29, 0x0E564, 0x29E3E230EDC12664ULL,
     "75c26af59b1379d7494e0974b340b7ea96e2ffc9ad8df8852eb03b671807394a"},
    {1, 0x044F8D, 0x12400, 0x8CBB8AEE02892936ULL,
     "35fdd5842cd2be0fb1b653f8a88cfcf5cada1a1195377c8067d5a6b85313a55a"},
    {1, 0x05738D, 0x0AFCA, 0x9C3C1BAC707498FBULL,
     "1d157ab50f3857fcbc519d74314b5aa3259aa15a3827355ff9d521e4c46018d0"},
    {1, 0x062357, 0x03FE4, 0x3E3ABE5B2947BE54ULL,
     "823977b1836466ea5d9aac7369b403088ef65228030c6624b91592ad141ededf"},
    {1, 0x06633B, 0x04554, 0x53B3A31A12AE347FULL,
     "738f737a1e61cdeb157d8040a2a9704d335570b8e18cd6dc8ab9643fdc836701"},
    {1, 0x06A88E, 0x0519E, 0xECB2CB5FAFC8B397ULL,
     "a17bccb7ffa43136aa0367a659bd3abe346357322fe8bff32d96f994c9adf8f6"},
    {1, 0x06FA2C, 0x10ECC, 0x5168C8B9E25725BFULL,
     "ea51f7fdcea0d7a94cf3df87af0e9b5395d63e0606e460e27dc0126dc9c98acb"},
    {1, 0x0808F8, 0x1074A, 0x777C4B7E136F8CFAULL,
     "2e415b662ad9fef7e698ed18147e423fd6b4c6c77b3c760add4d830f710b1771"},
    {1, 0x091042, 0x0BF18, 0xB292280F7298138BULL,
     "5d0c25a033951011bf20ee3ed8205097ae763611d127a7a2fcfc96676aab7809"},
    {1, 0x09CF5A, 0x05294, 0x2F21FE5754592848ULL,
     "dbc3e9a68b04055480d4e99c90dc5b2e7928f7aa194904ceeec1ecbf184441ef"},
    {1, 0x0A22DC, 0x0635C, 0x3304F95280083018ULL,
     "47b688e3daec66665e9577df83083c0b41397fee39b130d9b11da81e90f3ba91"},
    {1, 0x0A8637, 0x051BA, 0xA7203F9FF6588DB1ULL,
     "05b8ee224a68b1dd8c1188687ad2bdc6866c25efad1a50a76fd7d7c324aefec5"},
    {1, 0x0AD819, 0x0B706, 0x8EF826B6E23EABABULL,
     "693aa2808323f50bfa773bd30c892634baec3d5f272012c0addeeeed81470018"},
    {1, 0x0BF32F, 0x115DE, 0xF334DB58FEDBBC88ULL,
     "584f1c6cc3f21acfd856ee3e678a48b8c055709d53a368996db3a469c052de5e"},
    {1, 0x0D22EB, 0x09388, 0xF427BF3DEE00E7F1ULL,
     "3c7d6b04589bc4b52acfb2db99dd76f237bdf692a739cbaa70ae6a5707c937a1"},
    {1, 0x0DE203, 0x050A6, 0x4232F0F565B9D988ULL,
     "4296e2f98e41a389d88dd54ca46d1a4ee7bd074a2bd58810c0f8f3fc2fe4a858"},
    {1, 0x0E3387, 0x064B8, 0xFE6E64B38928D7FAULL,
     "02a2896173641217b5fb6de0578ab4dde934f45fb157d7cff2df97a78bc3abf8"},
    {1, 0x0E983F, 0x051DC, 0x3A00513160E8B535ULL,
     "929aff1c165d92970d6d70d204fc70a67519aa26ffecdf37105fc5e74267883e"},
    {2, 0x000000, 0x06390, 0xC604F1AFE341A026ULL,
     "fa339edb535593f1ca0eed2786ab8620f049b93baaa2ced4577744734b7a9595"},
    {2, 0x00638F, 0x0FD66, 0x7640CDCBD1FB98D8ULL,
     "12a29564e16f3c34864af6d044604108d05ac5233550b1985bcca2c5bdcb728c"},
    {2, 0x0160F5, 0x0BC2C, 0x2F5684270EF18821ULL,
     "f3de6dc3a7a59f893c67744fe0b0441a202620a970eb5c002459265d3472996d"},
    {2, 0x021D21, 0x07830, 0xEC031C62C8650517ULL,
     "ac08087aea8d1182efa56133a07fb053ec9f6028bd2e7f3e908aa91bc8c25c97"},
    {2, 0x029551, 0x062EA, 0xB55E28C57BFB6FFDULL,
     "d676d0653cd378ac9c049a30597d5eccb57e0f816bcaef9035d71477c23cbcf8"},
    {2, 0x02F83B, 0x014EC, 0x69B43194B605FB18ULL,
     "88b2c481aba89bf3b4e8d36a4ac0d167d8309f095ba783e15ae59b077964fc6d"},
    {2, 0x0C7100, 0x1888C, 0x93B25DB9D454E5D8ULL,
     "b82b36e3dc19ddd0e113f10a680689c2bbd74cad9a81f245c57736fd92034580"},
});

constexpr std::uint64_t kStepOut = [] {
    std::uint64_t power = 1;
    for (std::size_t step = 0; step < kStartBytes; ++step) {
        power *= kStep;
    }
    return power;
}();

/* Call `take(block index, bytes)` for every block found in `adf`. */
template <typename Take> void find_blocks(std::span<const std::uint8_t> adf, Take take) {
    std::uint64_t start = 0;
    for (std::size_t end = 0; end < adf.size(); ++end) {
        start = start * kStep + adf[end];
        if (end >= kStartBytes) {
            start -= adf[end - kStartBytes] * kStepOut;
        }
        if (end + 1 < kStartBytes) {
            continue;
        }
        const std::size_t at = end + 1 - kStartBytes;
        for (std::size_t index = 0; index < kBlocks.size(); ++index) {
            const Block &block = kBlocks[index];
            if (block.start != start || block.length > adf.size() - at) {
                continue;
            }
            const auto bytes = adf.subspan(at, block.length);
            if (lucent::content::sha256_hex(lucent::content::sha256(std::as_bytes(bytes))) ==
                block.sha256) {
                take(index, bytes);
            }
        }
    }
}

} // namespace

std::optional<std::size_t> adf_disk(std::span<const std::uint8_t> adf) {
    std::array<std::size_t, std::size(kDiskNames)> held{};
    find_blocks(adf, [&](std::size_t index, std::span<const std::uint8_t> /*bytes*/) {
        ++held[kBlocks[index].disk];
    });
    const auto most = std::ranges::max_element(held);
    if (*most == 0) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(most - held.begin());
}

AdfCopies::AdfCopies() : blocks_(kBlocks.size()) {
}

void AdfCopies::add(std::span<const std::uint8_t> adf) {
    find_blocks(adf, [&](std::size_t index, std::span<const std::uint8_t> bytes) {
        blocks_[index].assign(bytes.begin(), bytes.end());
    });
}

std::size_t AdfCopies::found(std::size_t disk) const {
    std::size_t count = 0;
    for (std::size_t index = 0; index < kBlocks.size(); ++index) {
        count += kBlocks[index].disk == disk && !blocks_[index].empty() ? 1U : 0U;
    }
    return count;
}

std::optional<std::vector<std::uint8_t>> AdfCopies::image(std::size_t disk) const {
    std::vector<std::uint8_t> image(kDiskBytes);
    for (std::size_t index = 0; index < kBlocks.size(); ++index) {
        if (kBlocks[index].disk != disk) {
            continue;
        }
        if (blocks_[index].empty()) {
            return std::nullopt;
        }
        std::ranges::copy(blocks_[index],
                          image.begin() + static_cast<std::ptrdiff_t>(kBlocks[index].offset));
    }
    return image;
}

} // namespace benefactor::platform
