#include "haylen/graphics/GpuAlgorithms.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <stdexcept>

#include "core/EmbeddedFiles.hpp"
#include "graphics/DeviceState.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {

struct GpuAlgorithms::Programs {
    Programs(Device& device, const Shader& shader) : fill(device, shader, "algorithms_fill"), copy(device, shader, "algorithms_copy"), reduce(device, shader, "algorithms_reduce"), scan(device, shader, "algorithms_scan"), compact(device, shader, "algorithms_compact"), histogram(device, shader, "algorithms_histogram"), digits(device, shader, "algorithms_digits"), scatter(device, shader, "algorithms_scatter"), bitonicBlock(device, shader, "algorithms_bitonic_block"), bitonicStep(device, shader, "algorithms_bitonic_step"), tally(device, shader, "algorithms_tally"), place(device, shader, "algorithms_place") {}

    ComputeProgram fill;
    ComputeProgram copy;
    ComputeProgram reduce;
    ComputeProgram scan;
    ComputeProgram compact;
    ComputeProgram histogram;
    ComputeProgram digits;
    ComputeProgram scatter;
    ComputeProgram bitonicBlock;
    ComputeProgram bitonicStep;
    ComputeProgram tally;
    ComputeProgram place;

    // Every program is asked, so all of them compile side by side.
    [[nodiscard]] bool areReady(Device& device) const {
        bool ready = true;
        for (const ComputeProgram* program : {&fill, &copy, &reduce, &scan, &compact, &histogram, &digits, &scatter, &bitonicBlock, &bitonicStep, &tally, &place}) {
            ready = program->isReady(device) && ready;
        }

        return ready;
    }
};

GpuAlgorithms::GpuAlgorithms(FrameComposer& owner) : composer(owner) {}

GpuAlgorithms::~GpuAlgorithms() = default;

std::optional<std::string> GpuAlgorithms::getRefusal(const gpu::Device::Capabilities& capabilities) {
    if (!capabilities.compute) {
        return "The graphics API of this device runs no compute programs, which the algorithms over buffers need. Work on the numbers on the CPU instead, such as in a job.";
    }

    if (capabilities.maxComputeStorageBuffers < kStorageBuffers || capabilities.maxWorkgroupInvocations < kInvocations) {
        return std::format("The algorithms over buffers need compute programs that bind {} storage buffers and run {} invocations in a workgroup, and those of this device bind {} and run {}. Work on the numbers on the CPU instead, such as in a job.", kStorageBuffers, kInvocations, capabilities.maxComputeStorageBuffers, capabilities.maxWorkgroupInvocations);
    }

    return std::nullopt;
}

bool GpuAlgorithms::isReady() {
    if (const std::optional<std::string> refusal = getRefusal(composer.getDevice().getGpu().getCapabilities())) {
        throw std::runtime_error(*refusal);
    }

    return getPrograms().areReady(composer.getDevice());
}

void GpuAlgorithms::sort(const Buffer& keys, const SortOptions& options) {
    const QueuedWork::Batch batch(composer.getDevice().state->work);
    const bool counting = options.method == SortMethod::Counting;
    const std::size_t count = readCount(keys, "keys", options.count, options.method == SortMethod::Bitonic ? kSortBlock : kBlock);
    checkBuffer(keys, "keys", count, true);
    if (options.values.isValid()) {
        checkBuffer(options.values, "values", count, true);
    }

    if (options.bits < 1 || options.bits > 32 || (options.bits < 32 && (options.type != Type::Uint || options.method != SortMethod::Radix))) {
        throw std::invalid_argument("The \"bits\" of a sort are from 1 to 32, and fewer than 32 only for a radix sort of keys of the type \"uint\".");
    }

    if (counting && (options.type != Type::Uint || options.descending || options.keyCount == 0)) {
        throw std::invalid_argument("A counting sort takes keys of the type \"uint\" from 0 up to a \"keyCount\" and sorts the lowest first.");
    }

    if (!counting && (options.keyCount != 0 || options.starts.isValid())) {
        throw std::invalid_argument("Only a counting sort takes a \"keyCount\" and \"starts\".");
    }

    checkCount(options.keyCount, "keyCount", kBlock);
    if (options.starts.isValid()) {
        checkBuffer(options.starts, "starts", options.keyCount + 1, true);
    }

    checkApart(std::array{keys, options.values, options.starts});
    const Buffer values = options.values.isValid() ? options.values : grow(unusedValues, count);
    if (options.method == SortMethod::Radix) {
        sortRadix(keys, values, count, options);
    } else if (options.method == SortMethod::Bitonic) {
        sortBitonic(keys, values, count, options);
    } else {
        sortCounting(keys, values, count, options);
    }
}

