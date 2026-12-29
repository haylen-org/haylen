#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics {

class ComputeProgram;
class FrameComposer;

// The algorithms that compute programs run over the 32-bit numbers of storage buffers: sorts, sums of prefixes, reductions, compactions and histograms. `FrameComposer::getAlgorithms` hands out the one of the frames. Every call queues its dispatches in the frame, in the order of the calls and of `FrameComposer::dispatch`, so a dispatch before it writes the numbers that it works on and a dispatch or a draw after it reads the result, and no number travels to the CPU. A buffer that a call writes has the update `Dynamic`. Every call throws `std::runtime_error` with the refusal of the device, `std::invalid_argument` with a sentence that names the buffer or the option for what it cannot take, and `std::logic_error` once the frame renders.
class GpuAlgorithms final {
  public:
    // The most numbers that a bitonic sort takes in one dispatch, where a radix sort takes many whatever the count.
    static constexpr std::size_t kSortBlock = 256;

    // What the 32 bits of each number hold.
    enum class Type : std::uint8_t {
        Uint,
        Int,
        Float,
    };

    enum class Operation : std::uint8_t {
        Sum,
        Minimum,
        Maximum,
    };

    // How a sort works. `Radix` keeps equal keys in their order and takes the same time for any keys. `Bitonic` compares the keys in place, without buffers of its own for the keys, and leaves equal keys in any order. `Counting` sorts small integers, such as the cells of a grid, in one pass, leaves equal keys in any order and tells where the keys of each number start.
    enum class SortMethod : std::uint8_t {
        Radix,
        Bitonic,
        Counting,
    };

    // The values move with their keys. The count is the first numbers of the keys to sort, every one without it.
    struct SortOptions {
        Buffer values{};
        std::optional<std::size_t> count{};
        SortMethod method = SortMethod::Radix;
        Type type = Type::Uint;
        bool descending = false;

        // The lowest bits of the keys of the type `Uint` that a radix sort reads, so small keys sort in less time.
        int bits = 32;

        // For a counting sort, the count of the numbers that keys take from 0, and a buffer of one number more, which takes the place where the keys of each number start and, one place after it, where they end.
        std::size_t keyCount = 0;
        Buffer starts{};
    };

    // An inclusive scan adds each number to its own sum. The target takes the sums and the numbers keep their buffer, which takes them itself without a target.
    struct ScanOptions {
        Buffer target{};
        std::optional<std::size_t> count{};
        Type type = Type::Uint;
        bool inclusive = false;
    };

    // The offset is the place of the result in its target, in bytes.
    struct ReduceOptions {
        std::optional<std::size_t> count{};
        Type type = Type::Uint;
        Operation operation = Operation::Sum;
        std::size_t offset = 0;
    };

    // Without a source, the target takes the indices of the flags. The counter takes how many numbers the target holds, at an offset in bytes, such as the instances of an indirect draw.
    struct CompactOptions {
        Buffer source{};
        std::optional<std::size_t> count{};
        Buffer counter{};
        std::size_t counterOffset = 0;
    };

    // The range that the bins share, from its first number to its last one, and the count of the bins, every number of the target without it.
    struct HistogramOptions {
        std::optional<std::size_t> count{};
        Type type = Type::Float;
        float minimum = 0.0F;
        float maximum = 1.0F;
        std::optional<std::size_t> bins{};
    };

    explicit GpuAlgorithms(FrameComposer& composer);
    ~GpuAlgorithms();

    GpuAlgorithms(const GpuAlgorithms&) = delete;
    GpuAlgorithms& operator=(const GpuAlgorithms&) = delete;

    // Why the device runs none of them, such as a device of WebGL2 without compute programs, in a sentence, or nothing when it runs them.
    [[nodiscard]] static std::optional<std::string> getRefusal(const gpu::Device::Capabilities& capabilities);

    // Whether the programs of the algorithms compiled, so no call of them waits. The first call starts the compiles in the background, where the graphics API allows it, and a call of an algorithm before they ended compiles its programs on the spot. Throws `std::runtime_error` on a device that runs none of them, and with the sentence of a program that does not compile.
    [[nodiscard]] bool isReady();

    // Sorts the keys in their buffer, the lowest first or the highest when the order is descending. Floats sort by their value.
    void sort(const Buffer& keys, const SortOptions& options);

    // Writes, for each number, the sum of the numbers before it.
    void scan(const Buffer& numbers, const ScanOptions& options);

    // Writes the sum, the lowest or the highest of the numbers into the target. No numbers give 0 for a sum, and the last number of the type in the other direction for the lowest and the highest.
    void reduce(const Buffer& numbers, const Buffer& target, const ReduceOptions& options);

    // Writes the numbers of the source whose flag is not 0 into the target one after the other, in their order. The target holds as many numbers as the flags, and the ones past the last that it takes keep what they held.
    void compact(const Buffer& flags, const Buffer& target, const CompactOptions& options);

    // Writes how many numbers fall into each bin of the range. A number on the border of two bins falls into the higher one, one at the end of the range into the last one and one beyond the range into none.
    void histogram(const Buffer& numbers, const Buffer& target, const HistogramOptions& options);

    // Writes the blocks of the numbers of the queued dispatches, which the composer calls in the frame that runs them.
    void upload();

