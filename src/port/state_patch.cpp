#include "port/state_patch.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace benefactor::state {
namespace {

constexpr std::size_t kBlock = 4096;
constexpr std::size_t kWord = sizeof(std::uint64_t);
constexpr std::array<std::uint8_t, kBlock> kZeroes{};

struct Run {
    std::uint32_t offset;
    std::uint32_t size;
};

void append_run(Bytes &patch, std::size_t offset, std::span<const std::uint8_t> bytes) {
    const Run run{static_cast<std::uint32_t>(offset), static_cast<std::uint32_t>(bytes.size())};
    std::array<std::uint8_t, sizeof run> header{};
    std::memcpy(header.data(), &run, sizeof run);
    patch.insert(patch.end(), header.begin(), header.end());
    patch.insert(patch.end(), bytes.begin(), bytes.end());
}

} // namespace

void append_patch(Bytes &patch, std::size_t offset, std::span<const std::uint8_t> from,
                  std::span<const std::uint8_t> to) {
    for (std::size_t block = 0; block < to.size(); block += kBlock) {
        const std::size_t size = std::min(kBlock, to.size() - block);
        const std::uint8_t *before = from.empty() ? kZeroes.data() : from.data() + block;
        const std::uint8_t *after = to.data() + block;
        if (std::memcmp(before, after, size) == 0) {
            continue;
        }
        /* One equal word costs what a new run's header does, so only two or more
         * in a row end a run. */
        std::size_t start = size;
        std::size_t end = 0;
        for (std::size_t at = 0; at < size; at += kWord) {
            const std::size_t word = std::min(kWord, size - at);
            if (std::memcmp(before + at, after + at, word) == 0) {
                continue;
            }
            if (start != size && at > end + kWord) {
                append_run(patch, offset + block + start, {after + start, end - start});
                start = size;
            }
            start = std::min(start, at);
            end = at + word;
        }
        append_run(patch, offset + block + start, {after + start, end - start});
    }
}

void copy_patched(std::span<const std::uint8_t> patch, std::size_t offset,
                  std::span<const std::uint8_t> source, std::span<std::uint8_t> target) {
    while (!patch.empty()) {
        Run run{};
        std::memcpy(&run, patch.data(), sizeof run);
        patch = patch.subspan(sizeof run + run.size);
        if (run.offset >= offset && run.offset - offset < source.size()) {
            std::memcpy(target.data() + run.offset, source.data() + (run.offset - offset),
                        run.size);
        }
    }
}

bool apply_patch(std::span<const std::uint8_t> patch, std::span<std::uint8_t> target) {
    while (!patch.empty()) {
        Run run{};
        if (patch.size() < sizeof run) {
            return false;
        }
        std::memcpy(&run, patch.data(), sizeof run);
        patch = patch.subspan(sizeof run);
        if (run.size > patch.size() || run.offset > target.size() ||
            run.size > target.size() - run.offset) {
            return false;
        }
        std::memcpy(target.data() + run.offset, patch.data(), run.size);
        patch = patch.subspan(run.size);
    }
    return true;
}

} // namespace benefactor::state
