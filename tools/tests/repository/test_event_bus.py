import re

from haylen.core.repository import Repository


class EventBusTest:
    """Every event of the bus is a C++ type of the type registry, so C++ reads its values as they are and only the Lua layer builds tables from them. No event type carries JSON, and the bus takes none."""

    SOURCE_SUFFIXES = frozenset({".cpp", ".hpp", ".mm"})
    STRUCT = re.compile(r"\b(?:struct|class)\s+(\w+)(?:\s+final)?\s*(?::[^{;]*)?\{")
    EVENT = re.compile(r"TypeDescriptor::Category::Event\b")
    JSON = re.compile(r"\bJson\b")

    @staticmethod
    def find_body(text: str, start: int) -> str:
        """Returns the text from the brace at `start` to the brace that closes it."""
        depth = 0
        for index in range(start, len(text)):
            if text[index] == "{":
                depth += 1
            elif text[index] == "}":
                depth -= 1
                if depth == 0:
                    return text[start : index + 1]
        return text[start:]

    @staticmethod
    def is_event(body: str) -> bool:
        """Whether a body declares an event itself, and not only through the event types nested in it."""
        if not EventBusTest.EVENT.search(body):
            return False
        nested = (EventBusTest.find_body(body, match.end() - 1) for match in EventBusTest.STRUCT.finditer(body))
        return not any(EventBusTest.EVENT.search(inner) for inner in nested)

    @staticmethod
    def find_json_events(text: str) -> list[str]:
        """Names every event type of a source whose body names JSON, with its line."""
        found = []
        for match in EventBusTest.STRUCT.finditer(text):
            body = EventBusTest.find_body(text, match.end() - 1)
            if EventBusTest.is_event(body) and EventBusTest.JSON.search(body):
                found.append(f"{text.count(chr(10), 0, match.start()) + 1}: {match.group(1)}")
        return found

    def test_bus_takes_no_json(self):
        bus = (Repository.ENGINE / "include" / "haylen" / "core" / "EventBus.hpp").read_text(encoding="utf-8")
        assert EventBusTest.JSON.search(bus) is None

    def test_event_types_carry_no_json(self):
        found = []
        for root in (Repository.ENGINE / "include", Repository.ENGINE / "src", Repository.ENGINE / "lua", Repository.ENGINE / "bench", Repository.ENGINE / "tests"):
            for path in sorted(root.rglob("*")):
                if path.suffix in EventBusTest.SOURCE_SUFFIXES:
                    name = path.relative_to(Repository.ROOT).as_posix()
                    found.extend(f"{name}:{event}" for event in EventBusTest.find_json_events(path.read_text(encoding="utf-8")))
        assert found == []

    def test_finds_an_event_type_with_json(self):
        source = 'class Publisher {\n    core::Json state;\n\n    struct Broken {\n        core::Json data;\n\n        static void describe(core::TypeBuilder<Broken>& type) {\n            type.name("Broken").category(core::TypeDescriptor::Category::Event);\n        }\n    };\n};\n'
        assert EventBusTest.find_json_events(source) == ["4: Broken"]
