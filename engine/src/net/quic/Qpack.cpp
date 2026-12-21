#include "net/quic/Qpack.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace haylen::net {

// Reads the integers and strings of a field section, whose prefix integers of RFC 7541 never take more bits than a value of 64 bits holds.
class Qpack::Reader final {
  public:
    explicit Reader(std::span<const std::byte> value) noexcept : bytes(value) {}

    [[nodiscard]] bool empty() const noexcept {
        return offset == bytes.size();
    }

    [[nodiscard]] std::uint8_t peek() const {
        if (empty()) {
            throw Error(Error::Problem::Truncated);
        }

        return std::to_integer<std::uint8_t>(bytes[offset]);
    }

    [[nodiscard]] std::uint64_t readInteger(unsigned prefix) {
        const std::uint64_t mask = (std::uint64_t{1} << prefix) - 1;
        std::uint64_t value = peek() & mask;
        ++offset;
        if (value < mask) {
            return value;
        }

        for (unsigned shift = 0;; shift += 7) {
            if (shift > kLastShift) {
                throw Error(Error::Problem::Integer);
            }

            const std::uint8_t next = peek();
            ++offset;
            const std::uint64_t part = static_cast<std::uint64_t>(next & 0x7FU) << shift;
            if ((part >> shift) != (next & 0x7FU) || value > std::numeric_limits<std::uint64_t>::max() - part) {
                throw Error(Error::Problem::Integer);
            }

            value += part;
            if ((next & 0x80U) == 0) {
                return value;
            }
        }
    }

    // A string is its Huffman flag, the bit above its prefix, its length and its bytes.
    [[nodiscard]] std::string readString(unsigned prefix) {
        const bool huffman = (peek() & (1U << prefix)) != 0;
        const std::uint64_t length = readInteger(prefix);
        if (length > bytes.size() - offset) {
            throw Error(Error::Problem::Truncated);
        }

        const std::span<const std::byte> text = bytes.subspan(offset, static_cast<std::size_t>(length));
        offset += text.size();
        if (huffman) {
            return decodeHuffman(text);
        }

        return {reinterpret_cast<const char*>(text.data()), text.size()};
    }

  private:
    static constexpr unsigned kLastShift = 63;

    std::span<const std::byte> bytes;
    std::size_t offset = 0;
};

Qpack::Error::Error(Problem value) : std::invalid_argument(value == Problem::Size ? "The HTTP/3 connection carried a header section larger than the one that Haylen takes." : "The HTTP/3 connection carried a header section that is damaged or needs a table that Haylen does not keep."), problem(value) {}

void Qpack::encode(std::vector<std::byte>& output, std::span<const Field> fields) {
    // The prefix holds the required insert count and the base, both 0 without a dynamic table.
    output.push_back(std::byte{0});
    output.push_back(std::byte{0});

    for (const Field& field : fields) {
        std::size_t named = kStaticTableSize;
        std::size_t exact = kStaticTableSize;
        for (std::size_t index = 0; index < kStaticTableSize && exact == kStaticTableSize; ++index) {
            if (kStaticTable[index].name != field.name) {
                continue;
            }

            named = std::min(named, index);
            if (kStaticTable[index].value == field.value) {
                exact = index;
            }
        }

        if (exact < kStaticTableSize) {
            writeInteger(output, 0xC0, 6, exact);
        } else if (named < kStaticTableSize) {
            writeInteger(output, 0x50, 4, named);
            writeString(output, 0x00, 7, field.value);
        } else {
            writeString(output, 0x20, 3, field.name);
            writeString(output, 0x00, 7, field.value);
        }
    }
}

// The first bits of a representation name it: an indexed field line, a literal with a name reference or a literal with a literal name, each of the static table, while the forms that refer to a base after it reach only the dynamic table.
void Qpack::decode(std::span<const std::byte> section, std::vector<Field>& fields, std::size_t maxSize) {
    fields.clear();
    Reader reader(section);
    if (reader.readInteger(8) != 0) {
        throw Error(Error::Problem::DynamicTable);
    }

    static_cast<void>(reader.readInteger(7));

    std::size_t size = 0;
    while (!reader.empty()) {
        const std::uint8_t first = reader.peek();
        Field field;
        if ((first & 0x80U) != 0) {
            if ((first & 0x40U) == 0) {
                throw Error(Error::Problem::DynamicTable);
            }

            const StaticEntry& entry = getStaticEntry(reader.readInteger(6));
            field.name = entry.name;
            field.value = entry.value;
        } else if ((first & 0x40U) != 0) {
            if ((first & 0x10U) == 0) {
                throw Error(Error::Problem::DynamicTable);
            }

            field.name = getStaticEntry(reader.readInteger(4)).name;
            field.value = reader.readString(7);
        } else if ((first & 0x20U) != 0) {
            field.name = reader.readString(3);
            field.value = reader.readString(7);
        } else {
            throw Error(Error::Problem::DynamicTable);
        }

        size += field.name.size() + field.value.size() + kFieldOverhead;
        if (size > maxSize) {
            throw Error(Error::Problem::Size);
        }

        fields.push_back(std::move(field));
    }
}

