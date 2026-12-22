#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/io/Package.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::gltf {

class AccessorReaderTest : public ::testing::Test {
  protected:
    // The problem of the read error that a call throws, or nothing for a call that throws none.
    [[nodiscard]] static std::optional<ReadError::Problem> problemOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const ReadError& error) {
            return error.getProblem();
        }

        return std::nullopt;
    }

    [[nodiscard]] static Document triangle() {
        return Reader::read(test::GltfFiles::glb(test::GltfFiles::triangle()), "models/triangle.glb");
    }
};

// The accessors of a document read as the numbers they store, floats as floats and indices as unsigned integers.
TEST_F(AccessorReaderTest, ReadsFloatsAndUnsignedIntegers) {
    const Document document = triangle();
    EXPECT_EQ(AccessorReader::readFloats(document, 0), (std::vector<float>{0, 0, 0, 1, 0, 0, 0, 1, 0}));
    EXPECT_EQ(AccessorReader::readUnsigned(document, 2), (std::vector<std::uint32_t>{0, 1, 2}));
    EXPECT_EQ(AccessorReader::readFloats(document, 2), (std::vector<float>{0, 1, 2}));
}

// Unsigned integers come only from accessors of unsigned integers that are not normalized, and an accessor the document lacks is out of range.
TEST_F(AccessorReaderTest, RefusesAccessorsOfAnotherKind) {
    const Document document = triangle();
    EXPECT_THROW(static_cast<void>(AccessorReader::readUnsigned(document, 0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(AccessorReader::readFloats(document, 3)), std::out_of_range);
}

// A double beyond the range of a float reads as a double and refuses to become one of the floats that the GPU takes.
TEST_F(AccessorReaderTest, RefusesFloatsOfDoublesBeyondTheirRange) {
    const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
    test::GltfFiles::File file = test::GltfFiles::unpack(files->readAsset("float64.glb"));
    constexpr double kHuge = 1.0e39;
    std::memcpy(file.binary.data() + file.document["bufferViews"][0]["byteOffset"].get<std::size_t>(), &kHuge, sizeof(kHuge));
    file.document["accessors"][0]["max"][0] = kHuge;

    const Document document = Reader::read(test::GltfFiles::glb(file), "models/float64.glb");
    EXPECT_EQ(AccessorReader::readDoubles(document, 0)[0], kHuge);
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 0)); }), ReadError::Problem::InvalidValue);
}

// A document that code changed after the reader checked it never reads outside its bytes, and each mistake is a read error of the file with its problem: an accessor past its buffer view, a buffer view past its buffer, a buffer view or a buffer that the document lacks, sparse indices that do not grow or pass the count, and a count beyond the bytes of a buffer.
TEST_F(AccessorReaderTest, NeverReadsOutsideTheBytesOfAChangedDocument) {
    Document document = triangle();
    document.accessors[0].count = 4;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 0)); }), ReadError::Problem::AccessorOutOfRange);

    document = triangle();
    document.bufferViews[0].byteLength = 1U << 20U;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 0)); }), ReadError::Problem::BufferViewOutOfRange);

    document = triangle();
    document.buffers[0].data.resize(8);
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readUnsigned(document, 2)); }), ReadError::Problem::BufferViewOutOfRange);

    document = triangle();
    document.accessors[0].bufferView = 9;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 0)); }), ReadError::Problem::InvalidIndex);
    document = triangle();
    document.bufferViews[0].buffer = 9;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 0)); }), ReadError::Problem::InvalidIndex);

    document = triangle();
    document.accessors[1].bufferView.reset();
    document.accessors[1].count = std::uint64_t{1} << 40U;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 1)); }), ReadError::Problem::LimitExceeded);

    // Sparse indices of the third accessor replace elements of the second, from the index data of the triangle.
    document = triangle();
    document.accessors[1].sparse = Accessor::Sparse{.count = 2, .indicesBufferView = 2, .indicesByteOffset = 2, .indicesComponentType = Accessor::ComponentType::UnsignedShort, .valuesBufferView = 0, .valuesByteOffset = 0, .extras = {}, .extensions = {}};
    EXPECT_EQ(AccessorReader::readFloats(document, 1), (std::vector<float>{0, 0, 1, 0, 0, 0, 1, 0, 0}));
    document.accessors[1].sparse->indicesByteOffset = 0;
    document.accessors[1].sparse->count = 3;
    EXPECT_NO_THROW(static_cast<void>(AccessorReader::readFloats(document, 1)));
    document.buffers[0].data[document.bufferViews[2].byteOffset + 2] = 0;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 1)); }), ReadError::Problem::InvalidSparseIndices);
    document.buffers[0].data[document.bufferViews[2].byteOffset + 2] = 7;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 1)); }), ReadError::Problem::InvalidSparseIndices);
    document.accessors[1].sparse->count = 4;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 1)); }), ReadError::Problem::InvalidSparseIndices);
    document.accessors[1].sparse->count = 2;
    document.accessors[1].sparse->indicesComponentType = Accessor::ComponentType::Float;
    EXPECT_EQ(problemOf([&document] { static_cast<void>(AccessorReader::readFloats(document, 1)); }), ReadError::Problem::AccessorFormat);
}

// The read error of a changed document names the file and the accessor.
TEST_F(AccessorReaderTest, NamesTheFileAndTheAccessorOfAReadError) {
    Document document = triangle();
    document.accessors[0].count = 4;
    try {
        static_cast<void>(AccessorReader::readFloats(document, 0));
        ADD_FAILURE() << "An accessor past its buffer view was read.";
    } catch (const ReadError& error) {
        EXPECT_STREQ(error.what(), "The accessor 0 of the glTF file \"models/triangle.glb\" reads outside the bytes of buffer view 0. Export the model again from the tool that made it, so it follows glTF 2.0.");
    }
}

} // namespace haylen::gltf