void GpuAlgorithms::scan(const Buffer& numbers, const ScanOptions& options) {
    const QueuedWork::Batch batch(composer.getDevice().state->work);
    const std::size_t count = readCount(numbers, "numbers", options.count);
    const bool moves = options.target.isValid() && options.target != numbers;
    const Buffer& target = moves ? options.target : numbers;
    checkBuffer(target, moves ? "target" : "numbers", count, true);
    if (moves) {
        copy(numbers, target, count, false);
    }

    scanLevels(reduceLevels(target, count, options.type, Operation::Sum), options.type, options.inclusive);
}

void GpuAlgorithms::reduce(const Buffer& numbers, const Buffer& target, const ReduceOptions& options) {
    const QueuedWork::Batch batch(composer.getDevice().state->work);
    const std::size_t count = readCount(numbers, "numbers", options.count);
    checkOffset(target, "target", options.offset);
    checkApart(std::array{numbers, target});
    writeTotal(reduceLevels(numbers, count, options.type, options.operation), target, options.offset, options.type, options.operation);
}

// The sum of the flags before each number is its place in the target.
void GpuAlgorithms::compact(const Buffer& flags, const Buffer& target, const CompactOptions& options) {
    const QueuedWork::Batch batch(composer.getDevice().state->work);
    const std::size_t count = readCount(flags, "flags", options.count);
    checkBuffer(target, "target", count, true);
    if (options.source.isValid()) {
        checkBuffer(options.source, "source", count, false);
    }

    if (options.counter.isValid()) {
        checkOffset(options.counter, "counter", options.counterOffset);
    }

    checkApart(std::array{flags, target, options.counter});
    checkApart(std::array{options.source, target, options.counter});
    const Buffer places = grow(marks, count);
    copy(flags, places, count, true);
    const Levels levels = reduceLevels(places, count, Type::Uint, Operation::Sum);
    if (options.counter.isValid()) {
        writeTotal(levels, options.counter, options.counterOffset, Type::Uint, Operation::Sum);
    }

    scanLevels(levels, Type::Uint, false);
    const bool indices = !options.source.isValid();
    const Run block{.counts = {static_cast<std::int32_t>(count)}, .modes = {0, 0, 0, indices ? 1U : 0U}};
    run(getPrograms().compact, {.flags = flags, .source = indices ? flags : options.source, .sums = places, .target = target}, block, divide(count, kBlock));
}

void GpuAlgorithms::histogram(const Buffer& numbers, const Buffer& target, const HistogramOptions& options) {
    const QueuedWork::Batch batch(composer.getDevice().state->work);
    const std::size_t count = readCount(numbers, "numbers", options.count);
    const std::size_t bins = readCount(target, "target", options.bins);
    checkBuffer(target, "target", bins, true);
    checkApart(std::array{numbers, target});
    if (bins == 0 || !std::isfinite(options.minimum) || !std::isfinite(options.maximum) || options.maximum <= options.minimum) {
        throw std::invalid_argument("A histogram takes at least one bin and a \"maximum\" above its \"minimum\".");
    }

    fill(target, bins, 0);
    const float scale = static_cast<float>(bins) / (options.maximum - options.minimum);
    const Run block{.counts = {static_cast<std::int32_t>(count), 0, static_cast<std::int32_t>(bins)}, .modes = {static_cast<std::uint32_t>(options.type)}, .range = {options.minimum, options.maximum, scale}};
    run(getPrograms().histogram, {.source = numbers, .target = target}, block, divide(count, kBlock));
}

// A buffer of a stream holds only what its frame wrote, and the queued dispatches may wait for a later one.
void GpuAlgorithms::upload() {
    constexpr std::size_t kChunkBytes = kChunkBlocks * gpu::Device::kUniformBufferAlignment;
    const std::span<const std::byte> queued = settings;
    for (std::size_t begin = 0; begin < queued.size(); begin += kChunkBytes) {
        composer.getDevice().writeBuffer(chunks[begin / kChunkBytes], 0, queued.subspan(begin, std::min(kChunkBytes, queued.size() - begin)));
    }
}

