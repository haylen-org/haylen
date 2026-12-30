import re
from collections.abc import Callable, Iterable, Iterator, Mapping
from dataclasses import dataclass
from typing import ClassVar

from jsonschema import ValidationError

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.schema_validator import SchemaValidator


class EnvironmentValues:
    """The one mechanism that puts the values of environment variables into a manifest: any text of `haylen.json` or `plugin.json` may hold `$ENV{NAME}`, alone or inside a longer text, and `$$ENV{NAME}` writes the text `$ENV{NAME}` itself. The value of a variable is a text that nothing reads again. A text that is only one variable becomes the number or the boolean that the schema of its key wants. A text whose variable the environment lacks, or that `later` keeps back, such as a secret parameter, stays in the document as a `Pending`, so whoever uses the value resolves it or fails with the key and the variable."""

    MARK = "$ENV{"
    FORM = re.compile(r"\$(\$ENV\{[^{}]*\})|\$ENV\{([^{}]*)\}")
    NAME = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
    BOOLEANS: ClassVar[dict[str, bool]] = {"true": True, "false": False}

    class Pending(str):
        """A text as the file holds it, whose variables have no value yet."""

        __slots__ = ()

    class Given(str):
        """The value of a variable that is the whole text of its key."""

        __slots__ = ("variable",)

        def __new__(cls, value: str, variable: str) -> EnvironmentValues.Given:
            given = super().__new__(cls, value)
            given.variable = variable
            return given

    @dataclass(frozen=True)
    class Reading:
        """A variable that a key of a manifest reads and whether the environment sets it, which never shows the value."""

        variable: str
        file: str
        path: tuple[object, ...]
        set: bool

        def describe(self) -> dict[str, object]:
            return {"variable": self.variable, "file": self.file, "key": EnvironmentValues.key(self.path), "set": self.set}

    def __init__(self, environment: Mapping[str, str], origin: str) -> None:
        self.environment = environment
        self.origin = origin

    @staticmethod
    def key(path: Iterable[object]) -> str:
        return ".".join(str(part + 1) if isinstance(part, int) else str(part) for part in path)

    @staticmethod
    def used(text: str) -> bool:
        return EnvironmentValues.MARK in text

    @staticmethod
    def names(text: str) -> tuple[str, ...]:
        """The variables that a text reads, in its order."""
        return tuple(match[2] for match in EnvironmentValues.FORM.finditer(text) if match[2] is not None)

    @staticmethod
    def whole(value: object) -> str | None:
        """The variable of a text that holds nothing else, or none."""
        match = EnvironmentValues.FORM.fullmatch(value) if isinstance(value, str) else None
        return match[2] if match is not None else None

    @staticmethod
    def texts(value: object, path: tuple[object, ...] = ()) -> Iterator[tuple[tuple[object, ...], str]]:
        """Every text of a document with its path."""
        if isinstance(value, str):
            yield path, value
        elif isinstance(value, Mapping):
            for name, item in value.items():
                yield from EnvironmentValues.texts(item, (*path, name))
        elif isinstance(value, list | tuple):
            for index, item in enumerate(value):
                yield from EnvironmentValues.texts(item, (*path, index))

    def readings(self, document: object) -> tuple[EnvironmentValues.Reading, ...]:
        """The variables that a document reads, as its file holds it."""
        return tuple(EnvironmentValues.Reading(name, self.origin, path, bool(self.environment.get(name))) for path, text in EnvironmentValues.texts(document) for name in EnvironmentValues.names(text))

    def check(self, document: object) -> None:
        """Fails on a text that opens `$ENV{` and names no variable, so a misspelled form never reaches the app as text."""
        problems = []
        for path, text in EnvironmentValues.texts(document):
            rest = EnvironmentValues.FORM.sub("", text)
            if EnvironmentValues.used(rest) or not all(EnvironmentValues.NAME.fullmatch(name) for name in EnvironmentValues.names(text)):
                problems.append(f'  {SchemaValidator.subject(path)} opens "$ENV{{" without the name of a variable. Write "$ENV{{NAME}}", or "$$ENV{{NAME}}" for that text itself.')
        if problems:
            lines = "\n".join(problems)
            raise InvalidManifestError(f"The file `{self.origin}` has these problems:\n{lines}", origin=self.origin)

    def settle(self, value: object, later: Callable[[tuple[object, ...]], bool] = lambda path: False, path: tuple[object, ...] = ()) -> object:
        """Returns a document with the values of its variables, where the texts whose paths `later` names and those that the environment has no value for stay pending."""
        if isinstance(value, str):
            return self.text(value, later(path))
        if isinstance(value, Mapping):
            return {name: self.settle(item, later, (*path, name)) for name, item in value.items()}
        if isinstance(value, list | tuple):
            return [self.settle(item, later, (*path, index)) for index, item in enumerate(value)]
        return value

    def fill(self, value: object) -> object:
        """Returns a settled value with the values of the variables of its pending texts, where those that the environment has no value for stay pending."""
        if isinstance(value, EnvironmentValues.Pending):
            return self.text(str(value))
        if isinstance(value, Mapping):
            return {name: self.fill(item) for name, item in value.items()}
        if isinstance(value, list | tuple):
            return [self.fill(item) for item in value]
        return value

    def text(self, text: str, later: bool = False) -> str:
        if not EnvironmentValues.used(text):
            return text
        if later or self.missing(text):
            return EnvironmentValues.Pending(text)
        variable = EnvironmentValues.whole(text)
        if variable is not None:
            return EnvironmentValues.Given(self.environment[variable], variable)
        return EnvironmentValues.FORM.sub(self.replacement, text)

    def replacement(self, match: re.Match[str]) -> str:
        return match[1] if match[1] is not None else self.environment[match[2]]

    def missing(self, text: str) -> tuple[str, ...]:
        """The variables of a text that the environment lacks or holds empty."""
        return tuple(dict.fromkeys(name for name in EnvironmentValues.names(text) if not self.environment.get(name)))

    def problems(self, value: object, path: tuple[object, ...] = (), left_out: Callable[[tuple[object, ...]], bool] = lambda path: False) -> list[str]:
        """The sentence of every pending text of a value at a path whose variables the environment lacks, besides those that `left_out` names."""
        return [
            f'{SchemaValidator.subject(place)} of `{self.origin}` takes its value from the environment variable "{name}", which is not set. Set it before you run the command.'
            for place, text in EnvironmentValues.texts(value, path)
            if isinstance(text, EnvironmentValues.Pending) and not left_out(place)
            for name in self.missing(text)
        ]

    def require(self, value: object, left_out: Callable[[tuple[object, ...]], bool]) -> None:
        """Fails with every problem of `problems`."""
        problems = self.problems(value, (), left_out)
        if problems:
            raise InvalidManifestError("\n".join(problems), origin=self.origin)

    @staticmethod
    def without_pending(value: object) -> object:
        """Returns a document without the keys and items whose texts are pending."""
        if isinstance(value, Mapping):
            return {name: EnvironmentValues.without_pending(item) for name, item in value.items() if not isinstance(item, EnvironmentValues.Pending)}
        if isinstance(value, list | tuple):
            return [EnvironmentValues.without_pending(item) for item in value if not isinstance(item, EnvironmentValues.Pending)]
        return value

    @staticmethod
    def escaped(value: object) -> object:
        """Returns a settled document for the package, whose texts that hold `$ENV{` of their own write it as `$$ENV{`, which the engine reads back."""
        if isinstance(value, str):
            return value.replace(EnvironmentValues.MARK, f"${EnvironmentValues.MARK}")
        if isinstance(value, Mapping):
            return {name: EnvironmentValues.escaped(item) for name, item in value.items()}
        if isinstance(value, list | tuple):
            return [EnvironmentValues.escaped(item) for item in value]
        return value

    @staticmethod
    def typed(document: object, validator: SchemaValidator) -> object:
        """Returns a settled document whose keys hold numbers and booleans where the schema wants them and a variable gave the whole text. A text that fits none stays, so the check of the schema names its key."""
        if not any(isinstance(text, EnvironmentValues.Given) for _, text in EnvironmentValues.texts(document)):
            return document
        for error in EnvironmentValues.type_errors(validator.errors(document)):
            value = EnvironmentValues.converted(error.instance, error.validator_value)
            if value is None:
                continue
            holder = document
            for part in list(error.absolute_path)[:-1]:
                holder = holder[part]
            holder[error.absolute_path[-1]] = value
        return document

    @staticmethod
    def type_errors(errors: Iterable[ValidationError]) -> Iterator[ValidationError]:
        """The errors of a type whose value a variable gave, with those of the alternatives of a schema."""
        for error in errors:
            if error.validator == "type" and isinstance(error.instance, EnvironmentValues.Given) and error.absolute_path:
                yield error
            yield from EnvironmentValues.type_errors(error.context or ())

    @staticmethod
    def converted(text: str, types: object) -> object | None:
        """The number or the boolean of a text for the types of a schema, or none for a text that is neither."""
        wanted = {types} if isinstance(types, str) else set(types)
        if "boolean" in wanted and text in EnvironmentValues.BOOLEANS:
            return EnvironmentValues.BOOLEANS[text]
        if wanted & {"integer", "number"} and re.fullmatch(r"-?(0|[1-9][0-9]*)", text):
            return int(text)
        if "number" in wanted and re.fullmatch(r"-?(0|[1-9][0-9]*)\.[0-9]+", text):
            return float(text)
        return None