    // Lets the next frame take the blocks of the numbers of its dispatches again, which the composer calls once a frame ended.
    void finishFrame() noexcept;

  private:
    // The numbers that a dispatch of 1024 numbers, or of 256 for the blocks of a bitonic sort, takes in each workgroup.
    static constexpr std::size_t kBlock = 1024;
    static constexpr std::size_t kDigits = 16;
    static constexpr int kDigitBits = 4;
    static constexpr int kInvocations = 128;
    static constexpr int kStorageBuffers = 5;

    // The dispatches whose uniform blocks one buffer holds.
    static constexpr std::size_t kChunkBlocks = 128;

    // The levels of sums over a buffer, each with a number for a block of the level before, which end once one block holds a level.
    static constexpr std::size_t kLevels = 3;

    // The uniform block `algorithms_run`.
    struct Run {
        std::array<std::int32_t, 4> counts{};
        std::array<std::uint32_t, 4> modes{};
        std::array<float, 4> range{};
    };

    // The buffers of a dispatch by the bindings of the programs, which each take the ones they name.
    struct Resources {
        Buffer flags{};
        Buffer source{};
        Buffer values{};
        Buffer sums{};
        Buffer starts{};
        Buffer target{};
        Buffer moved{};
    };

    static constexpr std::array<std::pair<std::string_view, Buffer Resources::*>, 7> kBindings{{
        {"algorithms_flags", &Resources::flags},
        {"algorithms_source", &Resources::source},
        {"algorithms_values", &Resources::values},
        {"algorithms_sums", &Resources::sums},
        {"algorithms_starts", &Resources::starts},
        {"algorithms_target", &Resources::target},
        {"algorithms_moved", &Resources::moved},
    }};

    // The levels over a buffer, the numbers themselves first.
    struct Levels {
        std::array<Buffer, kLevels> buffers;
        std::array<std::size_t, kLevels> counts{};
        std::size_t top = 0;
    };

    struct Programs;

    [[nodiscard]] static std::size_t divide(std::size_t value, std::size_t size) noexcept;
    [[nodiscard]] static std::uint32_t getIdentity(Operation operation, Type type) noexcept;

    // The first numbers that a call works on, checked against the buffer and the dispatches of the device.
    [[nodiscard]] std::size_t readCount(const Buffer& buffer, std::string_view name, const std::optional<std::size_t>& count, std::size_t block = kBlock) const;
    void checkCount(std::size_t count, std::string_view name, std::size_t block) const;
    static void checkBuffer(const Buffer& buffer, std::string_view name, std::size_t count, bool written);
    static void checkOffset(const Buffer& buffer, std::string_view name, std::size_t offset);
    static void checkApart(std::span<const Buffer> buffers);

    [[nodiscard]] const Programs& getPrograms();
    [[nodiscard]] Buffer grow(Buffer& buffer, std::size_t count) const;
    void run(const ComputeProgram& program, const Resources& resources, const Run& block, std::size_t groups);
    void fill(const Buffer& target, std::size_t count, std::uint32_t word);
    void copy(const Buffer& source, const Buffer& target, std::size_t count, bool flags);

    // Reduces the buffer level by level until one block holds the numbers of the last level, which `writeTotal` then reduces into a number of a buffer and `scanLevels` turns back into the sums of every level.
    [[nodiscard]] Levels reduceLevels(const Buffer& numbers, std::size_t count, Type type, Operation operation);
    void writeTotal(const Levels& levels, const Buffer& target, std::size_t offset, Type type, Operation operation);
    void scanLevels(const Levels& levels, Type type, bool inclusive);

    void sortRadix(const Buffer& keys, const Buffer& values, std::size_t count, const SortOptions& options);
    void sortBitonic(const Buffer& keys, const Buffer& values, std::size_t count, const SortOptions& options);
    void sortCounting(const Buffer& keys, const Buffer& values, std::size_t count, const SortOptions& options);

    FrameComposer& composer;
    std::unique_ptr<Programs> programs;

    // The buffers that every call of a frame shares, since its dispatches run one after another. They grow to the largest call.
    std::array<Buffer, kLevels> sums;
    Buffer table;
    Buffer spareKeys;
    Buffer spareValues;
    Buffer unusedValues;
    Buffer marks;

    // The uniform blocks of the queued dispatches, each in its slot, and the buffers that hold them in the frame that runs the dispatches.
    std::vector<std::byte> settings;
    std::vector<Buffer> chunks;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::GpuAlgorithms::Type> : EnumTable<haylen::graphics::GpuAlgorithms::Type> {
    static constexpr std::array<Entry, 3> kNames{{{"uint", Value::Uint}, {"int", Value::Int}, {"float", Value::Float}}};
};

template <> struct EnumNames<haylen::graphics::GpuAlgorithms::Operation> : EnumTable<haylen::graphics::GpuAlgorithms::Operation> {
    static constexpr std::array<Entry, 3> kNames{{{"sum", Value::Sum}, {"minimum", Value::Minimum}, {"maximum", Value::Maximum}}};
};

template <> struct EnumNames<haylen::graphics::GpuAlgorithms::SortMethod> : EnumTable<haylen::graphics::GpuAlgorithms::SortMethod> {
    static constexpr std::array<Entry, 3> kNames{{{"radix", Value::Radix}, {"bitonic", Value::Bitonic}, {"counting", Value::Counting}}};
};

} // namespace haylen::core