void GpuAlgorithms::finishFrame() noexcept {
    settings.clear();
}

std::size_t GpuAlgorithms::divide(std::size_t value, std::size_t size) noexcept {
    return (value + size - 1) / size;
}

std::uint32_t GpuAlgorithms::getIdentity(Operation operation, Type type) noexcept {
    if (operation == Operation::Sum) {
        return 0;
    }

    const bool minimum = operation == Operation::Minimum;
    if (type == Type::Float) {
        return minimum ? 0x7F800000U : 0xFF800000U;
    }

    const std::uint32_t highest = type == Type::Int ? 0x7FFFFFFFU : 0xFFFFFFFFU;
    return minimum ? highest : ~highest;
}

std::size_t GpuAlgorithms::readCount(const Buffer& buffer, std::string_view name, const std::optional<std::size_t>& count, std::size_t block) const {
    if (const std::optional<std::string> refusal = getRefusal(composer.getDevice().getGpu().getCapabilities())) {
        throw std::runtime_error(*refusal);
    }

    checkBuffer(buffer, name, count.value_or(0), false);
    const std::size_t numbers = count.value_or(buffer.getSize() / sizeof(std::uint32_t));
    checkCount(numbers, name, block);
    return numbers;
}

void GpuAlgorithms::checkCount(std::size_t count, std::string_view name, std::size_t block) const {
    const std::size_t most = static_cast<std::size_t>(composer.getDevice().getGpu().getCapabilities().maxWorkgroupCount) * block;
    if (count > most) {
        throw std::invalid_argument(std::format("An algorithm takes up to {} for the count of the \"{}\" on this device, not {}.", most, name, count));
    }
}

void GpuAlgorithms::checkBuffer(const Buffer& buffer, std::string_view name, std::size_t count, bool written) {
    if (!buffer.isValid() || !buffer.getUsage().storage) {
        throw std::invalid_argument(std::format("An algorithm takes a buffer with the \"storage\" usage for the \"{}\".", name));
    }

    if (buffer.getSize() / sizeof(std::uint32_t) < count) {
        throw std::invalid_argument(std::format("The buffer of the \"{}\" holds {} numbers of 32 bits, and the algorithm needs {}.", name, buffer.getSize() / sizeof(std::uint32_t), count));
    }

    if (written && buffer.getUpdate() != Buffer::Update::Dynamic) {
        throw std::invalid_argument(std::format("An algorithm writes the buffer of the \"{}\", which must have the update \"dynamic\".", name));
    }
}

void GpuAlgorithms::checkOffset(const Buffer& buffer, std::string_view name, std::size_t offset) {
    if (offset % sizeof(std::uint32_t) != 0) {
        throw std::invalid_argument(std::format("The offset of a number in the \"{}\" is a multiple of 4 bytes, not {}.", name, offset));
    }

    checkBuffer(buffer, name, offset / sizeof(std::uint32_t) + 1, true);
}

void GpuAlgorithms::checkApart(std::span<const Buffer> buffers) {
    for (std::size_t index = 0; index < buffers.size(); ++index) {
        const std::span<const Buffer> others = buffers.subspan(index + 1);
        if (buffers[index].isValid() && std::ranges::find(others, buffers[index]) != others.end()) {
            throw std::invalid_argument("An algorithm takes a buffer of its own for each of its options, and one buffer serves two of them.");
        }
    }
}

const GpuAlgorithms::Programs& GpuAlgorithms::getPrograms() {
    if (!programs) {
        programs = std::make_unique<Programs>(composer.getDevice(), Shader::parse(core::EmbeddedFiles::getAlgorithmsShader(), "algorithms"));
    }

    return *programs;
}

// The dispatches that the frame queued keep the smaller buffer that they took.
Buffer GpuAlgorithms::grow(Buffer& buffer, std::size_t count) const {
    const std::size_t size = std::max<std::size_t>(count, 1) * sizeof(std::uint32_t);
    if (!buffer.isValid() || buffer.getSize() < size) {
        buffer = composer.getDevice().createBuffer(size, {.usage = {.storage = true}, .update = Buffer::Update::Dynamic, .label = "haylen-algorithms", .announcesLoss = false});
    }

    return buffer;
}

