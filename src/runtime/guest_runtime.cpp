#include "runtime/guest_runtime.h"
#include "engine/hw.h"
#include "port/control/input_script.h"
#include "port/debug/debugger.h"
#include "runtime/guest_call_policy.h"
#include <chrono>
#include <thread>

#ifdef __cplusplus
extern "C" {
#endif
#include "common/log.h"
#ifdef __cplusplus
}
#endif

#include <amigaport/executor.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

constexpr std::uint32_t kChipStart = 0x00DFF000u;
constexpr std::uint32_t kChipEnd = 0x00E00000u;
constexpr std::uint32_t kCiaBStart = 0x00BFD000u;
constexpr std::uint32_t kCiaBEnd = 0x00BFE000u;
constexpr std::uint32_t kCiaAStart = 0x00BFE000u;
constexpr std::uint32_t kCiaAEnd = 0x00BFF000u;

bool is_hardware_address(std::uint32_t address) {
    return (address >= kChipStart && address < kChipEnd) ||
           (address >= kCiaBStart && address < kCiaBEnd) ||
           (address >= kCiaAStart && address < kCiaAEnd);
}

template <typename T> amigaport::MemoryRead<T> unmapped() {
    return {.value = 0, .fault = amigaport::MemoryFault::Unmapped};
}

class GuestMemory final : public amigaport::Memory {
  public:
    explicit GuestMemory(std::vector<std::uint8_t> &bytes) : bytes_(bytes) {
    }

    amigaport::MemoryRead<std::uint8_t> read8(amigaport::GuestAddress address) override {
        if (is_hardware_address(address)) {
            return {.value = hw_read8(address), .fault = amigaport::MemoryFault::None};
        }
        if (address >= bytes_.size()) {
            return unmapped<std::uint8_t>();
        }
        return {.value = bytes_[address], .fault = amigaport::MemoryFault::None};
    }

    amigaport::MemoryRead<std::uint16_t> read16(amigaport::GuestAddress address) override {
        if ((address & 1u) != 0u) {
            return unmapped<std::uint16_t>();
        }
        if (is_hardware_address(address)) {
            return {.value = hw_read16(address), .fault = amigaport::MemoryFault::None};
        }
        if (address > bytes_.size() - 2u) {
            return unmapped<std::uint16_t>();
        }
        return {.value =
                    static_cast<std::uint16_t>(static_cast<std::uint32_t>(bytes_[address]) << 8u |
                                               static_cast<std::uint32_t>(bytes_[address + 1u])),
                .fault = amigaport::MemoryFault::None};
    }

    amigaport::MemoryRead<std::uint32_t> read32(amigaport::GuestAddress address) override {
        if ((address & 1u) != 0u) {
            return unmapped<std::uint32_t>();
        }
        if (is_hardware_address(address)) {
            return {.value = hw_read32(address), .fault = amigaport::MemoryFault::None};
        }
        if (address > bytes_.size() - 4u) {
            return unmapped<std::uint32_t>();
        }
        const std::uint32_t value = (static_cast<std::uint32_t>(bytes_[address]) << 24u) |
                                    (static_cast<std::uint32_t>(bytes_[address + 1u]) << 16u) |
                                    (static_cast<std::uint32_t>(bytes_[address + 2u]) << 8u) |
                                    static_cast<std::uint32_t>(bytes_[address + 3u]);
        return {.value = value, .fault = amigaport::MemoryFault::None};
    }

    amigaport::MemoryFault write8(amigaport::MemoryWrite<std::uint8_t> write) override {
        if (is_hardware_address(write.address)) {
            hw_write8(write.address, write.value);
            return amigaport::MemoryFault::None;
        }
        if (write.address >= bytes_.size()) {
            return amigaport::MemoryFault::Unmapped;
        }
        bytes_[write.address] = write.value;
        return amigaport::MemoryFault::None;
    }

    amigaport::MemoryFault write16(amigaport::MemoryWrite<std::uint16_t> write) override {
        if ((write.address & 1u) != 0u) {
            return amigaport::MemoryFault::Misaligned;
        }
        if (is_hardware_address(write.address)) {
            hw_write16(write.address, write.value);
            return amigaport::MemoryFault::None;
        }
        if (write.address > bytes_.size() - 2u) {
            return amigaport::MemoryFault::Unmapped;
        }
        bytes_[write.address] = static_cast<std::uint8_t>(write.value >> 8u);
        bytes_[write.address + 1u] = static_cast<std::uint8_t>(write.value);
        return amigaport::MemoryFault::None;
    }

    amigaport::MemoryFault write32(amigaport::MemoryWrite<std::uint32_t> write) override {
        if ((write.address & 1u) != 0u) {
            return amigaport::MemoryFault::Misaligned;
        }
        if (is_hardware_address(write.address)) {
            hw_write32(write.address, write.value);
            return amigaport::MemoryFault::None;
        }
        if (write.address > bytes_.size() - 4u) {
            return amigaport::MemoryFault::Unmapped;
        }
        bytes_[write.address] = static_cast<std::uint8_t>(write.value >> 24u);
        bytes_[write.address + 1u] = static_cast<std::uint8_t>(write.value >> 16u);
        bytes_[write.address + 2u] = static_cast<std::uint8_t>(write.value >> 8u);
        bytes_[write.address + 3u] = static_cast<std::uint8_t>(write.value);
        return amigaport::MemoryFault::None;
    }

