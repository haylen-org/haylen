import json
from collections.abc import Iterable, Mapping
from importlib import resources
from typing import ClassVar

from jsonschema import Draft202012Validator, ValidationError
from referencing import Registry, Resource

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen


class SchemaValidator:
    """Checks a JSON document against a JSON Schema and describes every problem as a sentence that names the key and what it takes, so a manifest fails with all its problems at once."""

    RANGE_WORDS: ClassVar[dict[str, str]] = {"minimum": "at least", "exclusiveMinimum": "more than", "maximum": "at most", "exclusiveMaximum": "less than"}
    # The bound and the unit of each count that a schema limits, such as the items of a list.
    COUNT_WORDS: ClassVar[dict[str, tuple[str, str]]] = {
        "minItems": ("at least", "items"),
        "maxItems": ("at most", "items"),
        "minProperties": ("at least", "keys"),
        "maxProperties": ("at most", "keys"),
        "minLength": ("at least", "characters"),
        "maxLength": ("at most", "characters"),
    }
    TYPE_WORDS: ClassVar[dict[str, str]] = {
        "object": "an object",
        "array": "a list",
        "string": "a text",
        "integer": "a whole number",
        "number": "a number",
        "boolean": "true or false",
        "null": "null",
    }
    # The schemas ship with the tooling like its code, so a process reads each one once and keeps validating with it while the files change on disk.
    LOADED: ClassVar[dict[str, SchemaValidator]] = {}

    def __init__(self, schema: Mapping[str, object], registry: Registry | None = None) -> None:
        plain = Frozen.thaw(schema)
        Draft202012Validator.check_schema(plain)
        self.schema = plain
        self.validator = Draft202012Validator(plain, registry=registry or Registry())

    @staticmethod
    def of(name: str) -> SchemaValidator:
        """Returns the validator of a schema of the tooling, such as `haylen.schema.json`, which the process reads the first time it is asked for."""
        loaded = SchemaValidator.LOADED.get(name)
        if loaded is None:
            loaded = SchemaValidator(SchemaValidator.read(name), SchemaValidator.registry())
            SchemaValidator.LOADED[name] = loaded
        return loaded

    @staticmethod
    def read(name: str) -> dict[str, object]:
        return json.loads(resources.files("haylen.schemas").joinpath(name).read_text(encoding="utf-8"))

    @staticmethod
    def registry() -> Registry:
        """The schemas of the tooling by their file names, so a schema names the definitions of another one, such as `haylen.schema.json#/$defs/nativeLibrary`."""
        names = sorted(entry.name for entry in resources.files("haylen.schemas").iterdir() if entry.name.endswith(".schema.json"))
        return Registry().with_resources((name, Resource.from_contents(SchemaValidator.read(name))) for name in names)

    def errors(self, document: object) -> list[ValidationError]:
        return list(self.validator.iter_errors(document))

    def problems(self, document: object, unread: type | None = None) -> list[str]:
        """The sentence of every problem of a document, besides those about values of the type `unread`, which hold no value yet."""
        errors = sorted(self.errors(document), key=lambda error: [str(part) for part in error.absolute_path])
        if unread is not None:
            errors = [error for error in errors if not SchemaValidator.concerns(error, unread)]
        sentences = [SchemaValidator.sentence(error) for error in errors]
        return list(dict.fromkeys(sentences))

    @staticmethod
    def concerns(error: ValidationError, kind: type) -> bool:
        """Whether an error is about a value of a type, also in an alternative of the schema."""
        return isinstance(error.instance, kind) or any(SchemaValidator.concerns(inner, kind) for inner in error.context or ())

    def require(self, document: object, origin: str, unread: type | None = None) -> None:
        """Fails with every problem of a document, which `origin` names, such as the path of `haylen.json`, besides those about values of the type `unread`."""
        problems = self.problems(document, unread)
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The file `{origin}` has these problems:\n{lines}", origin=origin)

    @staticmethod
    def subject(path: Iterable[object]) -> str:
        """Names a place of a document in words, counting the items of a list from one, such as `The key "mode" of item 3 of "content.delivery"`, or the whole file for an empty path."""
        groups: list[tuple[str, int]] = []
        names: list[str] = []
        for part in path:
            if isinstance(part, int):
                groups.append((".".join(names), part + 1))
                names = []
            else:
                names.append(str(part))

        phrase = f'The key "{".".join(names)}"' if names else ""
        for name, number in reversed(groups):
            item = f'item {number} of "{name}"' if name else f"item {number}"
            phrase = f"{phrase} of {item}" if phrase else item[0].upper() + item[1:]
        return phrase or "The file"

    @staticmethod
    def sentence(error: ValidationError) -> str:
        subject = SchemaValidator.subject(error.absolute_path)
        kind = error.validator
        instance = error.instance
        # A key that breaks the rule of the names of its object fails with the validator of that rule, such as a pattern, and the key as its instance.
        if "propertyNames" in error.schema_path:
            detail = f" {error.schema['description']}" if "description" in error.schema else ""
            return f"{subject} has the key {json.dumps(instance)}, which does not have the form of its names.{detail}"

        if kind == "additionalProperties":
            known = sorted(error.schema.get("properties", {}))
            unknown = ", ".join(f'"{name}"' for name in sorted(set(instance) - set(known)))
            return f"{subject} has the unknown keys {unknown}. It takes {SchemaValidator.choices(known)}." if known else f"{subject} takes no keys {unknown}."
        if kind == "required":
            missing = [name for name in error.validator_value if name not in instance]
            properties = error.schema.get("properties", {})
            described = "".join(f" {properties[name]['description']}" for name in missing if "description" in properties.get(name, {}))
            return f"{subject} needs {SchemaValidator.choices(missing, 'and')}.{described}"
        if kind == "type":
            return f"{subject} must be {SchemaValidator.type_words(error.validator_value)}."
        if kind == "enum":
            return f"{subject} has the unknown value {json.dumps(instance)}. It is {SchemaValidator.choices(error.validator_value)}."
        if kind in SchemaValidator.RANGE_WORDS:
            return f"{subject} is {json.dumps(instance)}, and it must be {SchemaValidator.RANGE_WORDS[kind]} {error.validator_value}."
        if kind in {"minItems", "minProperties", "minLength"} and error.validator_value == 1:
            return f"{subject} must not be empty."
        if kind in SchemaValidator.COUNT_WORDS:
            bound, unit = SchemaValidator.COUNT_WORDS[kind]
            return f"{subject} holds {len(instance)} {unit}, and it takes {bound} {error.validator_value}."
        if kind == "uniqueItems":
            return f"{subject} names an item more than once."
        if kind == "dependentRequired":
            needed = {name: [item for item in items if item not in instance] for name, items in error.validator_value.items() if name in instance}
            parts = [f'"{name}", which works only with {SchemaValidator.choices(items, "and")}' for name, items in needed.items() if items]
            return f"{subject} has {' and '.join(parts)}."

        description = error.schema.get("description")
        detail = f" {description}" if description else ""
        if kind == "const":
            return f"{subject} must be {json.dumps(error.validator_value)}, not {json.dumps(instance)}.{detail}"
        if kind == "pattern":
            return f"{subject} has the value {json.dumps(instance)}, which does not have the form the key takes.{detail}"
        return f"{subject} does not have a form that it takes.{detail}"

    @staticmethod
    def type_words(kind: object) -> str:
        if isinstance(kind, list):
            return " or ".join(SchemaValidator.TYPE_WORDS[name] for name in kind)
        return SchemaValidator.TYPE_WORDS[str(kind)]

    @staticmethod
    def choices(values: Iterable[object], joiner: str = "or") -> str:
        quoted = [f'"{value}"' if isinstance(value, str) else json.dumps(value) for value in values]
        if len(quoted) == 1:
            return quoted[0]
        return f"{', '.join(quoted[:-1])} {joiner} {quoted[-1]}"
