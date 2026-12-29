import json

import pytest

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_generator import ContractGenerator
from haylen.contract.contract_rules import ContractRules
from haylen.contract.cpp_layer_writer import CppLayerWriter
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.outdated_contract_error import OutdatedContractError
from haylen.toolchains.build_tools import BuildTools
from tests.support.contract_fixture import ContractFixture
from tests.support.tooling_fixture import ToolingFixture


class ContractGeneratorTest:
    """The rules refuse each broken entry with a sentence that names the file and the entry, the check fails on a description that changed without a new version and on a generated file edited by hand, and a kind of value has its forms in the places where no description uses it, while the build of the engine proves every other one."""

    def test_a_struct_converts_without_exceptions_only_where_no_struct_inside_it_holds_a_variant(self, tmp_path):
        document = ContractFixture.document()
        structs = document["services"][0]["structs"]
        for name, inner in (("Outline", "Point"), ("Answer", "Everything")):
            structs.append({"name": name, "documentation": "A struct inside another.", "fields": [{"name": "inner", "type": f"struct<{inner}>", "documentation": "The struct."}]})
        description = ContractFixture.description(tmp_path, [document])
        client = CppLayerWriter(description).files(description.contexts[0][1])["haylen/test/ShapesClient.hpp"]
        assert "static Outline fromC(const HaylenTestShapesOutline& value) noexcept {" in client
        assert "static Answer fromC(const HaylenTestShapesAnswer& value) {" in client
        assert "static HaylenTestShapesAnswer toC(const Answer& value) {" in client

    def test_a_service_without_a_provider_lists_unsupported_and_says_why_in_a_sentence(self, tmp_path):
        document = ContractFixture.document()
        document["services"][0]["absent"] = "no shapes here"
        problems = ContractRules(ContractFixture.description(tmp_path, [document])).problems()
        assert problems == [
            'The file `test.json` gives "test.Shapes" the answer without a provider "no shapes here", which is no sentence. Start it with a capital letter and end it with a period.',
            'The file `test.json` describes the function "Shapes.find" of a service that answers without a provider, without the error "unsupported", which its client throws where no plugin provides the service. Add "unsupported" to its errors.',
            'The file `test.json` describes the function "Shapes.getValue" of a service that answers without a provider, without the error "unsupported", which its client throws where no plugin provides the service. Add "unsupported" to its errors.',
        ]

    def test_an_event_that_no_property_holds_and_names_that_repeat_are_refused(self, tmp_path):
        first = ContractFixture.document()
        first["luaModules"] = ["haylen.shapes"]
        first["services"][0]["events"][0]["fields"].append({"name": "corner", "type": "struct<Point>", "documentation": "The corner."})
        second = {
            "context": "other",
            "documentation": "Another context.",
            "luaModules": ["haylen.shapes"],
            "services": [{"name": "Things", "kind": "singleton", "documentation": "Things.", "events": [{"name": "Moved", "documentation": "A thing moved.", "fields": []}], "functions": []}],
        }
        problems = ContractRules(ContractFixture.description(tmp_path, [first, second])).problems()
        kinds = '"bool", "color", "dvec3", "f32", "f64", "i32", "i64", "quat", "string", "u32", "u64", "vec2", "vec3", "vec4"'
        assert problems == [
            'The events "Things.Moved" and "Shapes.Moved" of the description share the name "Moved", which names one type of the type registry. Give one of them another name.',
            'The files `other.json` and `test.json` both name the Lua module "haylen.shapes". Name it in the description of the one context that it binds.',
            f'The file `test.json` gives the field "corner" of the event "Shapes.Moved" the type "struct<Point>", which no property of the type registry holds. Use one of {kinds}.',
        ]

    def test_two_contexts_that_take_the_entries_of_each_other_are_refused(self, tmp_path):
        first = ContractFixture.document()
        second = {
            "context": "other",
            "documentation": "Another context.",
            "structs": [{"name": "Spot", "documentation": "A spot.", "fields": [{"name": "corner", "type": "struct<test.Shapes.Point>", "documentation": "The corner."}]}],
        }
        assert ContractRules(ContractFixture.description(tmp_path / "one", [first, second])).problems() == []
        first["structs"] = [{"name": "Mark", "documentation": "A mark.", "fields": [{"name": "spot", "type": "struct<other.Spot>", "documentation": "The spot."}]}]
        (problem,) = ContractRules(ContractFixture.description(tmp_path / "two", [first, second])).problems()
        assert problem.startswith("The files of the description need each other, `")
        assert problem.endswith("Describe what they share in the one that the others need already.")

    def test_each_broken_rule_names_the_file_and_the_entry(self, tmp_path):
        function = {"documentation": "Does it.", "parameters": []}
        document = {
            "context": "broken",
            "documentation": "A broken context.",
            "enums": [{"name": "Empty", "documentation": "Nothing."}],
            "interfaces": [{"name": "Tool", "documentation": "A tool.", "functions": []}],
            "services": [
                {
                    "name": "Things",
                    "kind": "singleton",
                    "documentation": "Things.",
                    "structs": [
                        {"name": "Thing", "documentation": "A thing.", "fields": [{"name": "next", "type": "u32", "documentation": "The next."}]},
                        {"name": "Grip", "documentation": "A grip.", "fields": [{"name": "tool", "type": "object<Tool>", "taken": True, "documentation": "The tool."}]},
                    ],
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
                        {**function, "name": "find", "thread": "frame", "errors": [], "returns": {"type": "object<Tool>", "borrowed": True, "documentation": "The tool."}},
                        {**function, "name": "hold", "thread": "frame", "errors": ["unsupported"], "parameters": [{"name": "grips", "type": "list<struct<Grip>>", "documentation": "The grips."}]},
                        {**function, "name": "keep", "thread": "frame", "errors": ["failed"], "parameters": [{"name": "owner", "type": "owner", "documentation": "The owner."}]},
                        {**function, "name": "getObject", "thread": "frame", "errors": [], "parameters": []},
                        {**function, "name": "close", "thread": "frame", "errors": ["failed"], "parameters": [{"name": "code", "type": "u32", "documentation": "The code."}]},
                    ],
                }
            ],
        }
        problems = ContractRules(ContractFixture.description(tmp_path, [document])).problems()
        assert problems == [
            'The file `broken.json` gives the parameter "thing" of the function "Things.use" the type "struct<Missing>", but "Missing" names no struct or event of the description. Describe it, or name one that exists.',
            'The file `broken.json` gives the parameter "angle" of the function "Things.spin" the type "angle", which is no kind of the contract. Use one of the kinds that `docs/tools/contract.md` lists.',
            'The file `broken.json` gives the parameter "scope" of the function "Things.attach" the kind "kernel", which only a parameter of a function of an entry that stays out of Lua takes. Pass the kernel as such a parameter, and give the entry the reason it stays out of Lua.',
            'The file `broken.json` marks the field "tool" of "Things.Grip" of the type "object<Tool>" as "taken", which only an object of an interface with the function "release" is. Remove the mark, or give the interface the function.',
            'The file `broken.json` marks the result of the function "Things.find" of the type "object<Tool>" as "borrowed", which only an object of an interface with the function "release" is. Remove the mark, since such a result stays with its provider anyway.',
            'The file `broken.json` gives the parameter "grips" of the function "Things.hold" the type "list<struct<Grip>>", whose struct has a field marked as "taken", while only the parameters of a call hand an object over. Remove the mark, or take the struct as a parameter.',
            'The file `broken.json` describes the enum "Empty" without the names of its values. Add "values" with the name and the documentation of each value.',
            'The file `broken.json` names a field of the struct "Things.Thing" "next", which the C form of every struct keeps for itself. Give the field another name.',
            'The file `broken.json` gives "broken.Things.store.value" the documentation "a value", which is no sentence. Start it with a capital letter and end it with a period.',
            'The file `broken.json` describes the function "Things.run" without its thread. Add "thread" with "frame", "any", "worker" or "realtime".',
            'The file `broken.json` describes the function "Things.run" without its errors. Add "errors" with the codes it fails with, or an empty list when it cannot fail.',
            'The file `broken.json` describes the function "Things.createThing", which creates or configures something, without an options struct. Take its options in a last parameter "options" of a struct type, so options grow without a new function.',
            'The file `broken.json` gives the function "Things.move" the boolean parameter "fast" next to other parameters. A boolean is only the one switch of a function, so move it into an options struct or make it an enum.',
            'The file `broken.json` describes the function "Things.use", which takes a struct, without the error "unsupported". A plugin may chain a struct that the provider does not know and mark it as required, which fails the call, so add "unsupported" to its errors.',
            'The file `broken.json` describes the function "Things.store" without errors, but it carries a variant, whose conversion fails with "invalid" for a value that a language cannot hold. Add "invalid" to its errors.',
            'The file `broken.json` describes the function "Things.find" without errors, but it returns an object, and its client fails with "failed" for a call that succeeds without one. Add "failed" to its errors, or mark the object as "optional" when it may be missing.',
            'The file `broken.json` describes the function "Things.hold", which takes an object, without the error "invalid". A call without the object fails with it, so add "invalid" to its errors, or mark the object as "optional" when it may be missing.',
            'The file `broken.json` describes the function "Things.keep", which takes an owner, without the error "stale". A call with an owner that has ended fails with it, so add "stale" to its errors.',
            'The file `broken.json` names the function "Things.getObject", which every generated client and provider keeps for itself. Give the function another name.',
            'The file `broken.json` names a parameter of the function "Things.close" "code", which the generated client of a function that fails keeps for its own values. Give the parameter another name.',
        ]

    def test_a_registration_says_what_it_belongs_to_and_only_one_in_a_service_needs_an_owner(self, tmp_path):
        owner = {"name": "owner", "type": "owner", "documentation": "The owner."}
        shape = {"name": "shape", "type": "handle<Shape>", "documentation": "The shape."}
        moved = {"name": "moved", "type": "callback<Point>", "documentation": "The listener."}
        returned = {"type": "handle<Entry>", "documentation": "The entry."}
        function = {"documentation": "Registers.", "thread": "frame", "errors": ["invalid", "stale"], "returns": returned}
        document = ContractFixture.document()
        document["services"][0]["functions"] = [
            {**function, "name": "add", "registration": "service", "parameters": [moved, owner]},
            {**function, "name": "listen", "registration": "object", "parameters": [shape, moved, owner]},
            {**function, "name": "createEntry", "parameters": [owner, {"name": "options", "type": "struct<Point>", "documentation": "The options."}], "errors": ["invalid", "stale", "unsupported"]},
        ]
        assert ContractRules(ContractFixture.description(tmp_path, [document])).problems() == []

    def test_a_registration_whose_key_does_not_fit_its_parameters_is_refused(self, tmp_path):
        owner = {"name": "owner", "type": "owner", "documentation": "The owner."}
        shape = {"name": "shape", "type": "handle<Shape>", "documentation": "The shape."}
        function = {"documentation": "Registers.", "thread": "frame", "errors": ["invalid", "stale"]}
        document = ContractFixture.document()
        document["services"][0]["functions"] = [
            {**function, "name": "add", "parameters": [owner]},
            {**function, "name": "addPart", "registration": "service", "parameters": [shape, owner]},
            {**function, "name": "listen", "registration": "object", "parameters": [owner]},
            {**function, "name": "find", "registration": "service", "parameters": [owner]},
            {**function, "name": "addLate", "registration": "service", "errors": ["stale"], "parameters": [owner]},
        ]
        assert ContractRules(ContractFixture.description(tmp_path, [document])).problems() == [
            'The file `test.json` describes the function "Shapes.add", which registers something under an owner, without the key "registration". Add it with "object" for something that belongs to the object that the first parameter names and ends with it, or with "service" for something that only its owner ends.',
            'The file `test.json` gives the function "Shapes.addPart" the registration "service", but its first parameter "shape" names the object that it belongs to. Give the registration "object".',
            'The file `test.json` gives the function "Shapes.listen" the registration "object", but its first parameter names no object. Take the handle of the object first, or give the registration "service".',
            'The file `test.json` gives the function "Shapes.find" the key "registration", but it takes no owner under the name of a registration. Remove the key, or name the function `add`, `listen` or `replace` and take the owner.',
            'The file `test.json` describes the function "Shapes.addLate", which registers something under an owner, without the errors "invalid" and "stale". A call without an owner that it needs fails with the first and one with an owner that has ended with the second, so add both to its errors.',
        ]

    def test_an_optional_function_without_a_fitting_answer_is_refused(self, tmp_path):
        document = ContractFixture.document()
        function = {"documentation": "Does it.", "thread": "frame", "errors": [], "parameters": []}
        answer = {"documentation": "The painter paints."}
        cases = [
            ({"answers": False, **answer}, None, "and gives the answer false, while it returns nothing. Give the answer null."),
            ({"answers": None, **answer}, "bool", 'and gives the answer null, which is no value of the type "bool". Give true or false.'),
            ({"answers": True, **answer}, "u32", 'and gives the answer true, which is no value of the type "u32". Give a number.'),
            ({"answers": "up", **answer}, "enum<Side>", 'and gives the answer "up", which is no value of the type "enum<Side>". Name one of its values.'),
            ({"answers": "a", **answer}, "string", 'and gives the answer "a", which is no value of the type "string". Give null, the empty value of its kind.'),
            ({"answers": 1}, "u32", 'but does not say what an app sees then. Add "documentation" to "optional" with a sentence.'),
            ({"answers": None, **answer}, "variant", 'which returns a variant that its provider keeps. Remove "optional", or give the sentence of the failure in "fails".'),
            (
                {"answers": None, **answer},
                "object<Painter>",
                'and its answer then lacks an object that the description does not mark as one that may be missing. Mark the object as "optional", or give the sentence of the failure in "fails".',
            ),
            ({"fails": "It cannot."}, "u32", 'whose call then fails, without the error "unsupported". Add "unsupported" to its errors.'),
        ]
        document["interfaces"][0]["requiresOne"] = [["case0", "paint"]]
        document["interfaces"][0]["functions"] += [
            {**function, "name": f"case{index}", "optional": optional, "errors": ["invalid", "failed"] if returned in ("variant", "object<Painter>") else []}
            | ({"returns": {"type": returned, "documentation": "The answer."}} if returned is not None else {})
            for index, (optional, returned, _) in enumerate(cases)
        ]
        document["interfaces"][0]["functions"].append({**function, "name": "release", "optional": {"answers": None}})
        assert ContractRules(ContractFixture.description(tmp_path, [document])).problems() == [
            *(f'The file `test.json` lets a provider leave out the function "Painter.case{index}", {problem}' for index, (_, _, problem) in enumerate(cases)),
            'The file `test.json` lets a provider leave out the function "Painter.release", which ends the object. Remove "optional", so every object lets go of what it holds.',
            'The file `test.json` names "paint" in "requiresOne" of the interface "Painter", which is no function that a provider may leave out. Name functions with the key "optional".',
        ]

    def test_a_field_that_joins_a_struct_later_says_what_its_zero_means(self, tmp_path):
        document = ContractFixture.document()
        folder = ContractFixture.folder(tmp_path, [document])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        (tmp_path / "docs" / "reference").mkdir(parents=True)
        process = ToolingFixture(tmp_path).context.process
        generator.generate(process)

        struct = document["services"][0]["structs"][0]
        first = len(struct["fields"])
        struct["fields"].append({"name": "late", "type": "f32", "documentation": "The lateness."})
        (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
        with pytest.raises(InvalidManifestError) as raised:
            generator.generate(process)
        assert f'adds the field "late" to the struct "Shapes.{struct["name"]}", which plugins that do not know the field leave at zero, without the key "zero".' in raised.value.message

        struct["fields"][-1]["zero"] = "With 0, the shape is on time."
        (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
        assert generator.generate(process)["version"] == 4
        assert json.loads((folder / "contract.json").read_text(encoding="utf-8"))["fields"][f"haylen.test.Shapes.{struct['name']}"] == first
        assert "| `late` | `f32` | The lateness. With 0, the shape is on time. |" in (tmp_path / "docs" / "reference" / "contract.md").read_text(encoding="utf-8")

        # A struct that joins with all of its fields asks for nothing.
        document["services"][0]["structs"].append({"name": "Fresh", "documentation": "A new struct.", "fields": [{"name": "size", "type": "f32", "documentation": "The size."}]})
        (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
        assert generator.generate(process)["version"] == 5

    def test_a_function_that_joins_later_is_optional_and_none_leaves(self, tmp_path):
        document = ContractFixture.document()
        folder = ContractFixture.folder(tmp_path, [document])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        (tmp_path / "docs" / "reference").mkdir(parents=True)
        process = ToolingFixture(tmp_path).context.process
        generator.generate(process)

        functions = document["services"][0]["functions"]
        late = {"name": "polish", "documentation": "Polishes.", "thread": "frame", "errors": [], "parameters": []}
        for changed, message in (
            ([*functions, late], 'adds the function "polish" to the service "Shapes"'),
            (functions[1:], f'takes the function "{functions[0]["name"]}" out of the service "Shapes"'),
        ):
            document["services"][0]["functions"] = changed
            (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
            with pytest.raises(InvalidManifestError) as raised:
                generator.generate(process)
            assert message in raised.value.message

        document["services"][0]["functions"] = [*functions, {**late, "optional": {"answers": None}}]
        (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
        assert generator.generate(process)["version"] == 4

    def test_a_description_that_breaks_its_schema_names_the_file(self, tmp_path):
        folder = ContractFixture.folder(tmp_path, [{"context": "Wrong", "documentation": "A context."}])
        with pytest.raises(InvalidManifestError) as raised:
            ContractDescription.load(folder, "engine/contract")
        assert "engine/contract/Wrong.json" in raised.value.message

    def test_a_contract_that_changes_without_a_new_version_fails_the_check_and_the_generator_grows_it(self, tmp_path, monkeypatch):
        document = ContractFixture.document()
        folder = ContractFixture.folder(tmp_path, [document])
        generator = ContractGenerator.repository(tmp_path, BuildTools.CLANG_FORMAT.require())
        (tmp_path / "docs" / "reference").mkdir(parents=True)
        assert generator.generate(ToolingFixture(tmp_path).context.process)["version"] == 3
        assert generator.check(ToolingFixture(tmp_path).context.process)["version"] == 3

        document["documentation"] = "A context of the tests that changed."
        (folder / "test.json").write_text(json.dumps(document), encoding="utf-8")
        with pytest.raises(OutdatedContractError) as raised:
            generator.check(ToolingFixture(tmp_path).context.process)
        assert "The description in `engine/contract` or a header that engine parts compile in changed since version 3 of the contract." in raised.value.message

        assert generator.generate(ToolingFixture(tmp_path).context.process)["version"] == 4
        assert generator.check(ToolingFixture(tmp_path).context.process)["version"] == 4
        assert json.loads((folder / "contract.json").read_text(encoding="utf-8"))["version"] == 4

        # Every source includes the headers of the contexts, so the number reaches only the sources that include its own header.
        headers = [path for path in (tmp_path / "engine").rglob("*.h*") if path.name != "HaylenContractVersion.h"]
        assert headers and not any("HaylenContractVersion.h" in path.read_text(encoding="utf-8") for path in headers)

        # The code that the writers give the generated headers belongs to the contract too, since a prebuilt engine part holds it.
        client = CppLayerWriter.client
        monkeypatch.setattr(CppLayerWriter, "client", lambda *arguments: client(*arguments) + "\n// Another client.\n")
        with pytest.raises(OutdatedContractError) as raised:
            generator.check(ToolingFixture(tmp_path).context.process)
        assert "changed since version 4 of the contract." in raised.value.message
        assert generator.generate(ToolingFixture(tmp_path).context.process)["version"] == 5

    def test_a_generated_file_edited_by_hand_fails_the_check_and_is_found_without_the_generator(self, tmp_path):
        ContractFixture.folder(tmp_path, [ContractFixture.document()])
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
        document = ContractFixture.document()
        folder = ContractFixture.folder(tmp_path, [document])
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