// Every dispatch of a frame reads a block of its own, since the writes of a frame all reach the GPU before its dispatches run.
void GpuAlgorithms::run(const ComputeProgram& program, const Resources& resources, const Run& block, std::size_t groups) {
    if (groups == 0) {
        return;
    }

    Device& device = composer.getDevice();
    const std::size_t slot = settings.size() / gpu::Device::kUniformBufferAlignment;
    const std::size_t chunk = slot / kChunkBlocks;
    if (chunk == chunks.size()) {
        chunks.push_back(device.createBuffer(kChunkBlocks * gpu::Device::kUniformBufferAlignment, {.usage = {.uniform = true}, .update = Buffer::Update::Stream, .label = "haylen-algorithms-runs"}));
    }

    static_assert(sizeof(Run) <= gpu::Device::kUniformBufferAlignment, "The block of a dispatch fits its slot.");
    const std::size_t offset = slot % kChunkBlocks * gpu::Device::kUniformBufferAlignment;
    settings.resize(settings.size() + gpu::Device::kUniformBufferAlignment);
    std::memcpy(settings.data() + slot * gpu::Device::kUniformBufferAlignment, &block, sizeof(block));

    ComputeProgram::Dispatch dispatch;
    dispatch.groups = {static_cast<int>(groups), 1, 1};
    const std::vector<ComputeProgram::Binding>& bindings = program.getBindings(device);
    for (std::size_t place = 0; place < bindings.size(); ++place) {
        const auto named = std::ranges::find(kBindings, std::string_view(bindings[place].name), &std::pair<std::string_view, Buffer Resources::*>::first);
        if (named == kBindings.end()) {
            dispatch.resources[place] = {.buffer = chunks[chunk], .offset = offset};
        } else {
            dispatch.resources[place].buffer = resources.*named->second;
        }
    }

    composer.dispatch(program, dispatch);
}

void GpuAlgorithms::fill(const Buffer& target, std::size_t count, std::uint32_t word) {
    run(getPrograms().fill, {.target = target}, {.counts = {static_cast<std::int32_t>(count)}, .modes = {0, 0, word}}, divide(count, kBlock));
}

void GpuAlgorithms::copy(const Buffer& source, const Buffer& target, std::size_t count, bool flags) {
    run(getPrograms().copy, {.source = source, .target = target}, {.counts = {static_cast<std::int32_t>(count)}, .modes = {0, 0, 0, flags ? 1U : 0U}}, divide(count, kBlock));
}

GpuAlgorithms::Levels GpuAlgorithms::reduceLevels(const Buffer& numbers, std::size_t count, Type type, Operation operation) {
    Levels levels;
    levels.buffers[0] = numbers;
    levels.counts[0] = count;
    while (levels.counts[levels.top] > kBlock) {
        const Buffer& source = levels.buffers[levels.top];
        const std::size_t held = levels.counts[levels.top];
        const std::size_t blocks = divide(held, kBlock);
        const Buffer target = grow(sums[levels.top], blocks);
        const Run block{.counts = {static_cast<std::int32_t>(held)}, .modes = {static_cast<std::uint32_t>(type), static_cast<std::uint32_t>(operation), getIdentity(operation, type)}};
        run(getPrograms().reduce, {.source = source, .target = target}, block, blocks);
        ++levels.top;
        levels.buffers[levels.top] = target;
        levels.counts[levels.top] = blocks;
    }

    return levels;
}

void GpuAlgorithms::writeTotal(const Levels& levels, const Buffer& target, std::size_t offset, Type type, Operation operation) {
    const Run block{.counts = {static_cast<std::int32_t>(levels.counts[levels.top]), 0, static_cast<std::int32_t>(offset / sizeof(std::uint32_t))}, .modes = {static_cast<std::uint32_t>(type), static_cast<std::uint32_t>(operation), getIdentity(operation, type)}};
    run(getPrograms().reduce, {.source = levels.buffers[levels.top], .target = target}, block, 1);
}

