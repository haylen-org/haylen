#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "gpu/PipelineKey.hpp"

namespace haylen::gpu {

// The compiled code that a device keeps between runs for a graphics API that hands it over as bytes for each program, such as the program binaries of OpenGL and the bytecode of the compiler of Direct3D, under the keys of what each was made from. A device reads the store from its `PipelineFile` as it starts and writes it there once it holds something new. Every method may run on any thread.
class CodeStore final {
  public:
    // The code of one program or stage with the number of its format in the graphics API, or zero where the graphics API names none.
    struct Code {
        std::uint32_t format = 0;
        std::vector<std::byte> bytes{};

        friend bool operator==(const Code&, const Code&) = default;
    };

    // Takes the code that the bytes of a store hold. Bytes that hold no whole store, such as those of a damaged file, leave the store empty.
    explicit CodeStore(std::span<const std::byte> bytes = {});

    [[nodiscard]] std::optional<Code> find(const PipelineKey& key);
    void add(const PipelineKey& key, Code code);

    // Forgets code that the driver refused, so the program that compiles in its place takes the key.
    void remove(const PipelineKey& key);

    // The bytes of the store. A store that outgrew the limit gives only the code that this run used, so the code of programs that an app no longer has goes away.
    [[nodiscard]] std::vector<std::byte> toBytes(std::size_t limit) const;

  private:
    struct Entry {
        Code code;
        bool used = false;
    };

    using Entries = std::map<PipelineKey, Entry>;

    static constexpr std::uint32_t kSignature = 0x53434C48;
    static constexpr std::size_t kHeaderSize = 8;
    static constexpr std::size_t kEntrySize = 24;

    template <typename Value> [[nodiscard]] static Value readNumber(std::span<const std::byte> bytes, std::size_t offset) noexcept;
    template <typename Value> static void writeNumber(std::vector<std::byte>& bytes, Value value);
    [[nodiscard]] static Entries read(std::span<const std::byte> bytes);

    mutable std::mutex mutex;
    Entries entries;
};

} // namespace haylen::gpu
