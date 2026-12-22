#include "port/state_patch.h"

#include <cassert>
#include <cstddef>

using benefactor::state::append_patch;
using benefactor::state::apply_patch;
using benefactor::state::Bytes;
using benefactor::state::copy_patched;

namespace {

constexpr std::size_t kSize = 3 * 4096 + 5; /* ends inside a block and a word */

Bytes changed_from(const Bytes &before) {
    Bytes after = before;
    after[0] = 1;    /* the first byte */
    after[100] = 2;  /* a run of its own */
    after[4095] = 3; /* the end of a block and the start of the next */
    after[4096] = 4;
    after[kSize - 1] = 5; /* in the last, partial word */
    return after;
}

} // namespace

int main() {
    const Bytes before(kSize, 7);
    const Bytes after = changed_from(before);

    Bytes same;
    append_patch(same, 0, before, before);
    assert(same.empty());

    Bytes patch;
    append_patch(patch, 0, before, after);
    assert(patch.size() < 200);
    Bytes target = before;
    assert(apply_patch(patch, target) && target == after);

    /* No `from` is all zeroes, and an offset moves every run. */
    Bytes from_nothing;
    append_patch(from_nothing, 16, {}, after);
    Bytes larger(kSize + 16, 0);
    assert(apply_patch(from_nothing, larger));
    assert(Bytes(larger.begin() + 16, larger.end()) == after);

    /* Only what the patch covers is copied, from a source that starts later. */
    Bytes tracked = before;
    const Bytes tail(after.begin() + 4096, after.end());
    copy_patched(patch, 4096, tail, tracked);
    assert(tracked[4095] == 7 && tracked[4096] == 4 && tracked[kSize - 1] == 5);

    /* A run past the end, and a cut-off patch, are refused. */
    Bytes small(4096, 0);
    assert(!apply_patch(patch, small));
    patch.pop_back();
    assert(!apply_patch(patch, target));
}