void Qpack::writeInteger(std::vector<std::byte>& output, std::uint8_t first, unsigned prefix, std::uint64_t value) {
    const std::uint64_t mask = (std::uint64_t{1} << prefix) - 1;
    if (value < mask) {
        output.push_back(static_cast<std::byte>(first | value));
        return;
    }

    output.push_back(static_cast<std::byte>(first | mask));
    value -= mask;
    while (value >= 0x80) {
        output.push_back(static_cast<std::byte>((value & 0x7FU) | 0x80U));
        value >>= 7U;
    }

    output.push_back(static_cast<std::byte>(value));
}

void Qpack::writeString(std::vector<std::byte>& output, std::uint8_t first, unsigned prefix, std::string_view text) {
    writeInteger(output, first, prefix, text.size());
    const auto* begin = reinterpret_cast<const std::byte*>(text.data());
    output.insert(output.end(), begin, begin + text.size());
}

// The code is canonical, so the codes of one length are consecutive and follow the codes of the length before, and a code ends as soon as it falls among the codes of its length. The bits after the last symbol are fewer than 8 and all ones, the start of the code of the end of a string, which no string holds.
std::string Qpack::decodeHuffman(std::span<const std::byte> bytes) {
    std::string text;
    text.reserve(bytes.size() * 8 / 5);

    std::uint32_t code = 0;
    std::uint32_t first = 0;
    std::size_t index = 0;
    std::size_t length = 0;
    bool ones = true;
    for (const std::byte byte : bytes) {
        for (int bit = 7; bit >= 0; --bit) {
            const std::uint32_t value = (std::to_integer<std::uint32_t>(byte) >> static_cast<unsigned>(bit)) & 1U;
            code |= value;
            ones = ones && value == 1;
            ++length;

            const std::uint32_t count = kHuffmanCounts[length];
            if (code - first < count) {
                const std::uint16_t symbol = kHuffmanOrder[index + code - first];
                if (symbol == kHuffmanEnd) {
                    throw Error(Error::Problem::Huffman);
                }

                text.push_back(static_cast<char>(symbol));
                code = 0;
                first = 0;
                index = 0;
                length = 0;
                ones = true;
                continue;
            }

            if (length == kHuffmanLongest) {
                throw Error(Error::Problem::Huffman);
            }

            index += count;
            first = (first + count) << 1U;
            code <<= 1U;
        }
    }

    if (length > 7 || !ones) {
        throw Error(Error::Problem::Huffman);
    }

    return text;
}

const Qpack::StaticEntry& Qpack::getStaticEntry(std::uint64_t index) {
    if (index >= kStaticTableSize) {
        throw Error(Error::Problem::StaticIndex);
    }

    return kStaticTable[static_cast<std::size_t>(index)];
}