// The last level starts from 0, and each level before it from the sums of the level after it.
void GpuAlgorithms::scanLevels(const Levels& levels, Type type, bool inclusive) {
    for (std::size_t passed = 0; passed <= levels.top; ++passed) {
        const std::size_t level = levels.top - passed;
        const Buffer before = passed == 0 ? grow(sums[level], 1) : levels.buffers[level + 1];
        const Run block{.counts = {static_cast<std::int32_t>(levels.counts[level]), 0, passed == 0 ? 0 : 1}, .modes = {static_cast<std::uint32_t>(type), 0, 0, inclusive && level == 0 ? 1U : 0U}};
        run(getPrograms().scan, {.sums = before, .target = levels.buffers[level]}, block, divide(levels.counts[level], kBlock));
    }
}

// An even count of passes leaves the keys in their own buffer.
void GpuAlgorithms::sortRadix(const Buffer& keys, const Buffer& values, std::size_t count, const SortOptions& options) {
    const std::size_t blocks = divide(count, kBlock);
    const std::uint32_t type = static_cast<std::uint32_t>(options.type) + (options.descending ? 4U : 0U);
    const Buffer digits = grow(table, blocks * kDigits);
    Resources resources{.source = keys, .values = values, .sums = digits, .target = grow(spareKeys, count), .moved = grow(spareValues, count)};
    const int passes = (options.bits + 2 * kDigitBits - 1) / (2 * kDigitBits) * 2;
    for (int pass = 0; pass < passes; ++pass) {
        const Run block{.counts = {static_cast<std::int32_t>(count), static_cast<std::int32_t>(blocks), pass * kDigitBits}, .modes = {type}};
        run(getPrograms().digits, {.source = resources.source, .target = digits}, block, blocks);
        scanLevels(reduceLevels(digits, blocks * kDigits, Type::Uint, Operation::Sum), Type::Uint, false);
        run(getPrograms().scatter, resources, block, blocks);
        std::swap(resources.source, resources.target);
        std::swap(resources.values, resources.moved);
    }
}

// Each round merges sorted halves into blocks of twice their size: the first step compares each half with the other one turned around, and the next ones compare ever shorter distances until a workgroup holds them.
void GpuAlgorithms::sortBitonic(const Buffer& keys, const Buffer& values, std::size_t count, const SortOptions& options) {
    const std::uint32_t type = static_cast<std::uint32_t>(options.type) + (options.descending ? 4U : 0U);
    const Resources resources{.target = keys, .moved = values};
    Run block{.counts = {static_cast<std::int32_t>(count)}, .modes = {type}};
    run(getPrograms().bitonicBlock, resources, block, divide(count, kSortBlock));
    const std::size_t pairs = std::bit_ceil(count) / 2;
    for (std::size_t half = kSortBlock; half <= pairs; half *= 2) {
        for (std::size_t distance = half; distance >= kSortBlock; distance /= 2) {
            block.counts[2] = static_cast<std::int32_t>(distance);
            block.modes[3] = distance == half ? 1 : 0;
            run(getPrograms().bitonicStep, resources, block, divide(pairs, kBlock));
        }

        block.modes[3] = 1;
        run(getPrograms().bitonicBlock, resources, block, divide(count, kSortBlock));
    }
}

void GpuAlgorithms::sortCounting(const Buffer& keys, const Buffer& values, std::size_t count, const SortOptions& options) {
    const std::size_t places = options.keyCount + 1;
    const Buffer starts = options.starts.isValid() ? options.starts : grow(table, places);
    const std::size_t blocks = divide(count, kBlock);
    const Run block{.counts = {static_cast<std::int32_t>(count), 0, static_cast<std::int32_t>(options.keyCount)}};
    const Buffer sortedKeys = grow(spareKeys, count);
    const Buffer sortedValues = grow(spareValues, count);
    fill(starts, places, 0);
    run(getPrograms().tally, {.source = keys, .target = starts}, block, blocks);
    scanLevels(reduceLevels(starts, places, Type::Uint, Operation::Sum), Type::Uint, false);
    run(getPrograms().place, {.source = keys, .values = values, .starts = starts, .target = sortedKeys, .moved = sortedValues}, block, blocks);
    copy(sortedKeys, keys, count, false);
    if (options.values.isValid()) {
        copy(sortedValues, values, count, false);
    }
}

} // namespace haylen::graphics