  private:
    std::vector<std::uint8_t> &bytes_;
};

class RuntimeLogger final : public amigaport::Logger {
  public:
    void write(amigaport::LogLevel level, std::string_view,
               std::string_view message) noexcept override {
        const auto mapped = [&]() {
            switch (level) {
            case amigaport::LogLevel::Trace:
                return BENEFACTOR_LOG_TRACE;
            case amigaport::LogLevel::Debug:
                return BENEFACTOR_LOG_DEBUG;
            case amigaport::LogLevel::Info:
                return BENEFACTOR_LOG_INFO;
            case amigaport::LogLevel::Warning:
                return BENEFACTOR_LOG_WARNING;
            case amigaport::LogLevel::Error:
                return BENEFACTOR_LOG_ERROR;
            }
            return BENEFACTOR_LOG_ERROR;
        }();
        benefactor_log_write(mapped, "amigaport", "%.*s", static_cast<int>(message.size()),
                             message.data());
    }
};

struct Registration final {
    std::uint32_t image_mask{};
    std::uint32_t address{};
    NativeFn function{};
    /* True when the native body wholly replaces a guest subroutine, so the
     * adapter owes its RTS: pop the guest return address once the body has
     * run. False when the body drives the boundary itself (an original call,
     * a continuation, or its own return). */
    bool replaces_subroutine{};
};

/* Thrown through the native overrides a parked game thread is inside when the
 * host discards that thread, so every scope the executor opened for them closes.
 * pthread_exit unwinds C++ frames on glibc only. */
struct RunAbandoned final {};

/* What a saved state holds of the runtime, besides guest memory. */
struct RuntimeState final {
    amigaport::CpuState cpu;
    std::uint64_t cycle_base;
    std::uint64_t cycles_seen;
    std::uint32_t image_kind;
};
static_assert(std::is_trivially_copyable_v<RuntimeState>);

class Runtime final {
  public:
    Runtime()
        : bytes(static_cast<std::size_t>(BENEFACTOR_GUEST_MEMORY_SIZE)), memory(bytes),
          executor({.max_instructions_per_slice = 1'000'000u}, memory, logger) {
    }

    amigaport::ImageIdentity activate(BenefactorImageKind kind) {
        const auto image = executor.replace_image({.value = static_cast<std::uint32_t>(kind)});
        for (const Registration &registration : registrations) {
            if ((registration.image_mask & image_mask(kind)) == 0u) {
                continue;
            }
            install(image, registration);
        }
        return image;
    }

    void bind(M68KCtx *ctx) {
        if (ctx == nullptr) {
            throw std::invalid_argument("cannot bind a null M68K context");
        }
        ctx->amigaport_runtime = this;
        ctx->D = executor.state().data.data();
        ctx->A = executor.state().address.data();
        ctx->sr = &executor.state().sr;
        ctx->memory = bytes.data();
        ctx->memory_size = bytes.size();
        ctx->image = current_image();
    }

    [[nodiscard]] BenefactorImageIdentity current_image() const noexcept {
        const auto image = executor.image();
        return {.kind = static_cast<BenefactorImageKind>(image.tag.value),
                .generation = image.generation};
    }

    [[nodiscard]] bool image_matches(BenefactorImageIdentity requested) const noexcept {
        const auto active = current_image();
        return call_policy.image_matches(
            {.kind = static_cast<std::uint32_t>(requested.kind),
             .generation = requested.generation},
            {.kind = static_cast<std::uint32_t>(active.kind), .generation = active.generation});
    }

    void require_image(BenefactorImageIdentity requested) const {
        const auto active = current_image();
        if (!image_matches(requested)) {
            throw std::logic_error("stale Benefactor image identity: requested kind=" +
                                   std::to_string(requested.kind) +
                                   " generation=" + std::to_string(requested.generation) +
                                   " active kind=" + std::to_string(active.kind) +
                                   " generation=" + std::to_string(active.generation));
        }
    }

    /* Guest time never runs backwards for the host, even though the CPU state
     * itself can be reset or rolled back (an interrupt that does not reach its
     * RTE restores the state it saved). Fold what has elapsed into the base
     * before discarding it, and latch the peak on the way out. */
    std::uint64_t guest_cycles() noexcept {
        const std::uint64_t now = cycle_base + executor.state().elapsed_cycles;
        const std::uint64_t seen = cycles_seen.load(std::memory_order_relaxed);
        if (now <= seen) {
            return seen;
        }
        cycles_seen.store(now, std::memory_order_relaxed);
        return now;
    }

    void add_guest_cycles(std::uint64_t cycles) noexcept {
        cycle_base += cycles;
    }

    [[nodiscard]] std::uint64_t cycle_base_value() const noexcept {
        return cycle_base;
    }
    [[nodiscard]] std::uint64_t cycles_elapsed_value() const noexcept {
        return executor.state().elapsed_cycles;
    }

    /* The watchdog measures a frame by this count, so a restart or a loaded state
     * must not turn it back. */
    [[nodiscard]] std::uint64_t executed_instructions() const noexcept {
        return instruction_base + executor.state().executed_instructions;
    }

