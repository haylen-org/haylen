#include "graphics/GpuAlgorithmsBinding.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics {

using haylen::graphics::Buffer;
using haylen::graphics::GpuAlgorithms;

GpuAlgorithms& GpuAlgorithmsBinding::getAlgorithms(lua_State* L) {
    haylen::graphics::FrameComposer& composer = lua::Runtime::getEngine(L).getFrameComposer();
    if (const std::optional<std::string> refusal = GpuAlgorithms::getRefusal(composer.getDevice().getGpu().getCapabilities())) {
        throw lua::CodedError("unsupported", *refusal);
    }

    return composer.getAlgorithms();
}

void GpuAlgorithmsBinding::readSize(const lua::Options& fields, const char* name, std::optional<std::size_t>& value) {
    std::optional<lua_Integer> read;
    fields.read(name, read);
    if (read && *read < 0) {
        throw std::invalid_argument(std::format("The option \"{}\" must not be negative.", name));
    }

    if (read) {
        value = static_cast<std::size_t>(*read);
    }
}

// Sorts the keys with `sortBuffer(keys, {values, count, method, type, descending, bits, keyCount, starts})`.
int GpuAlgorithmsBinding::sortBuffer(lua_State* L) {
    const Buffer keys = lua::Stack::read<Buffer>(L, 1);
    GpuAlgorithms::SortOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSortFields})) {
        std::optional<std::size_t> keyCount;
        fields->read("values", options.values);
        fields->read("method", options.method);
        fields->read("type", options.type);
        fields->read("descending", options.descending);
        fields->read("bits", options.bits);
        fields->read("starts", options.starts);
        readSize(*fields, "count", options.count);
        readSize(*fields, "keyCount", keyCount);
        options.keyCount = keyCount.value_or(0);
    }

    getAlgorithms(L).sort(keys, options);
    return 0;
}

// Sums the numbers before each one with `scanBuffer(numbers, {target, count, type, inclusive})`.
int GpuAlgorithmsBinding::scanBuffer(lua_State* L) {
    const Buffer numbers = lua::Stack::read<Buffer>(L, 1);
    GpuAlgorithms::ScanOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kScanFields})) {
        fields->read("target", options.target);
        fields->read("type", options.type);
        fields->read("inclusive", options.inclusive);
        readSize(*fields, "count", options.count);
    }

    getAlgorithms(L).scan(numbers, options);
    return 0;
}

// Reduces the numbers to one with `reduceBuffer(numbers, target, {operation, count, type, offset})`.
int GpuAlgorithmsBinding::reduceBuffer(lua_State* L) {
    const Buffer numbers = lua::Stack::read<Buffer>(L, 1);
    const Buffer target = lua::Stack::read<Buffer>(L, 2);
    GpuAlgorithms::ReduceOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kReduceFields})) {
        std::optional<std::size_t> offset;
        fields->read("type", options.type);
        fields->read("operation", options.operation);
        readSize(*fields, "count", options.count);
        readSize(*fields, "offset", offset);
        options.offset = offset.value_or(0);
    }

    getAlgorithms(L).reduce(numbers, target, options);
    return 0;
}

// Keeps the numbers whose flag is not 0 with `compactBuffer(flags, target, {source, count, counter, counterOffset})`.
int GpuAlgorithmsBinding::compactBuffer(lua_State* L) {
    const Buffer flags = lua::Stack::read<Buffer>(L, 1);
    const Buffer target = lua::Stack::read<Buffer>(L, 2);
    GpuAlgorithms::CompactOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kCompactFields})) {
        std::optional<std::size_t> offset;
        fields->read("source", options.source);
        fields->read("counter", options.counter);
        readSize(*fields, "count", options.count);
        readSize(*fields, "counterOffset", offset);
        options.counterOffset = offset.value_or(0);
    }

    getAlgorithms(L).compact(flags, target, options);
    return 0;
}

// Counts the numbers of each bin with `histogramBuffer(numbers, target, {minimum, maximum, bins, count, type})`.
int GpuAlgorithmsBinding::histogramBuffer(lua_State* L) {
    const Buffer numbers = lua::Stack::read<Buffer>(L, 1);
    const Buffer target = lua::Stack::read<Buffer>(L, 2);
    GpuAlgorithms::HistogramOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kHistogramFields})) {
        fields->read("type", options.type);
        fields->read("minimum", options.minimum);
        fields->read("maximum", options.maximum);
        readSize(*fields, "count", options.count);
        readSize(*fields, "bins", options.bins);
    }

    getAlgorithms(L).histogram(numbers, target, options);
    return 0;
}

// Tells whether the programs of the algorithms compiled with `bufferAlgorithmsReady()`.
int GpuAlgorithmsBinding::bufferAlgorithmsReady(lua_State* L) {
    lua::Stack::push(L, getAlgorithms(L).isReady());
    return 1;
}

} // namespace haylen::lua::graphics
