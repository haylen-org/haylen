#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <vector>

#include "net/quic/Qpack.hpp"

// The entry point libFuzzer calls with each input it generates, which reads it as a field section of HTTP/3. A read may fail only as a section that the decoder refuses, and the fields of a section that decodes encode into a section that decodes to the same fields.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::net::Qpack;
    std::vector<Qpack::Field> fields;
    try {
        Qpack::decode(std::as_bytes(std::span(data, size)), fields, 16384);
    } catch (const Qpack::Error&) {
        return 0;
    }

    std::vector<std::byte> section;
    Qpack::encode(section, fields);
    std::vector<Qpack::Field> again;
    Qpack::decode(section, again, 16384);
    if (again.size() != fields.size()) {
        std::abort();
    }

    for (std::size_t index = 0; index < fields.size(); ++index) {
        if (again[index].name != fields[index].name || again[index].value != fields[index].value) {
            std::abort();
        }
    }
    return 0;
}