    void replace_cpu(const amigaport::CpuState &cpu) {
        const std::uint64_t executed = executed_instructions();
        executor.state() = cpu;
        instruction_base = executed - cpu.executed_instructions;
    }

    void reset(M68KCtx *ctx, BenefactorImageKind kind) {
        cycle_base += executor.state().elapsed_cycles;
        replace_cpu({});
        activate(kind);
        bind(ctx);
    }

    void register_native(std::uint32_t image_mask, std::uint32_t address, NativeFn function,
                         bool replaces_subroutine = false) {
        if (function == nullptr) {
            throw std::invalid_argument("native override function is null");
        }
        registrations.push_back({image_mask, address, function, replaces_subroutine});
        const auto image = executor.image();
        if ((image_mask & image_mask_for_tag(image.tag.value)) != 0u) {
            install(image, registrations.back());
        }
    }

    void record_call(std::uint32_t address) noexcept {
        const std::uint64_t index = calls_written.load(std::memory_order_relaxed);
        calls[index % kCallRingCapacity].store(address, std::memory_order_relaxed);
        calls_written.store(index + 1U, std::memory_order_relaxed);
    }

    int recent_calls(std::uint32_t *destination, int capacity) const noexcept {
        if (destination == nullptr || capacity <= 0) {
            return 0;
        }
        const std::uint64_t written = calls_written.load(std::memory_order_relaxed);
        const std::uint64_t available = std::min<std::uint64_t>(written, kCallRingCapacity);
        const std::uint64_t wanted =
            std::min<std::uint64_t>(available, static_cast<std::uint64_t>(capacity));
        int count = 0;
        for (std::uint64_t offset = wanted; offset > 0U; --offset) {
            destination[count++] =
                calls[(written - offset) % kCallRingCapacity].load(std::memory_order_relaxed);
        }
        return count;
    }

    /* A breakpoint is observed by the executor's handler, on the address,
     * before anything unwinds — see install_breakpoint_handler. All that is
     * left here is to continue the run afterwards: returning the exit to the
     * caller lets the game flow carry on as though the slice had finished,
     * and the app shut itself down cleanly a moment after the first hit. */
    amigaport::ExecutionExit resume_past_breakpoints(amigaport::ExecutionExit result) {
        while (result.reason == amigaport::ExitReason::Breakpoint) {
            result = executor.execute();
        }
        return result;
    }

