import json
import shutil
from pathlib import Path
from typing import Any, ClassVar

import pytest

from haylen.contract.c_header_writer import CHeaderWriter
from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_generator import ContractGenerator
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_rules import ContractRules
from haylen.contract.cpp_layer_writer import CppLayerWriter
from haylen.contract.lua_client_writer import LuaClientWriter
from haylen.contract.lua_provider_writer import LuaProviderWriter
from haylen.contract.reference_writer import ReferenceWriter
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.outdated_contract_error import OutdatedContractError
from haylen.core.repository import Repository
from haylen.toolchains.build_tools import BuildTools
from tests.support.tooling_fixture import ToolingFixture


class ContractGeneratorTest:
    """The generator writes the C and C++ forms of every value kind and every kind of entry, the events of a service with their registration and the client that a provider hands to a registry, the rules refuse each broken entry with a sentence that names the file and the entry, the check fails on a description that changed without a new version and on a generated file edited by hand, and the description of the tests writes its layers into a folder of its own."""

    KINDS: ClassVar[list[tuple[str, str, str]]] = [
        ("bool", "bool flag", "bool flag{};"),
        ("i32", "int32_t small", "std::int32_t small{};"),
        ("u32", "uint32_t count", "std::uint32_t count{};"),
        ("i64", "int64_t large", "std::int64_t large{};"),
        ("u64", "uint64_t huge", "std::uint64_t huge{};"),
        ("char", "uint32_t letter", "char32_t letter{};"),
        ("f32", "float ratio", "float ratio{};"),
        ("f64", "double precise", "double precise{};"),
        ("string", "HaylenString label", "std::string_view label{};"),
        ("bytes", "HaylenBytes data", "std::span<const std::byte> data{};"),
        ("name", "HaylenName tag", "HaylenName tag{};"),
        ("vec2", "HaylenVec2 position", "haylen::math::Vec2 position{};"),
        ("vec3", "HaylenVec3 normal", "haylen::math::Vec3 normal{};"),
        ("vec4", "HaylenVec4 plane", "haylen::math::Vec4 plane{};"),
        ("quat", "HaylenQuat rotation", "haylen::math::Quat rotation{};"),
        ("mat3", "HaylenMat3 basis", "haylen::math::Mat3 basis{};"),
        ("mat4", "HaylenMat4 transform", "haylen::math::Mat4 transform{};"),
        ("rect", "HaylenRect area", "haylen::math::Rect2D area{};"),
        ("color", "HaylenColor tint", "haylen::math::Color tint{};"),
        ("transform2d", "HaylenTransform2D placement", "haylen::math::Transform2D placement{};"),
        ("box3d", "HaylenBox3D region", "haylen::math::Box3D region{};"),
        ("variant", "HaylenVariant value", "haylen::core::Variant value{};"),
        ("view", "varn_dataview* memory", "varn_dataview* memory = nullptr;"),
        ("owner", "HaylenOwner lifetime", "HaylenOwner lifetime{};"),
        ("instance", "HaylenInstance target", "HaylenInstance target{};"),
        ("handle<Shape>", "HaylenHandle shape", "HaylenHandle shape{};"),
        ("enum<Mode>", "uint32_t mode", "ShapesClient::Mode mode{};"),
        ("struct<Point>", "HaylenTestShapesPoint corner", "ShapesClient::Point corner{};"),
        ("object<Painter>", "HaylenObject painter", "PainterClient painter{};"),
        ("callback<Point>", "HaylenCallback moved", "HaylenCallback moved{};"),
        ("sink<Point>", "HaylenSink points", "HaylenSink points{};"),
        ("list<u32>", "const uint32_t* indices", "std::span<const uint32_t> indices{};"),
    ]

    @staticmethod
    def field(kind: str, declaration: str) -> dict[str, str]:
        name = declaration.rsplit(" ", 1)[1].lstrip("*")
        if kind.startswith("list<"):
            name = "indices"
        return {"name": name, "type": kind, "documentation": "A field."}

    @staticmethod
    def document() -> dict[str, Any]:
        fields = [ContractGeneratorTest.field(kind, declaration) for kind, declaration, _ in ContractGeneratorTest.KINDS]
        return {
            "context": "test",
            "documentation": "A context of the tests.",
            "enums": [{"name": "Side", "documentation": "A side.", "values": [{"name": "left", "documentation": "The left."}, {"name": "right", "documentation": "The right."}]}],
            "structs": [{"name": "Size", "documentation": "A size.", "fields": [{"name": "width", "type": "f32", "documentation": "The width."}]}],
            "interfaces": [
                {
                    "name": "Painter",
                    "documentation": "Paints shapes.",
                    "functions": [
                        {
                            "name": "paint",
                            "documentation": "Paints a point.",
                            "thread": "frame",
                            "errors": ["unsupported"],
                            "parameters": [{"name": "point", "type": "struct<Shapes.Point>", "documentation": "The point."}],
                        }
                    ],
                }
            ],
            "services": [
                {
                    "name": "Shapes",
                    "kind": "registry",
                    "documentation": "Holds shapes.",
                    "enums": [{"name": "Mode", "documentation": "A mode.", "values": [{"name": "fill", "documentation": "Fills."}, {"name": "stroke", "documentation": "Strokes."}]}],
                    "structs": [
                        {"name": "Point", "documentation": "A point.", "fields": [{"name": "x", "type": "f32", "documentation": "The x."}]},
                        {"name": "Everything", "documentation": "Every kind.", "fields": fields},
                    ],
                    "events": [
                        {
                            "name": "Moved",
                            "documentation": "A shape moved.",
                            "fields": [
                                {"name": "distance", "type": "f64", "documentation": "The distance."},
                                {"name": "label", "type": "string", "documentation": "The label."},
                                {"name": "position", "type": "vec2", "documentation": "The position."},
                            ],
                        }
                    ],
                    "functions": [
                        {"name": "getCount", "documentation": "Counts.", "thread": "any", "errors": [], "parameters": [], "returns": {"type": "u32", "documentation": "The count."}},
                        {
                            "name": "find",
                            "documentation": "Finds.",
                            "thread": "frame",
                            "errors": ["notFound"],
                            "parameters": [{"name": "label", "type": "string", "documentation": "The label."}],
                            "returns": {"type": "struct<Point>", "documentation": "The point."},
                        },
                        {
                            "name": "createShape",
                            "documentation": "Creates.",
                            "thread": "frame",
                            "errors": ["invalid", "unsupported"],
                            "parameters": [{"name": "options", "type": "struct<Everything>", "documentation": "The options."}],
                            "returns": {"type": "handle<Shape>", "documentation": "The shape."},
                        },
                        {"name": "fill", "documentation": "Fills.", "thread": "frame", "errors": [], "parameters": [{"name": "indices", "type": "list<u32>", "documentation": "The indices."}]},
                        {"name": "getBounds", "documentation": "Measures.", "thread": "any", "errors": [], "parameters": [], "returns": {"type": "struct<Point>", "documentation": "The bounds."}},
                        {"name": "getValue", "documentation": "Reads.", "thread": "frame", "errors": ["invalid"], "parameters": [], "returns": {"type": "variant", "documentation": "The value."}},
                        {"name": "share", "documentation": "Shares.", "thread": "frame", "errors": [], "parameters": [{"name": "memories", "type": "list<view>", "documentation": "The memories."}]},
                    ],
                }
            ],
        }

    @staticmethod
    def folder(tmp_path: Path, documents: list[dict[str, Any]], version: int = 3) -> Path:
        """Writes a description of the documents with the version and the digest that match it."""
        folder = tmp_path / "engine" / "contract"
        folder.mkdir(parents=True)
        boundary = tmp_path / "engine" / "include" / "haylen" / "contract" / "HaylenContract.h"
        boundary.parent.mkdir(parents=True)
        shutil.copy(Repository.ENGINE / "include" / "haylen" / "contract" / "HaylenContract.h", boundary)
        for document in documents:
            (folder / f"{document['context']}.json").write_text(json.dumps(document), encoding="utf-8")
        digest = ContractDescription.digest_of(folder, boundary)
        (folder / "contract.json").write_text(json.dumps({"version": version, "digest": digest}), encoding="utf-8")
        (tmp_path / ".clang-format").write_text((Repository.ROOT / ".clang-format").read_text(encoding="utf-8"), encoding="utf-8")
        return folder

    @staticmethod
    def description(tmp_path: Path, documents: list[dict[str, Any]]) -> ContractDescription:
        folder = ContractGeneratorTest.folder(tmp_path, documents)
        return ContractDescription.load(folder, folder.parent / "include" / "haylen" / "contract" / "HaylenContract.h", "engine/contract")

    def test_every_value_kind_has_its_c_and_cpp_forms(self, tmp_path):
        description = ContractGeneratorTest.description(tmp_path, [ContractGeneratorTest.document()])
        header = CHeaderWriter(description).header(description.contexts[0][1])
        client = CppLayerWriter(description).files(description.contexts[0][1])["haylen/test/ShapesClient.hpp"]
        for kind, c_form, cpp_form in ContractGeneratorTest.KINDS:
            assert f"    {c_form};" in header, kind
            assert f"        {cpp_form}" in client, kind
        assert "    size_t indicesCount;" in header
        assert "result.indices = value.indicesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.indices, value.indicesCount);" in client
        assert "result.label = haylen::core::ContractValues::toC(value.label);" in client
        assert "result.mode = static_cast<ShapesClient::Mode>(value.mode);" in client
        assert "result.painter = PainterClient(value.painter);" in client
        assert "result.corner = ShapesClient::Point::toC(value.corner);" in client

    def test_a_kernel_is_a_parameter_of_an_entry_that_stays_out_of_lua(self, tmp_path):
        start = {"name": "start", "documentation": "Starts.", "thread": "frame", "errors": [], "parameters": [{"name": "scope", "type": "kernel", "documentation": "The scope."}]}
        runner = {"name": "Runner", "documentation": "Runs.", "lua": {"reason": "Scripts run inside a runner."}, "functions": [start]}
        document = {"context": "test", "documentation": "A context of the tests.", "interfaces": [runner]}
        description = ContractGeneratorTest.description(tmp_path, [document])
        header = CHeaderWriter(description).header(description.contexts[0][1])
        client = CppLayerWriter(description).files(description.contexts[0][1])["haylen/test/RunnerClient.hpp"]

        assert ContractRules(description).problems() == []
        assert "void (*start)(void* self, const HaylenKernel* scope);" in header
        assert "void start(const HaylenKernel* scope) const" in client

    def test_each_kind_of_entry_has_its_forms(self, tmp_path):
        description = ContractGeneratorTest.description(tmp_path, [ContractGeneratorTest.document()])
        document = description.contexts[0][1]
        header = CHeaderWriter(description).header(document)
        files = CppLayerWriter(description).files(document)

        assert sorted(files) == [f"haylen/test/{name}.hpp" for name in ("PainterClient", "PainterProvider", "ShapesClient", "ShapesProvider", "Side", "Size")]
        assert "enum HaylenTestSide { HAYLEN_TEST_SIDE_LEFT = 0, HAYLEN_TEST_SIDE_RIGHT = 1 };" in header
        assert 'static const char HAYLEN_TEST_SHAPES_SERVICE[] = "haylen.test.Shapes";' in header
        assert "HAYLEN_TEST_PAINTER_SERVICE" not in header
        assert "    uint32_t (*getCount)(void* self);" in header
        assert "    HaylenResult (*find)(void* self, HaylenString label, HaylenTestShapesPoint* result, HaylenError* error);" in header
        assert "    HaylenResult (*createShape)(void* self, const HaylenTestShapesEverything* options, HaylenHandle* result, HaylenError* error);" in header
        assert "    void (*fill)(void* self, const uint32_t* indices, size_t indicesCount);" in header
        assert "    void (*getBounds)(void* self, HaylenTestShapesPoint* result);" in header
        assert "    HaylenResult (*paint)(void* self, const HaylenTestShapesPoint* point, HaylenError* error);" in header

        client = files["haylen/test/ShapesClient.hpp"]
        provider = files["haylen/test/ShapesProvider.hpp"]
        assert "    [[nodiscard]] std::uint32_t getCount() const noexcept {" in client
        assert '        failure.check(code, kName, "find");' in client
        assert "    void fill(std::span<const uint32_t> indices) const noexcept {" in client
        assert "    void (*share)(void* self, varn_dataview* const* memories, size_t memoriesCount);" in header
        assert "    void share(std::span<varn_dataview* const> memories) const noexcept {" in client
        assert "    [[nodiscard]] virtual ShapesClient::Point find(std::string_view label) = 0;" in provider
        assert "    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;" in provider
        assert (
            '        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ShapesClient::kName, "find", {}}, [&] { *result = ShapesClient::Point::toC(static_cast<ShapesProvider*>(self)->find(haylen::core::ContractValues::fromC(label))); });'
            in provider
        )
        assert "    [[nodiscard]] virtual const haylen::core::Variant& getValue() = 0;" in provider
        assert "    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {" in provider
        assert "    [[nodiscard]] static ShapesProvider* findProvider(HaylenObject object) noexcept {" in provider
        assert "        return object.table == &getTable() ? static_cast<ShapesProvider*>(object.self) : nullptr;" in provider
        assert 'haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ShapesProvider*>(self)->getKnownChains(), ShapesClient::kName, "createShape");' in provider
        assert "template <> struct EnumNames<haylen::test::ShapesClient::Mode> : EnumTable<haylen::test::ShapesClient::Mode> {" in client
        assert '    static constexpr std::array<Entry, 2> kNames{{{"fill", Value::Fill}, {"stroke", Value::Stroke}}};' in client
        assert '#include "haylen/core/EnumTable.hpp"' in client
        assert "enum class Side : std::uint32_t {" in files["haylen/test/Side.hpp"]

    def test_an_event_of_a_service_has_its_c_form_and_its_registration_and_publication_in_cpp(self, tmp_path):
        description = ContractGeneratorTest.description(tmp_path, [ContractGeneratorTest.document()])
        document = description.contexts[0][1]
        header = CHeaderWriter(description).header(document)
        client = CppLayerWriter(description).files(document)["haylen/test/ShapesClient.hpp"]

        assert "} HaylenTestShapesMoved;" in header
        assert 'static const char HAYLEN_TEST_SHAPES_MOVED_NAME[] = "Moved";' in header
        assert "    struct Moved {" in client
        assert '        static constexpr std::string_view kName = "Moved";' in client
        assert "        class Accessors final : public haylen::core::TypeAccessorsProvider {" in client
        assert "                    value = haylen::core::Variant::fromNumber(event.distance);" in client
        assert "                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.label)));" in client
        assert "                    value = haylen::core::Variant::fromVec2(haylen::core::ContractValues::fromC(event.position));" in client
        assert (
            '                haylen::core::TypesClient::Property::toC({.name = "position", .kind = haylen::core::TypesClient::Kind::Vec2, .access = haylen::core::TypesClient::Access::ReadOnly}),'
            in client
        )
        assert "        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {" in client
        assert "        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const Moved& published, std::string_view channel) {" in client
        assert '#include "haylen/core/TypesClient.hpp"' in client

    def test_every_provider_hands_its_client_to_a_registry(self, tmp_path):
        description = ContractGeneratorTest.description(tmp_path, [ContractGeneratorTest.document()])
        files = CppLayerWriter(description).files(description.contexts[0][1])
        assert "    [[nodiscard]] PainterClient getClient() noexcept {" in files["haylen/test/PainterProvider.hpp"]
        assert "    [[nodiscard]] ShapesClient getClient() noexcept {" in files["haylen/test/ShapesProvider.hpp"]

    def test_the_reference_names_the_lua_modules_of_a_context(self, tmp_path):
        document = {**ContractGeneratorTest.document(), "luaModules": ["haylen.shapes"]}
        page = ReferenceWriter(ContractGeneratorTest.description(tmp_path, [document])).page()
        assert "`haylen.shapes`" in page
        assert "The event `Shapes.Moved`" in page

    def test_a_service_without_a_provider_answers_with_the_sentence_of_its_description(self, tmp_path):
        document = ContractGeneratorTest.document()
        document["services"][0]["absent"] = 'This platform has no "shapes" for apps.'
        document["services"][0]["functions"][1]["errors"].append("unsupported")
        document["services"][0]["functions"][3]["errors"] = ["unsupported"]
        document["services"][0]["functions"][5]["errors"].append("unsupported")
        description = ContractGeneratorTest.description(tmp_path, [document])
        assert ContractRules(description).problems() == []

        files = CppLayerWriter(description).files(description.contexts[0][1])
        client = files["haylen/test/ShapesClient.hpp"]
        assert '    static constexpr std::string_view kAbsent = "This platform has no \\"shapes\\" for apps.";' in client
        assert "    [[nodiscard]] std::uint32_t getCount() const noexcept {\n        if (table == nullptr) {\n            return {};\n        }" in client
        assert (
            "    void fill(std::span<const uint32_t> indices) const {\n        if (table == nullptr) {\n            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));"
            in client
        )
        assert (
            "    [[nodiscard]] ShapesClient::Point find(std::string_view label) const {\n        if (table == nullptr) {\n            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));"
            in client
        )
        assert '#include "haylen/core/ContractError.hpp"' in client
        assert "kAbsent" not in files["haylen/test/PainterClient.hpp"]
        assert 'Without a provider: This platform has no "shapes" for apps.' in ReferenceWriter(description).page()

    def test_a_service_without_a_provider_lists_unsupported_and_says_why_in_a_sentence(self, tmp_path):
        document = ContractGeneratorTest.document()
        document["services"][0]["absent"] = "no shapes here"
        problems = ContractRules(ContractGeneratorTest.description(tmp_path, [document])).problems()
        assert problems == [
            'The file `test.json` gives "test.Shapes" the answer without a provider "no shapes here", which is no sentence. Start it with a capital letter and end it with a period.',
            'The file `test.json` describes the function "Shapes.find" of a service that answers without a provider, without the error "unsupported", which its client throws where no plugin provides the service. Add "unsupported" to its errors.',
            'The file `test.json` describes the function "Shapes.getValue" of a service that answers without a provider, without the error "unsupported", which its client throws where no plugin provides the service. Add "unsupported" to its errors.',
        ]

    def test_a_service_without_the_key_keeps_its_client(self, tmp_path):
        description = ContractGeneratorTest.description(tmp_path, [ContractGeneratorTest.document()])
        client = CppLayerWriter(description).files(description.contexts[0][1])["haylen/test/ShapesClient.hpp"]
        assert "kAbsent" not in client
        assert "table == nullptr) {" not in client

    def test_an_event_that_no_property_holds_and_names_that_repeat_are_refused(self, tmp_path):
        first = ContractGeneratorTest.document()
        first["luaModules"] = ["haylen.shapes"]
        first["services"][0]["events"][0]["fields"].append({"name": "corner", "type": "struct<Point>", "documentation": "The corner."})
        second = {
            "context": "other",
            "documentation": "Another context.",
            "luaModules": ["haylen.shapes"],
            "services": [{"name": "Things", "kind": "singleton", "documentation": "Things.", "events": [{"name": "Moved", "documentation": "A thing moved.", "fields": []}], "functions": []}],
        }
        problems = ContractRules(ContractGeneratorTest.description(tmp_path, [first, second])).problems()
        kinds = '"bool", "color", "f32", "f64", "i32", "i64", "quat", "string", "u32", "u64", "vec2", "vec3", "vec4"'
        assert problems == [
            'The events "Things.Moved" and "Shapes.Moved" of the description share the name "Moved", which names one type of the type registry. Give one of them another name.',
            'The files `other.json` and `test.json` both name the Lua module "haylen.shapes". Name it in the description of the one context that it binds.',
            f'The file `test.json` gives the field "corner" of the event "Shapes.Moved" the type "struct<Point>", which no property of the type registry holds. Use one of {kinds}.',
        ]

    def test_the_description_of_the_tests_writes_its_layers_into_its_own_folder(self, tmp_path):
        ContractGeneratorTest.folder(tmp_path, [ContractGeneratorTest.document()])
        folder = tmp_path / "engine" / "tests" / "data" / "contract" / "description"
        shutil.move(tmp_path / "engine" / "contract", folder)
        generator = ContractGenerator.tests(tmp_path, BuildTools.CLANG_FORMAT.require())
        written = generator.generate(ToolingFixture(tmp_path).context.process)["written"]

        include = "engine/tests/data/contract/include"
        assert f"{include}/haylen/contract/c/HaylenTest.h" in written
        assert f"{include}/haylen/test/ShapesClient.hpp" in written
        assert not any("/Fake" in name for name in written)
        assert not any(name.endswith(CHeaderWriter.VERSION) for name in written)
        assert not (tmp_path / "docs").exists()
        assert generator.check(ToolingFixture(tmp_path).context.process)["files"] == len(written)

    def test_the_repository_writes_the_fakes_of_the_test_kit_and_the_description_of_the_tests_none(self, tmp_path):
        ContractGeneratorTest.folder(tmp_path, [ContractGeneratorTest.document()])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        written = generator.generate(ToolingFixture(tmp_path).context.process)["written"]

        assert "engine/test/include/haylen/test/FakeTestShapes.hpp" in written
        assert "engine/test/include/haylen/test/FakeTestPainter.hpp" in written
        assert generator.check(ToolingFixture(tmp_path).context.process)["files"] == len(written)

    def test_a_context_of_the_lua_layer_writes_its_layers_into_the_headers_of_the_lua_layer(self, tmp_path):
        document = ContractGeneratorTest.document()
        document["layer"] = "lua"
        ContractGeneratorTest.folder(tmp_path, [document])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        written = generator.generate(ToolingFixture(tmp_path).context.process)["written"]

        assert "engine/lua/include/haylen/contract/c/HaylenTest.h" in written
        assert "engine/lua/include/haylen/test/ShapesClient.hpp" in written
        assert not any(name.startswith("engine/include/haylen/test/") for name in written)
        assert generator.check(ToolingFixture(tmp_path).context.process)["files"] == len(written)

    def test_a_context_of_one_dimension_writes_its_layers_into_the_folder_of_its_dimension(self, tmp_path):
        document = ContractGeneratorTest.document()
        document["context"] = "shapes2d"
        ContractGeneratorTest.folder(tmp_path, [document])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        written = generator.generate(ToolingFixture(tmp_path).context.process)["written"]

        assert "engine/include/haylen/contract/c/HaylenShapes2D.h" in written
        assert "engine/include/haylen/2d/shapes/ShapesClient.hpp" in written
        assert "engine/include/haylen/2d/shapes/Side.hpp" in written
        assert "typedef struct HaylenShapes2DShapesPoint {" in (tmp_path / "engine/include/haylen/contract/c/HaylenShapes2D.h").read_text(encoding="utf-8")
        assert "namespace haylen::shapes2d {" in (tmp_path / "engine/include/haylen/2d/shapes/ShapesClient.hpp").read_text(encoding="utf-8")
        assert ContractNames.folder("tiled") == "2d/tiled"
        assert ContractNames.upper("Maps2D") == "MAPS2D"
        assert ContractNames.upper("direct3D12") == "DIRECT3D12"
        assert ContractNames.folder("physics3d") == "3d/physics"
        assert ContractNames.folder("core") == "core"
        assert generator.check(ToolingFixture(tmp_path).context.process)["files"] == len(written)

    def test_lua_provides_the_services_and_interfaces_of_the_frame_thread_and_says_why_not_the_others(self, tmp_path):
        document = ContractGeneratorTest.document()
        function = {"name": "measure", "documentation": "Measures.", "thread": "frame", "errors": [], "parameters": [{"name": "label", "type": "string", "documentation": "The label."}]}
        function["returns"] = {"type": "struct<Point>", "documentation": "The size."}
        point = {"name": "Point", "documentation": "A point.", "fields": [{"name": "x", "type": "f32", "documentation": "The x."}]}
        document["services"].append({"name": "Rulers", "kind": "singleton", "documentation": "Measures labels.", "structs": [point], "functions": [function]})
        description = ContractGeneratorTest.description(tmp_path, [document])
        files = LuaProviderWriter(description).files()
        provider = files["haylen/lua/test/ScriptedRulersProvider.hpp"]
        index = files[LuaProviderWriter.INDEX]
        assert "class ScriptedRulersProvider final : public haylen::test::RulersProvider, public haylen::lua::ScriptedProvider {" in provider
        assert 'runMethod("measure", [&](lua_State* L) {' in provider
        assert "reportFailure(failure);" in provider
        assert 'if (service == "haylen.test.Rulers") {' in index
        assert '"The service \\"haylen.test.Shapes\\" has the function \\"getCount\\", which any thread may call, while Lua runs only on the frame thread' in index
        assert "haylen/lua/test/ScriptedShapesProvider.hpp" not in files

        assert "haylen/lua/test/ScriptedPainterProvider.hpp" in files

    def test_lua_reaches_every_service_and_interface_without_a_reason_through_a_client_and_contributes_to_registries_with_an_owner(self, tmp_path):
        document = ContractGeneratorTest.document()
        add = {
            "name": "add",
            "documentation": "Adds a painter.",
            "thread": "frame",
            "errors": [],
            "parameters": [
                {"name": "label", "type": "string", "documentation": "The label."},
                {"name": "painter", "type": "object<Painter>", "documentation": "The painter."},
                {"name": "owner", "type": "owner", "documentation": "The owner."},
            ],
            "returns": {"type": "handle<Entry>", "documentation": "The entry."},
        }
        remove = {
            "name": "remove",
            "documentation": "Removes a painter.",
            "thread": "frame",
            "errors": ["stale"],
            "parameters": [{"name": "entry", "type": "handle<Entry>", "documentation": "The entry."}],
        }
        document["services"].append({"name": "Painters", "kind": "registry", "documentation": "Holds painters.", "functions": [add, remove]})
        secret = {"name": "reveal", "documentation": "Reveals.", "thread": "frame", "errors": [], "parameters": []}
        document["services"].append({"name": "Secrets", "kind": "singleton", "documentation": "Holds secrets.", "lua": {"reason": "Secrets never reach Lua."}, "functions": [secret]})
        description = ContractGeneratorTest.description(tmp_path, [document])
        files = LuaClientWriter(description).files() | LuaProviderWriter(description).files()
        assert "haylen/lua/test/SecretsClientBinding.hpp" not in files
        assert "haylen/lua/test/ScriptedSecretsProvider.hpp" not in files
        assert 'The service \\"haylen.test.Secrets\\" stays out of Lua. Secrets never reach Lua.' in files[LuaProviderWriter.INDEX]
        client = files["haylen/lua/test/PaintersClientBinding.hpp"]
        index = files[LuaClientWriter.INDEX]
        assert 'static constexpr const char* kMetatable = "haylen.test.Painters";' in client
        assert "storage.keepUntilEnd(L, owner);" in client
        assert "haylen/lua/test/PainterClientBinding.hpp" in files
        assert "haylen.test.Painters" in index
        assert "kTestPainters" in index

    def test_each_broken_rule_names_the_file_and_the_entry(self, tmp_path):
        function = {"documentation": "Does it.", "parameters": []}
        document = {
            "context": "broken",
            "documentation": "A broken context.",
            "enums": [{"name": "Empty", "documentation": "Nothing."}],
            "services": [
                {
                    "name": "Things",
                    "kind": "singleton",
                    "documentation": "Things.",
                    "structs": [{"name": "Thing", "documentation": "A thing.", "fields": [{"name": "next", "type": "u32", "documentation": "The next."}]}],
                    "functions": [
                        {**function, "name": "run"},
                        {**function, "name": "createThing", "thread": "frame", "errors": [], "parameters": [{"name": "size", "type": "u32", "documentation": "The size."}]},
                        {
                            **function,
                            "name": "move",
                            "thread": "frame",
                            "errors": [],
                            "parameters": [{"name": "fast", "type": "bool", "documentation": "Fast."}, {"name": "far", "type": "u32", "documentation": "Far."}],
                        },
                        {**function, "name": "use", "thread": "frame", "errors": [], "parameters": [{"name": "thing", "type": "struct<Missing>", "documentation": "A thing."}]},
                        {**function, "name": "spin", "thread": "frame", "errors": [], "parameters": [{"name": "angle", "type": "angle", "documentation": "An angle."}]},
                        {**function, "name": "store", "thread": "frame", "errors": [], "parameters": [{"name": "value", "type": "variant", "documentation": "a value"}]},
                        {**function, "name": "attach", "thread": "frame", "errors": [], "parameters": [{"name": "scope", "type": "kernel", "documentation": "The scope."}]},
                        {**function, "name": "getObject", "thread": "frame", "errors": [], "parameters": []},
                        {**function, "name": "close", "thread": "frame", "errors": ["failed"], "parameters": [{"name": "code", "type": "u32", "documentation": "The code."}]},
                    ],
                }
            ],
        }
        problems = ContractRules(ContractGeneratorTest.description(tmp_path, [document])).problems()
        assert problems == [
            'The file `broken.json` gives the parameter "thing" of the function "Things.use" the type "struct<Missing>", but "Missing" names no struct or event of the description. Describe it, or name one that exists.',
            'The file `broken.json` gives the parameter "angle" of the function "Things.spin" the type "angle", which is no kind of the contract. Use one of the kinds that `docs/tools/contract.md` lists.',
            'The file `broken.json` gives the parameter "scope" of the function "Things.attach" the kind "kernel", which only a parameter of a function of an entry that stays out of Lua takes. Pass the kernel as such a parameter, and give the entry the reason it stays out of Lua.',
            'The file `broken.json` describes the enum "Empty" without the names of its values. Add "values" with the name and the documentation of each value.',
            'The file `broken.json` names a field of the struct "Things.Thing" "next", which the C form of every struct keeps for itself. Give the field another name.',
            'The file `broken.json` gives "broken.Things.store.value" the documentation "a value", which is no sentence. Start it with a capital letter and end it with a period.',
            'The file `broken.json` describes the function "Things.run" without its thread. Add "thread" with "frame", "any", "worker" or "realtime".',
            'The file `broken.json` describes the function "Things.run" without its errors. Add "errors" with the codes it fails with, or an empty list when it cannot fail.',
            'The file `broken.json` describes the function "Things.createThing", which creates or configures something, without an options struct. Take its options in a last parameter "options" of a struct type, so options grow without a new function.',
            'The file `broken.json` gives the function "Things.move" the boolean parameter "fast" next to other parameters. A boolean is only the one switch of a function, so move it into an options struct or make it an enum.',
            'The file `broken.json` describes the function "Things.use", which takes a struct, without the error "unsupported". A plugin may chain a struct that the provider does not know and mark it as required, which fails the call, so add "unsupported" to its errors.',
            'The file `broken.json` describes the function "Things.store" without errors, but it carries a variant, whose conversion fails with "invalid" for a value that a language cannot hold. Add "invalid" to its errors.',
            'The file `broken.json` names the function "Things.getObject", which every generated client and provider keeps for itself. Give the function another name.',
            'The file `broken.json` names a parameter of the function "Things.close" "code", which the generated client of a function that fails keeps for its own values. Give the parameter another name.',
        ]

    def test_a_description_that_breaks_its_schema_names_the_file(self, tmp_path):
        folder = ContractGeneratorTest.folder(tmp_path, [{"context": "Wrong", "documentation": "A context."}])
        with pytest.raises(InvalidManifestError) as raised:
            ContractDescription.load(folder, folder.parent / "include" / "haylen" / "contract" / "HaylenContract.h", "engine/contract")
        assert "engine/contract/Wrong.json" in raised.value.message

    def test_a_description_that_changes_without_a_new_version_fails_the_check_and_the_generator_grows_it(self, tmp_path):
        document = ContractGeneratorTest.document()
        folder = ContractGeneratorTest.folder(tmp_path, [document])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        (tmp_path / "docs" / "reference").mkdir(parents=True)
        assert generator.generate(ToolingFixture(tmp_path).context.process)["version"] == 3
        assert generator.check(ToolingFixture(tmp_path).context.process)["version"] == 3

        document["documentation"] = "A context of the tests that changed."
        (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
        with pytest.raises(OutdatedContractError) as raised:
            generator.check(ToolingFixture(tmp_path).context.process)
        assert "The description in `engine/contract` changed since version 3 of the contract." in raised.value.message

        assert generator.generate(ToolingFixture(tmp_path).context.process)["version"] == 4
        assert generator.check(ToolingFixture(tmp_path).context.process)["version"] == 4
        assert json.loads((folder / "contract.json").read_text(encoding="utf-8"))["version"] == 4

    def test_a_generated_file_edited_by_hand_fails_the_check_and_is_found_without_the_generator(self, tmp_path):
        ContractGeneratorTest.folder(tmp_path, [ContractGeneratorTest.document()])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        (tmp_path / "docs" / "reference").mkdir(parents=True)
        generator.generate(ToolingFixture(tmp_path).context.process)
        client = tmp_path / "engine" / "include" / "haylen" / "test" / "ShapesClient.hpp"
        assert not ContractGenerator.edited_by_hand(client)

        client.write_text(client.read_text(encoding="utf-8").replace("getCount", "getTotal"), encoding="utf-8")
        assert ContractGenerator.edited_by_hand(client)
        with pytest.raises(OutdatedContractError) as raised:
            generator.check(ToolingFixture(tmp_path).context.process)
        assert "The file `engine/include/haylen/test/ShapesClient.hpp` differs from what the description generates." in raised.value.message

    def test_a_generated_file_that_no_entry_names_is_removed(self, tmp_path):
        document = ContractGeneratorTest.document()
        folder = ContractGeneratorTest.folder(tmp_path, [document])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        (tmp_path / "docs" / "reference").mkdir(parents=True)
        generator.generate(ToolingFixture(tmp_path).context.process)

        document["interfaces"] = []
        document["services"][0]["structs"][1]["fields"] = [field for field in document["services"][0]["structs"][1]["fields"] if field["type"] != "object<Painter>"]
        (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
        removed = generator.generate(ToolingFixture(tmp_path).context.process)["removed"]
        painter = ["engine/include/haylen/test/PainterClient.hpp", "engine/include/haylen/test/PainterProvider.hpp"]
        assert removed == [
            *painter,
            "engine/lua/include/haylen/lua/test/PainterClientBinding.hpp",
            "engine/lua/include/haylen/lua/test/ScriptedPainterProvider.hpp",
            "engine/test/include/haylen/test/FakeTestPainter.hpp",
        ]
