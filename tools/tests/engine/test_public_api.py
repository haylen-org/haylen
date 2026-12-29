import argparse
import json
from pathlib import Path

import pytest

from haylen.core.errors.changed_api_error import ChangedApiError
from haylen.engine.api_fact import ApiFact
from haylen.engine.api_list import ApiList
from haylen.engine.command_api import CommandApi
from haylen.engine.public_api import PublicApi
from tests.support.recorded_commands import RecordedCommands


class PublicApiTest:
    """The list of the public API holds one fact in each line, and the check fails on what went away, on what changed and on what callers have to give now, while everything else that is new passes."""

    SERVICE = "haylen.weather.Weather service singleton"

    @staticmethod
    def function(name: str, *parameters: tuple[str, str], **keys: object) -> dict[str, object]:
        return {
            "name": name,
            "documentation": "Tells the weather.",
            "thread": "frame",
            "errors": ["invalid"],
            "parameters": [{"name": parameter, "type": kind, "documentation": "A value."} for parameter, kind in parameters],
            **keys,
        }

    @staticmethod
    def write(root: Path, functions: list[dict[str, object]], manifest: dict[str, object], struct_type: str = "f32") -> None:
        """Writes the description and the schemas of a small repository."""
        weather = {
            "name": "Weather",
            "kind": "singleton",
            "documentation": "The weather.",
            "lua": {"reason": "A test."},
            "structs": [{"name": "Rain", "documentation": "The rain.", "fields": [{"name": "amount", "type": struct_type, "documentation": "How much."}]}],
            "functions": functions,
        }
        clouds = {"context": "clouds3d", "documentation": "The clouds.", "services": [{**weather, "name": "Clouds"}]}
        contract = root / "engine" / "contract"
        contract.mkdir(parents=True, exist_ok=True)
        (contract / "weather.json").write_text(json.dumps({"context": "weather", "documentation": "The weather.", "services": [weather]}), encoding="utf-8")
        (contract / "clouds3d.json").write_text(json.dumps(clouds), encoding="utf-8")
        (contract / "contract.json").write_text(json.dumps({"version": 1, "digest": "0" * 64, "fields": {}, "functions": {}}), encoding="utf-8")
        schemas = root / "tools" / "haylen" / "schemas"
        schemas.mkdir(parents=True, exist_ok=True)
        (schemas / "haylen.schema.json").write_text(json.dumps(manifest), encoding="utf-8")
        (schemas / "plugin.schema.json").write_text(json.dumps({"properties": {"app": {"$ref": "haylen.schema.json#/$defs/size"}}}), encoding="utf-8")

    @staticmethod
    def manifest(**window: object) -> dict[str, object]:
        return {
            "properties": {"window": {"type": "object", "properties": window}, "graphics3d": {"type": "object"}},
            "$defs": {"size": {"anyOf": [{"type": "integer"}, {"const": "whole"}, {"type": "array", "items": {"$ref": "#/$defs/size"}}]}},
        }

    @staticmethod
    def api(root: Path) -> PublicApi:
        return PublicApi(RecordedCommands(root).context, root, [ApiFact("haylen rain")])

    @pytest.fixture
    def recorded(self, tmp_path: Path) -> Path:
        """A repository whose API is recorded: one function with one parameter and a window with a width."""
        PublicApiTest.write(tmp_path, [PublicApiTest.function("rain", ("seconds", "f64"))], PublicApiTest.manifest(width={"type": "integer"}))
        PublicApiTest.api(tmp_path).record()
        return tmp_path

    def test_the_list_holds_the_api_that_no_dimension_leaves_open(self, recorded: Path):
        contract = (recorded / "engine" / "api" / "contract.txt").read_text(encoding="utf-8").splitlines()
        assert f"{PublicApiTest.SERVICE}" in contract
        assert "haylen.weather.Weather function rain on frame parameter 1 seconds f64" in contract
        assert "haylen.weather.Weather struct Rain field amount f32" in contract
        assert not [line for line in contract if "clouds3d" in line]
        assert (recorded / "engine" / "api" / "haylen-json.txt").read_text(encoding="utf-8").splitlines() == [
            "haylen.json window",
            "haylen.json window type object",
            "haylen.json window.width",
            "haylen.json window.width type integer",
        ]
        assert (recorded / "engine" / "api" / "plugin-json.txt").read_text(encoding="utf-8").splitlines() == [
            "plugin.json app",
            "plugin.json app type array",
            "plugin.json app type integer",
            'plugin.json app value "whole"',
            "plugin.json app[]",
            "plugin.json app[] holds size",
        ]

    @pytest.mark.parametrize(
        ("functions", "window", "struct_type", "lost"),
        [
            ([], {"width": {"type": "integer"}}, "f32", "haylen.weather.Weather function rain on frame"),
            ([("rain", ("minutes", "f64"))], {"width": {"type": "integer"}}, "f32", "haylen.weather.Weather function rain on frame parameter 1 seconds f64"),
            ([("rain", ("seconds", "f64"))], {}, "f32", "haylen.json window.width"),
            ([("rain", ("seconds", "f64"))], {"width": {"type": "string"}}, "f32", "haylen.json window.width type integer"),
            ([("rain", ("seconds", "f64"))], {"width": {"type": "integer"}}, "f64", "haylen.weather.Weather struct Rain field amount f32"),
            ([("rain", ("seconds", "f64"), ("wind", "f64"))], {"width": {"type": "integer"}}, "f32", "haylen.weather.Weather function rain on frame parameter 2 wind f64 required"),
            ([("rain", ("seconds", "f64")), ("snow",)], {"width": {"type": "integer"}}, "f32", "haylen.weather.Weather function snow on frame required"),
        ],
        ids=["function", "parameter", "key", "type", "field", "new parameter", "new function of a plugin"],
    )
    def test_a_change_that_breaks_a_caller_fails_with_its_fact(self, recorded: Path, functions: list, window: dict, struct_type: str, lost: str):
        PublicApiTest.write(recorded, [PublicApiTest.function(name, *parameters) for name, *parameters in functions], PublicApiTest.manifest(**window), struct_type)
        with pytest.raises(ChangedApiError) as raised:
            PublicApiTest.api(recorded).check(whole=False, since=None)
        assert f"\n  {lost}\n" in raised.value.message
        with pytest.raises(ChangedApiError):
            PublicApiTest.api(recorded).record()

    def test_what_is_new_passes_until_a_whole_check_asks_for_it(self, recorded: Path):
        functions = [PublicApiTest.function("rain", ("seconds", "f64")), PublicApiTest.function("snow", optional={"fails": "It never snows.", "documentation": "Snow."})]
        PublicApiTest.write(recorded, functions, PublicApiTest.manifest(width={"type": ["integer", "string"]}, height={"type": "integer"}))
        result = PublicApiTest.api(recorded).check(whole=False, since=None)
        assert "haylen.json window.width type string" in result["unrecorded"]
        assert "haylen.json window.height" in result["unrecorded"]
        with pytest.raises(ChangedApiError, match='Run "haylen engine api" to record it'):
            PublicApiTest.api(recorded).check(whole=True, since=None)

        PublicApiTest.api(recorded).record()
        assert PublicApiTest.api(recorded).check(whole=True, since=None)["unrecorded"] == []

    def test_an_exception_lets_a_fact_go_only_with_its_reason(self, recorded: Path):
        PublicApiTest.write(recorded, [PublicApiTest.function("rain", ("seconds", "f64"))], PublicApiTest.manifest())
        exceptions = recorded / "engine" / "api" / ApiList.EXCEPTIONS
        exceptions.write_text("haylen.json window.width\t\n", encoding="utf-8")
        with pytest.raises(ChangedApiError, match=r"Line 1 of `engine/api/except\.txt` gives no reason"):
            PublicApiTest.api(recorded).check(whole=False, since=None)

        exceptions.write_text("haylen.json window.width\tThe owner asked for it.\nhaylen.json window.width type integer\tThe owner asked for it.\n", encoding="utf-8")
        PublicApiTest.api(recorded).record()
        assert "width" not in (recorded / "engine" / "api" / "haylen-json.txt").read_text(encoding="utf-8")

    def test_a_list_that_lost_a_fact_fails_against_the_commit_before(self, recorded: Path):
        earlier = {"engine/api/commands.txt": "haylen rain\nhaylen snow\nhaylen rain --hard required\n"}
        commands = RecordedCommands(recorded, answer=lambda command: "\n".join(earlier) if "ls-tree" in command else earlier[command[-1].partition(":")[2]])
        api = PublicApi(commands.context, recorded, [ApiFact("haylen rain")])
        with pytest.raises(ChangedApiError) as raised:
            api.check(whole=False, since="origin/main")
        assert "\n  haylen snow\n" in raised.value.message
        assert "--hard" not in raised.value.message

    def test_a_command_gives_its_arguments_options_values_and_defaults(self):
        parser = argparse.ArgumentParser(add_help=False)
        parser.add_argument("app")
        parser.add_argument("--config", choices=["Debug", "Release"], default="Debug")
        parser.add_argument("--fast", action="store_true")
        assert [fact.text for fact in CommandApi.facts(("app", "build"), parser)] == [
            "haylen app build",
            "haylen app build argument 1 app",
            "haylen app build argument 1 app required",
            "haylen app build --config",
            "haylen app build --config value",
            "haylen app build --config takes Debug",
            "haylen app build --config takes Release",
            'haylen app build --config default "Debug"',
            "haylen app build --fast",
            "haylen app build --fast switch",
        ]