    /* Hold the game thread right where the breakpoint is, so /cpu, /mem and
     * /fb.ppm all describe the address rather than wherever the CPU ended up
     * once the slice unwound. Without this the stop inside a nested interrupt
     * delivery reported the right address with the crawl loop's registers. */
    void install_breakpoint_handler() {
        executor.set_breakpoint_handler([](amigaport::Executor &stopped) {
            pc_debug_breakpoint_reached(stopped.state().pc, stopped.state().pc);
            hw_watchdog_disarm();
            while (pc_control_paused() != 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            hw_watchdog_rearm();
        });
    }

    /* The native override frames the CALLING thread is inside.
     *
     * Every entry points into that thread's own C stack: the `bool` an override
     * sets to continue or to hand off to the host, and the entry the call
     * policy recorded on the way in. One process-wide stack of those was wrong
     * twice over.
     *
     * An interrupt override runs on the host thread while the game thread is
     * parked inside an override of its own, so `back()` was the parked frame
     * once the interrupt's own frame popped, and a hand-off would set the
     * parked override's flag instead of its own.
     *
     * Worse, the game thread can be torn down while it is inside an override:
     * the level picker parks in `for (;;) hw_vblank_wait()`, and EXIT TO MAIN
     * MENU stops that thread where it stands. The frames outlived the stack
     * they pointed at, and the next run wrote through one of them. That is the
     * crash on entering a level, leaving to the menu, and entering again — a
     * wild store, no message, nothing in any log.
     *
     * Held per thread, a frame cannot outlive its stack and cannot be reached
     * from another one. */
    struct NativeFrames {
        /* A guest subroutine a native override called and is waiting on. The
         * guest never returns to it once it has cut its stack back past the
         * call, which is how a level's end leaves what it was in the middle of. */
        struct HostCall {
            std::uint32_t slot;      /* where the return address is on the guest stack */
            std::uint32_t return_pc; /* what it holds */
            bool abandoned;
        };
        std::vector<bool *> continuations;
        std::vector<bool *> host_exits;
        std::vector<benefactor::runtime::NativeEntry> entries;
        std::vector<HostCall> calls;
    };

    class HostCallScope final {
      public:
        HostCallScope(std::uint32_t slot, std::uint32_t return_pc) {
            frames().calls.push_back({slot, return_pc, false});
        }
        ~HostCallScope() {
            frames().calls.pop_back();
        }
        HostCallScope(const HostCallScope &) = delete;
        HostCallScope &operator=(const HostCallScope &) = delete;
    };

    /* How many of the calling thread's host calls the guest can still return to. */
    int host_calls_waiting() {
        int waiting = 0;
        const std::uint32_t stack = executor.state().address[7];
        for (NativeFrames::HostCall &call : frames().calls) {
            call.abandoned = call.abandoned || stack > call.slot ||
                             memory.read32(call.slot).value != call.return_pc;
            waiting += call.abandoned ? 0 : 1;
        }
        return waiting;
    }

    void save_state(RuntimeState &out) {
        (void)guest_cycles();
        out = RuntimeState{};
        out.cpu = executor.state();
        out.cycle_base = cycle_base;
        out.cycles_seen = cycles_seen.load(std::memory_order_relaxed);
        out.image_kind = static_cast<std::uint32_t>(current_image().kind);
    }

    void load_state(const RuntimeState &in) {
        const auto kind = static_cast<BenefactorImageKind>(in.image_kind);
        if (kind != current_image().kind) {
            activate(kind);
        }
        replace_cpu(in.cpu);
        cycle_base = in.cycle_base;
        cycles_seen.store(in.cycles_seen, std::memory_order_relaxed);
    }

    static NativeFrames &frames() noexcept {
        static thread_local NativeFrames only;
        return only;
    }

    /* Whether this thread is inside a native override at all. */
    [[nodiscard]] static bool inside_native() noexcept {
        return !frames().host_exits.empty();
    }

    amigaport::ExecutionExit execute(std::uint32_t address) {
        last_call_address.store(address, std::memory_order_relaxed);
        record_call(address);
        auto boundary = amigaport::CallBoundary::GuestSubroutine;
        if (!frames().entries.empty()) {
            const auto nested = call_policy.nested_boundary(frames().entries.back(), address);
            if (nested == benefactor::runtime::GuestCallBoundary::TailTransfer) {
                /* It would run the rest of the game inside this override, and
                 * keep the override switched off for as long. */
                benefactor_log_write(BENEFACTOR_LOG_ERROR, "runtime",
                                     "the override at $%06X was jumped to and has no return: use "
                                     "rt_continue_original or rt_call_until",
                                     address);
                throw std::logic_error("self-call from an override the guest jumped to");
            }
            if (nested == benefactor::runtime::GuestCallBoundary::HostSubroutine) {
                boundary = amigaport::CallBoundary::HostSubroutine;
            }
        }
        std::optional<HostCallScope> waiting;
        if (!frames().entries.empty()) {
            const std::uint32_t stack = executor.state().address[7];
            if (boundary == amigaport::CallBoundary::HostSubroutine) {
                waiting.emplace(stack - 4U, executor.state().pc);
            } else {
                waiting.emplace(stack, memory.read32(stack).value);
            }
        }
        amigaport::CallContinuation continuation{};
        return finish_call(executor.call(address, boundary, {}, &continuation), continuation);
    }

    /* Run the original body of the current override until it jumps to `stop`. */
    amigaport::ExecutionExit execute_until(std::uint32_t stop) {
        if (frames().entries.empty() || frames().entries.back().address != executor.state().pc) {
            throw std::logic_error("rt_call_until outside an override's own entry");
        }
        const std::uint32_t stack = executor.state().address[7];
        const HostCallScope waiting(stack, memory.read32(stack).value);
        const amigaport::CallContinuation continuation{
            .boundary = amigaport::CallBoundary::GuestSubroutine,
            .return_pc = stop,
            .image = executor.image(),
            .owner = {.image = executor.image(), .address = executor.state().pc},
            .valid = true};
        return finish_call(executor.continue_call(continuation), continuation);
    }

    amigaport::ExecutionExit finish_call(amigaport::ExecutionExit result,
                                         const amigaport::CallContinuation &continuation) {
        while (result.reason == amigaport::ExitReason::InstructionBudget ||
               result.reason == amigaport::ExitReason::NativeOverride ||
               result.reason == amigaport::ExitReason::Breakpoint) {
            result = continuation.valid ? executor.continue_call(continuation) : executor.execute();
        }
        if (result.reason == amigaport::ExitReason::MemoryFault) {
            benefactor_log_write(BENEFACTOR_LOG_ERROR, "runtime",
                                 "guest memory fault pc=$%06X address=$%08X opcode=$%04X "
                                 "a0=$%08X a1=$%08X a2=$%08X a3=$%08X a4=$%08X call=$%06X",
                                 result.identity.address, executor.state().exception.fault_address,
                                 executor.state().exception.instruction_word,
                                 executor.state().address[0], executor.state().address[1],
                                 executor.state().address[2], executor.state().address[3],
                                 executor.state().address[4],
                                 last_call_address.load(std::memory_order_relaxed));
        }
        last_pc.store(executor.state().pc, std::memory_order_relaxed);
        return result;
    }

    int return_from_native() {
        const auto return_pc = memory.read32(executor.state().address[7]);
        if (!return_pc) {
            benefactor_log_write(BENEFACTOR_LOG_ERROR, "runtime",
                                 "native replacement return address read failed at $%06X",
                                 executor.state().address[7]);
            return -1;
        }
        if ((return_pc.value & 1u) != 0u || return_pc.value >= bytes.size()) {
            benefactor_log_write(BENEFACTOR_LOG_ERROR, "runtime",
                                 "native replacement returned to invalid PC $%06X from $%06X",
                                 return_pc.value, executor.state().address[7]);
            return -1;
        }
        executor.state().address[7] += 4u;
        executor.state().pc = return_pc.value;
        executor.state().prefetch_valid = false;
        return 0;
    }

    amigaport::ExecutionExit call_interrupt(std::uint32_t address) {
        return resume_past_breakpoints(executor.call_interrupt(address));
    }

    void exit_to_host() {
        if (frames().host_exits.empty()) {
            throw std::logic_error("host exit requested outside an override");
        }
        *frames().host_exits.back() = true;
    }

    void continue_from_native(std::uint32_t address) {
        if ((address & 1u) != 0u || address >= bytes.size()) {
            throw std::invalid_argument("native continuation target is not a valid guest PC");
        }
        if (frames().continuations.empty()) {
            throw std::logic_error("native continuation requested outside an override");
        }
        executor.state().pc = address;
        executor.state().prefetch_valid = false;
        *frames().continuations.back() = true;
    }

    void continue_original() {
        if (frames().continuations.empty()) {
            throw std::logic_error("original continuation requested outside an override");
        }
        const amigaport::ExecutionExit result = executor.continue_original();
        *frames().continuations.back() = result.continue_execution;
    }

    amigaport::MemoryRead<std::uint8_t> read8(std::uint32_t address) {
        return memory.read8(address);
    }
    amigaport::MemoryRead<std::uint16_t> read16(std::uint32_t address) {
        return memory.read16(address);
    }
    amigaport::MemoryRead<std::uint32_t> read32(std::uint32_t address) {
        return memory.read32(address);
    }
    void write8(std::uint32_t address, std::uint8_t value) {
        (void)memory.write8({.address = address, .value = value});
    }
    void write16(std::uint32_t address, std::uint16_t value) {
        (void)memory.write16({.address = address, .value = value});
    }
    void write32(std::uint32_t address, std::uint32_t value) {
        (void)memory.write32({.address = address, .value = value});
    }

    std::vector<std::uint8_t> bytes;
    GuestMemory memory;
    RuntimeLogger logger;
    amigaport::Executor executor;
    std::vector<Registration> registrations;
    benefactor::runtime::GuestCallPolicy call_policy;
    std::atomic<std::uint32_t> last_call_address{};
    std::atomic<std::uint32_t> last_pc{};
    std::uint64_t cycle_base{};
    std::uint64_t instruction_base{};
    std::atomic<std::uint64_t> cycles_seen{};
    static constexpr std::size_t kCallRingCapacity = 64U;
    std::array<std::atomic<std::uint32_t>, kCallRingCapacity> calls{};
    std::atomic<std::uint64_t> calls_written{0};

  private:
    static std::uint32_t image_mask(BenefactorImageKind kind) {
        return 1u << (static_cast<std::uint32_t>(kind) - 1u);
    }

    static std::uint32_t image_mask_for_tag(std::uint32_t tag) {
        return tag >= BENEFACTOR_IMAGE_MAIN && tag <= BENEFACTOR_IMAGE_CREDITS ? 1u << (tag - 1u)
                                                                               : 0u;
    }

    void install(amigaport::ImageIdentity image, const Registration &registration) {
        const amigaport::ExecutionIdentity identity{.image = image,
                                                    .address = registration.address};
        executor.register_override(
            identity, [this, function = registration.function, address = registration.address,
                       replaces_subroutine = registration.replaces_subroutine](auto &) {
                M68KCtx context{};
                bind(&context);
                frames().entries.push_back(call_policy.observe_entry(executor, address));
                bool continue_execution = false;
                bool exit_to_host = false;
                frames().continuations.push_back(&continue_execution);
                frames().host_exits.push_back(&exit_to_host);
                try {
                    function(&context);
                } catch (...) {
                    frames().continuations.pop_back();
                    frames().host_exits.pop_back();
                    frames().entries.pop_back();
                    throw;
                }
                frames().continuations.pop_back();
                frames().host_exits.pop_back();
                frames().entries.pop_back();
                /* Complete the replaced subroutine's RTS only when the body left the
                 * boundary untouched. A path that called the original, jumped, or
                 * exited to the host has already moved the PC and consumed whatever
                 * the guest stack owed. */
                if (call_policy.completes_replacement(replaces_subroutine, continue_execution,
                                                      exit_to_host, address, executor.state().pc)) {
                    (void)return_from_native();
                }
                amigaport::ExecutionExit result{};
                result.continue_execution = continue_execution;
                result.hand_off_to_host = exit_to_host;
                result.reason = amigaport::ExitReason::NativeOverride;
                result.identity.image = executor.image();
                result.identity.address = executor.state().pc;
                return result;
            });
    }
};

std::unique_ptr<Runtime> g_runtime;
Runtime &runtime() {
    if (!g_runtime) {
        throw std::logic_error("Benefactor runtime is not initialized");
    }
    return *g_runtime;
}

/* Name the instruction that transferred control into an override, so a missing
 * boundary says whether the guest arrived by JSR/BSR (the replacement owes an
 * rt_return_from_native) or by JMP/BRA (it owes an explicit next PC). */
void log_unterminated_override(const amigaport::ExecutionExit &exit) {
    std::array<amigaport::ExecutionTraceEntry, 2> entries{};
    const std::size_t count = runtime().executor.recent_execution(entries.data(), entries.size());
    const amigaport::ExecutionTraceEntry entered =
        count > 0 ? entries[count - 1] : amigaport::ExecutionTraceEntry{};
    benefactor_log_write(BENEFACTOR_LOG_ERROR, "runtime",
                         "native override $%06X returned without completing its guest boundary; "
                         "entered from $%06X opcode=$%04X image=%u a7=$%08X return=$%08X "
                         "continue=%d handoff=%d",
                         exit.identity.address, entered.pc, entered.opcode,
                         static_cast<unsigned>(exit.identity.image.tag.value),
                         runtime().executor.state().address[7],
                         runtime().read32(runtime().executor.state().address[7]).value,
                         exit.continue_execution ? 1 : 0, exit.hand_off_to_host ? 1 : 0);
}

const char *exit_reason_name(amigaport::ExitReason reason) {
    switch (reason) {
    case amigaport::ExitReason::NoImage:
        return "no-image";
    case amigaport::ExitReason::InstructionBudget:
        return "instruction-budget";
    case amigaport::ExitReason::NativeOverride:
        return "native-override";
    case amigaport::ExitReason::ReturnToHost:
        return "return-to-host";
    case amigaport::ExitReason::MemoryFault:
        return "memory-fault";
    case amigaport::ExitReason::UnsupportedInstruction:
        return "unsupported-instruction";
    case amigaport::ExitReason::Exception:
        return "exception";
    case amigaport::ExitReason::Halted:
        return "halted";
    case amigaport::ExitReason::ImageReplaced:
        return "image-replaced";
    case amigaport::ExitReason::UnterminatedNativeOverride:
        return "unterminated-native-override";
    case amigaport::ExitReason::Breakpoint:
        return "breakpoint";
    }
    return "unknown";
}

/* Which host entry started a run, and where it asked the guest to begin. An
 * exit reason alone cannot say whose run it was: "1,000,000 instructions ending
 * at $3732" reads identically whether it was the game flow's own slice or an
 * interrupt delivery that never came back, and those want opposite fixes. */
void log_exit(const char *entry, std::uint32_t entry_address,
              const amigaport::ExecutionExit &exit) {
    /* Every guest call ends for exactly one reason. Naming it — even the benign
     * ones, at debug level — is what turns "the flow just returned" into an
     * answer, so no exit leaves the interpreter silently. */
    benefactor_log_write(BENEFACTOR_LOG_DEBUG, "runtime",
                         "guest call exit: entry=%s($%06X) reason=%s pc=$%06X "
                         "instructions=%u image=%u",
                         entry, entry_address, exit_reason_name(exit.reason), exit.identity.address,
                         exit.instructions, static_cast<unsigned>(exit.identity.image.tag.value));
    if (exit.reason == amigaport::ExitReason::UnterminatedNativeOverride) {
        log_unterminated_override(exit);
        return;
    }
    if (exit.reason == amigaport::ExitReason::MemoryFault ||
        exit.reason == amigaport::ExitReason::Exception ||
        exit.reason == amigaport::ExitReason::UnsupportedInstruction) {
        const auto &state = runtime().executor.state();
        benefactor_log_write(
            BENEFACTOR_LOG_ERROR, "runtime",
            "guest execution stopped: reason=%u pc=$%06X instructions=%u "
            "vector=%u opcode=$%04X d0=$%08X a5=$%08X a7=$%08X sr=$%04X "
            "image=%u generation=%llu",
            static_cast<unsigned>(exit.reason), exit.identity.address, exit.instructions,
            static_cast<unsigned>(state.exception.active_vector), exit.instruction_word,
            state.data[0], state.address[5], state.address[7], state.sr,
            static_cast<unsigned>(runtime().executor.image().tag.value),
            static_cast<unsigned long long>(runtime().executor.image().generation));
    }
}

template <typename Function> int boundary(Function &&function) {
    try {
        function();
        return 0;
    } catch (const std::exception &error) {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "runtime", "%s", error.what());
        return -1;
    }
}

} // namespace

