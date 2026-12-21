import re

from tests.support.engine_sources import EngineSources


class SharedHelpersTest:
    """The helpers that every part of the engine needs live in one place each: the hash FNV-1a in `core::Fnv1a`, the conversion between UTF-8 and the wide text of Windows in `core::WideText`, and the reading of the values of JSON in `core::JsonReader`, so no part keeps a copy of its own with other messages for the same mistake."""

    FNV1A = "engine/include/haylen/core/Fnv1a.hpp"
    WIDE_TEXT = "engine/src/core/windows/WideText.cpp"
    JSON_READER = frozenset({"engine/include/haylen/core/JsonReader.hpp", "engine/src/core/JsonReader.cpp"})

    # The code of the engine, without its tests, which check the known values of the hash.
    CODE = re.compile(r"engine/(?:include|src|lua/include|lua/src|tools)/")

    # The offset basis and the prime of FNV-1a of 32 and 64 bits, in decimal and in hexadecimal.
    FNV1A_CONSTANT = re.compile(r"\b(?:2166136261|0x811c9dc5|16777619|0x01000193|14695981039346656037|0xcbf29ce484222325|1099511628211|0x100000001b3)(?:u|ul|ull)?\b", re.IGNORECASE)
    WIDE_CONVERSION = re.compile(r"\b(?:MultiByteToWideChar|WideCharToMultiByte)\b")

    # A method of a class that reads a value of JSON, whose first parameter is the value or the object that holds it.
    JSON_HELPER = re.compile(r"\b\w+::(readColor|readNumber|requireObject)\(\s*const\s+(?:haylen::)?core::Json\s*&")

    # The glTF reader names each value by the glTF object that holds it, such as the node 3, and gathers every problem of a file as its diagnostics, so its readers stay its own.
    GLTF_READERS = ("engine/src/3d/gltf/", "engine/src/3d/physics/GltfPhysicsParser3D.")

    @staticmethod
    def copies(sources: dict[str, str]) -> list[str]:
        """The places outside the shared helpers that hold an FNV-1a constant, convert wide text or define a reader of JSON values of their own."""
        found = []
        for name, text in sources.items():
            if not SharedHelpersTest.CODE.match(name):
                continue
            if name != SharedHelpersTest.FNV1A and SharedHelpersTest.FNV1A_CONSTANT.search(text):
                found.append(f"{name} holds a constant of FNV-1a")
            if name != SharedHelpersTest.WIDE_TEXT and SharedHelpersTest.WIDE_CONVERSION.search(text):
                found.append(f"{name} converts wide text")
            if name in SharedHelpersTest.JSON_READER or name.startswith(SharedHelpersTest.GLTF_READERS):
                continue
            found.extend(f"{name} defines {match.group(1)}" for match in SharedHelpersTest.JSON_HELPER.finditer(text))
        return sorted(found)

    def test_every_shared_helper_lives_in_one_place(self):
        copies = SharedHelpersTest.copies(EngineSources.read())
        assert copies == [], f"These places keep a copy of a shared helper. Use core::Fnv1a, core::WideText or core::JsonReader instead: {copies}."

    def test_the_rule_finds_the_copies(self):
        sources = {
            "engine/src/save/Slots.cpp": "std::uint64_t hash = 14695981039346656037ULL;\n",
            "engine/src/platform/windows/Title.cpp": "MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);\n",
            "engine/src/ui/Board.cpp": "math::Color Board::readColor(const core::Json& value, const std::string& context) {\n",
            "engine/src/ui/Style.cpp": "float Style::readNumber(const PropertyReader& reader, const core::Json& value) {\n",
            "engine/src/3d/gltf/DocumentParser.cpp": "double DocumentParser::readNumber(const core::Json& value, std::string_view key) const {\n",
            "engine/tests/core/Fnv1aTests.cpp": "static_assert(Fnv1a<std::uint64_t>().getValue() == 0xcbf29ce484222325ULL);\n",
            "engine/src/core/JsonReader.cpp": "const JsonReader& JsonReader::requireObject(const core::Json& value) const {\n",
        }
        assert SharedHelpersTest.copies(sources) == [
            "engine/src/platform/windows/Title.cpp converts wide text",
            "engine/src/save/Slots.cpp holds a constant of FNV-1a",
            "engine/src/ui/Board.cpp defines readColor",
        ]