const std::array<Qpack::StaticEntry, Qpack::kStaticTableSize> Qpack::kStaticTable{{
    {":authority", ""}, {":path", "/"}, {"age", "0"}, {"content-disposition", ""}, {"content-length", "0"}, {"cookie", ""}, {"date", ""}, {"etag", ""}, {"if-modified-since", ""}, {"if-none-match", ""}, {"last-modified", ""}, {"link", ""}, {"location", ""}, {"referer", ""}, {"set-cookie", ""}, {":method", "CONNECT"}, {":method", "DELETE"}, {":method", "GET"}, {":method", "HEAD"}, {":method", "OPTIONS"}, {":method", "POST"}, {":method", "PUT"}, {":scheme", "http"}, {":scheme", "https"}, {":status", "103"}, {":status", "200"}, {":status", "304"}, {":status", "404"}, {":status", "503"}, {"accept", "*/*"}, {"accept", "application/dns-message"}, {"accept-encoding", "gzip, deflate, br"}, {"accept-ranges", "bytes"}, {"access-control-allow-headers", "cache-control"}, {"access-control-allow-headers", "content-type"}, {"access-control-allow-origin", "*"}, {"cache-control", "max-age=0"}, {"cache-control", "max-age=2592000"}, {"cache-control", "max-age=604800"}, {"cache-control", "no-cache"}, {"cache-control", "no-store"}, {"cache-control", "public, max-age=31536000"}, {"content-encoding", "br"}, {"content-encoding", "gzip"}, {"content-type", "application/dns-message"}, {"content-type", "application/javascript"}, {"content-type", "application/json"}, {"content-type", "application/x-www-form-urlencoded"}, {"content-type", "image/gif"}, {"content-type", "image/jpeg"}, {"content-type", "image/png"}, {"content-type", "text/css"}, {"content-type", "text/html; charset=utf-8"}, {"content-type", "text/plain"}, {"content-type", "text/plain;charset=utf-8"}, {"range", "bytes=0-"}, {"strict-transport-security", "max-age=31536000"}, {"strict-transport-security", "max-age=31536000; includesubdomains"}, {"strict-transport-security", "max-age=31536000; includesubdomains; preload"}, {"vary", "accept-encoding"}, {"vary", "origin"}, {"x-content-type-options", "nosniff"}, {"x-xss-protection", "1; mode=block"}, {":status", "100"}, {":status", "204"}, {":status", "206"}, {":status", "302"}, {":status", "400"}, {":status", "403"}, {":status", "421"}, {":status", "425"}, {":status", "500"}, {"accept-language", ""}, {"access-control-allow-credentials", "FALSE"}, {"access-control-allow-credentials", "TRUE"}, {"access-control-allow-headers", "*"}, {"access-control-allow-methods", "get"}, {"access-control-allow-methods", "get, post, options"}, {"access-control-allow-methods", "options"}, {"access-control-expose-headers", "content-length"}, {"access-control-request-headers", "content-type"}, {"access-control-request-method", "get"}, {"access-control-request-method", "post"}, {"alt-svc", "clear"}, {"authorization", ""}, {"content-security-policy", "script-src 'none'; object-src 'none'; base-uri 'none'"}, {"early-data", "1"}, {"expect-ct", ""}, {"forwarded", ""}, {"if-range", ""}, {"origin", ""}, {"purpose", "prefetch"}, {"server", ""}, {"timing-allow-origin", "*"}, {"upgrade-insecure-requests", "1"}, {"user-agent", ""}, {"x-forwarded-for", ""}, {"x-frame-options", "deny"}, {"x-frame-options", "sameorigin"},
}};

const std::array<std::uint16_t, Qpack::kHuffmanLongest + 1> Qpack::kHuffmanCounts{0, 0, 0, 0, 0, 10, 26, 32, 6, 0, 5, 3, 2, 6, 2, 3, 0, 0, 0, 3, 8, 13, 26, 29, 12, 4, 15, 19, 29, 0, 4};

const std::array<std::uint16_t, Qpack::kHuffmanSymbols> Qpack::kHuffmanOrder{48, 49, 50, 97, 99, 101, 105, 111, 115, 116, 32, 37, 45, 46, 47, 51, 52, 53, 54, 55, 56, 57, 61, 65, 95, 98, 100, 102, 103, 104, 108, 109, 110, 112, 114, 117, 58, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 89, 106, 107, 113, 118, 119, 120, 121, 122, 38, 42, 44, 59, 88, 90, 33, 34, 40, 41, 63, 39, 43, 124, 35, 62, 0, 36, 64, 91, 93, 126, 94, 125, 60, 96, 123, 92, 195, 208, 128, 130, 131, 162, 184, 194, 224, 226, 153, 161, 167, 172, 176, 177, 179, 209, 216, 217, 227, 229, 230, 129, 132, 133, 134, 136, 146, 154, 156, 160, 163, 164, 169, 170, 173, 178, 181, 185, 186, 187, 189, 190, 196, 198, 228, 232, 233, 1, 135, 137, 138, 139, 140, 141, 143, 147, 149, 150, 151, 152, 155, 157, 158, 165, 166, 168, 174, 175, 180, 182, 183, 188, 191, 197, 231, 239, 9, 142, 144, 145, 148, 159, 171, 206, 215, 225, 236, 237, 199, 207, 234, 235, 192, 193, 200, 201, 202, 205, 210, 213, 218, 219, 238, 240, 242, 243, 255, 203, 204, 211, 212, 214, 221, 222, 223, 241, 244, 245, 246, 247, 248, 250, 251, 252, 253, 254, 2, 3, 4, 5, 6, 7, 8, 11, 12, 14, 15, 16, 17, 18, 19, 20, 21, 23, 24, 25, 26, 27, 28, 29, 30, 31, 127, 220, 249, 10, 13, 22, 256};

} // namespace haylen::net