extern "C" {

uint8_t *g_mem = nullptr;

uint8_t rt_read8(M68KCtx *, uint32_t address) {
    const auto result = runtime().read8(address);
    return result ? result.value : 0;
}

uint16_t rt_read16(M68KCtx *, uint32_t address) {
    const auto result = runtime().read16(address);
    return result ? result.value : 0;
}

uint32_t rt_read32(M68KCtx *, uint32_t address) {
    const auto result = runtime().read32(address);
    return result ? result.value : 0;
}

void rt_write8(M68KCtx *, uint32_t address, uint8_t value) {
    runtime().write8(address, value);
}
void rt_write16(M68KCtx *, uint32_t address, uint16_t value) {
    runtime().write16(address, value);
}
void rt_write32(M68KCtx *, uint32_t address, uint32_t value) {
    runtime().write32(address, value);
}

void rt_register_native(uint32_t image_mask, uint32_t address, NativeFn function) {
    runtime().register_native(image_mask, address, function);
}

void rt_register_override(uint32_t address, NativeFn function) {
    rt_register_native(BENEFACTOR_IMAGE_MASK_MAIN | BENEFACTOR_IMAGE_MASK_TITLE |
                           BENEFACTOR_IMAGE_MASK_CREDITS,
                       address, function);
}

void rt_register_override_gp(uint32_t address, NativeFn function) {
    rt_register_native(BENEFACTOR_IMAGE_MASK_GAMEPLAY, address, function);
}

void rt_register_override_title(uint32_t address, NativeFn function) {
    rt_register_native(BENEFACTOR_IMAGE_MASK_TITLE, address, function);
}

void rt_register_replacement(uint32_t address, NativeFn function) {
    runtime().register_native(BENEFACTOR_IMAGE_MASK_MAIN | BENEFACTOR_IMAGE_MASK_TITLE |
                                  BENEFACTOR_IMAGE_MASK_CREDITS,
                              address, function, true);
}

void rt_register_replacement_gp(uint32_t address, NativeFn function) {
    runtime().register_native(BENEFACTOR_IMAGE_MASK_GAMEPLAY, address, function, true);
}

void rt_register_replacement_title(uint32_t address, NativeFn function) {
    runtime().register_native(BENEFACTOR_IMAGE_MASK_TITLE, address, function, true);
}

int rt_host_calls_waiting(void) {
    return runtime().host_calls_waiting();
}

int rt_native_depth(void) {
    return static_cast<int>(Runtime::frames().entries.size());
}

void rt_abandon_run(void) {
    /* Not a std::exception, so that no handler for a failure can stop it. */
    throw RunAbandoned{}; // NOLINT(bugprone-std-exception-baseclass)
}

int rt_run(M68KCtx *ctx, BenefactorImageIdentity image, uint32_t address) {
    try {
        rt_call(ctx, image, address);
        return 1;
    } catch (const RunAbandoned &) {
        return 0;
    }
}

void rt_context_bind(M68KCtx *ctx) {
    runtime().bind(ctx);
}

void rt_context_reset(M68KCtx *ctx, BenefactorImageKind kind) {
    runtime().reset(ctx, kind);
}

void rt_activate_image(M68KCtx *ctx, BenefactorImageKind kind) {
    runtime().activate(kind);
    if (ctx != nullptr) {
        runtime().bind(ctx);
    }
}

void rt_call(M68KCtx *ctx, BenefactorImageIdentity image, uint32_t address) {
    runtime().require_image(image);
    if (ctx != nullptr) {
        rt_context_bind(ctx);
    }
    const auto exit = runtime().execute(address);
    log_exit("execute", address, exit);
    if (exit.hand_off_to_host && Runtime::inside_native()) {
        runtime().exit_to_host();
    }
}

void rt_call_until(M68KCtx *ctx, BenefactorImageIdentity image, uint32_t stop) {
    runtime().require_image(image);
    if (ctx != nullptr) {
        rt_context_bind(ctx);
    }
    const auto exit = runtime().execute_until(stop);
    log_exit("execute until", stop, exit);
    if (exit.hand_off_to_host) {
        runtime().exit_to_host();
    }
}

void rt_continue_original(M68KCtx *ctx, BenefactorImageIdentity image) {
    runtime().require_image(image);
    if (ctx != nullptr) {
        rt_context_bind(ctx);
    }
    runtime().continue_original();
}

void rt_call_interrupt(M68KCtx *ctx, BenefactorImageIdentity image, uint32_t address) {
    runtime().require_image(image);
    if (ctx != nullptr) {
        rt_context_bind(ctx);
    }
    log_exit("interrupt", address, runtime().call_interrupt(address));
}

void rt_jump(M68KCtx *ctx, BenefactorImageIdentity image, uint32_t address) {
    runtime().require_image(image);
    if (ctx != nullptr) {
        rt_context_bind(ctx);
    }
    /* Native overrides return to the executor after this function returns.
     * Mutate that frame's PC instead of recursively starting a second PUAE
     * step; the embedded core owns one architectural context and is not
     * reentrant. */
    runtime().continue_from_native(address);
}

void rt_exit_to_host(M68KCtx *ctx) {
    if (ctx != nullptr) {
        rt_context_bind(ctx);
    }
    runtime().exit_to_host();
}

int rt_return_from_native(M68KCtx *ctx) {
    if (ctx != nullptr) {
        rt_context_bind(ctx);
    }
    return runtime().return_from_native();
}

int rt_init(const char *, uint32_t, uint32_t) {
    if (g_runtime) {
        return -1;
    }
    const int result = boundary([] {
        g_runtime = std::make_unique<Runtime>();
        g_runtime->install_breakpoint_handler();
        g_runtime->activate(BENEFACTOR_IMAGE_MAIN);
        g_mem = g_runtime->bytes.data();
    });
    if (result != 0) {
        g_runtime.reset();
    }
    return result;
}

void rt_fini(void) {
    g_mem = nullptr;
    g_runtime.reset();
}

int rt_has_guest_code(BenefactorImageIdentity image, uint32_t address) {
    return g_runtime != nullptr && runtime().image_matches(image) &&
           address < BENEFACTOR_GUEST_MEMORY_SIZE;
}

size_t rt_state_size(void) {
    return sizeof(RuntimeState);
}

void rt_state_save(void *destination) {
    RuntimeState state;
    runtime().save_state(state);
    std::memcpy(destination, &state, sizeof state);
}

void rt_state_load(M68KCtx *ctx, const void *source) {
    RuntimeState state;
    std::memcpy(&state, source, sizeof state);
    runtime().load_state(state);
    runtime().bind(ctx);
}

void rt_chip_rwatch_add(uint32_t, uint32_t) {
}
void rt_chip_rwatch_clear(void) {
}
void rt_chip_watch_add(uint32_t, uint32_t) {
}
void rt_chip_watch_clear(void) {
}
uint32_t rt_get_last_insn(void) {
    return runtime().last_pc.load(std::memory_order_relaxed);
}
uint32_t rt_get_active_call_address(void) {
    return runtime().last_call_address.load(std::memory_order_relaxed);
}
uint32_t rt_get_pc(void) {
    return g_runtime ? g_runtime->executor.state().pc : 0u;
}

/* Breakpoints. The executor owns the set and checks it once per instruction;
 * these only forward, so there is one place a breakpoint can be recorded. See
 * src/port/debug/debugger.h for what stops the game when one is reached. */
int rt_set_breakpoint(uint32_t address) {
    if (g_runtime == nullptr) {
        return 0;
    }
    return g_runtime->executor.set_breakpoint(address) ? 1 : 0;
}

int rt_clear_breakpoint(uint32_t address) {
    if (g_runtime == nullptr) {
        return 0;
    }
    return g_runtime->executor.clear_breakpoint(address) ? 1 : 0;
}

void rt_clear_breakpoints(void) {
    if (g_runtime != nullptr) {
        g_runtime->executor.clear_breakpoints();
    }
}

int rt_breakpoints(uint32_t *addresses, int capacity) {
    if (g_runtime == nullptr || addresses == nullptr || capacity <= 0) {
        return 0;
    }
    return static_cast<int>(
        g_runtime->executor.breakpoints(addresses, static_cast<std::size_t>(capacity)));
}

int rt_breakpoint_capacity(void) {
    return static_cast<int>(amigaport::Executor::breakpoint_capacity());
}

void rt_cpu_registers(uint32_t *data, uint32_t *address, uint32_t *program_counter,
                      uint16_t *status) {
    if (g_runtime == nullptr) {
        return;
    }
    const auto &cpu = g_runtime->executor.state();
    for (std::size_t index = 0; index < 8; ++index) {
        if (data != nullptr) {
            data[index] = cpu.data[index];
        }
        if (address != nullptr) {
            address[index] = cpu.address[index];
        }
    }
    if (program_counter != nullptr) {
        *program_counter = cpu.pc;
    }
    if (status != nullptr) {
        *status = cpu.sr;
    }
}

uint64_t rt_get_guest_cycles(void) {
    return g_runtime ? g_runtime->guest_cycles() : 0u;
}

/* Charge guest time for work the host performs instantly on the guest's behalf.
 * The blitter is the case that matters: on hardware a blit occupies the bus for
 * a computed number of cycles and the game's WaitBlit spins for exactly that
 * long. Completing it for free made every blitter-paced screen run as fast as
 * the host could interpret. */
void rt_add_guest_cycles(uint64_t cycles) {
    if (g_runtime) {
        g_runtime->add_guest_cycles(cycles);
    }
}

/* Raw halves of the guest clock, for diagnosing a clock that disagrees with the
 * work actually done: the folded base plus the live executor counter, which an
 * interrupt that never reaches its RTE rolls backwards. */
uint64_t rt_get_cycle_base(void) {
    return g_runtime ? g_runtime->cycle_base_value() : 0u;
}
uint64_t rt_get_cycles_elapsed(void) {
    return g_runtime ? g_runtime->cycles_elapsed_value() : 0u;
}

uint64_t rt_get_executed_instructions(void) {
    return g_runtime ? g_runtime->executed_instructions() : 0u;
}

int rt_insn_ring_snapshot(uint32_t *destination, int capacity) {
    if (g_runtime == nullptr || destination == nullptr || capacity <= 0) {
        return 0;
    }
    std::array<amigaport::ExecutionTraceEntry, 256> entries{};
    const std::size_t wanted =
        std::min<std::size_t>(static_cast<std::size_t>(capacity), entries.size());
    const std::size_t count = g_runtime->executor.recent_execution(entries.data(), wanted);
    for (std::size_t index = 0; index < count; ++index) {
        destination[index] = entries[index].pc;
    }
    return static_cast<int>(count);
}

int rt_insn_ring_entries(uint32_t *program_counters, uint16_t *opcodes, int capacity) {
    if (g_runtime == nullptr || program_counters == nullptr || capacity <= 0) {
        return 0;
    }
    std::array<amigaport::ExecutionTraceEntry, 256> entries{};
    const std::size_t wanted =
        std::min<std::size_t>(static_cast<std::size_t>(capacity), entries.size());
    const std::size_t count = g_runtime->executor.recent_execution(entries.data(), wanted);
    for (std::size_t index = 0; index < count; ++index) {
        program_counters[index] = entries[index].pc;
        if (opcodes != nullptr) {
            opcodes[index] = entries[index].opcode;
        }
    }
    return static_cast<int>(count);
}

int rt_recent_snapshot(uint32_t *destination, int capacity) {
    return g_runtime ? g_runtime->recent_calls(destination, capacity) : 0;
}

} // extern "C"
