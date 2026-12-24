import re
from pathlib import Path

from haylen.contract.contract_description import ContractDescription
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.model.plugin_manifest import PluginManifest


class PluginScaffold:
    """Creates a plugin from `templates/plugin`, with its id in the names of its files, classes and modules and the version of the plugin contract of this Haylen, whose native part answers its method and sends its event on every platform from its first build."""

    TEMPLATE = Repository.TEMPLATES / "plugin"
    ID = re.compile(r"[a-z][a-z0-9]*(-[a-z0-9]+)*")
    IGNORED = frozenset({".DS_Store"})
    # The words that Kotlin reserves and Java does not, which a Kotlin source writes between backticks in the name of a package, such as `in` for an identifier under the domain of India.
    KOTLIN_WORDS = frozenset({"as", "fun", "in", "is", "object", "typealias", "typeof", "val", "var", "when"})
    # The words that Java reserves, which no part of the package of an Android module may be, since Gradle writes Java sources into that package.
    JAVA_WORDS = frozenset(
        {
            "abstract",
            "assert",
            "boolean",
            "break",
            "byte",
            "case",
            "catch",
            "char",
            "class",
            "const",
            "continue",
            "default",
            "do",
            "double",
            "else",
            "enum",
            "extends",
            "false",
            "final",
            "finally",
            "float",
            "for",
            "goto",
            "if",
            "implements",
            "import",
            "instanceof",
            "int",
            "interface",
            "long",
            "native",
            "new",
            "null",
            "package",
            "private",
            "protected",
            "public",
            "return",
            "short",
            "static",
            "strictfp",
            "super",
            "switch",
            "synchronized",
            "this",
            "throw",
            "throws",
            "transient",
            "true",
            "try",
            "void",
            "volatile",
            "while",
        }
    )
    PACKAGE = re.compile(r"[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z][A-Za-z0-9_]*)*")

    @staticmethod
    def tokens(identifier: str, package: str | None = None) -> dict[str, str]:
        """The tokens of the template, one for each meaning: the id, the id with underscores, which the entry and the C++ namespace of its engine part build on, the id in camelCase, which its tool extension and its command take, the class name, the Kotlin package, `com.haylen.plugins.` with the id without dashes unless the caller names one, the name and the version of the contract."""
        words = identifier.split("-")
        return {
            "{{ID}}": identifier,
            "{{SYMBOL}}": "_".join(words),
            "{{CAMEL}}": words[0] + "".join(word.capitalize() for word in words[1:]),
            "{{NAME}}": "".join(word.capitalize() for word in words),
            "{{KOTLIN_PACKAGE}}": package or "com.haylen.plugins." + "".join(words),
            # The name of the plugin for people, which no identifier spells.
            "{{TITLE}}": " ".join(word.capitalize() for word in words),
            # The template quotes the version of the contract, so it stays a JSON document, and the plugin takes it as a number.
            '"{{CONTRACT}}"': str(ContractDescription.recorded_version(Repository.ENGINE / "contract")),
        }

    @staticmethod
    def kotlin_tokens(tokens: dict[str, str]) -> dict[str, str]:
        """The tokens as a Kotlin source takes them, with the reserved words of the package between backticks."""
        parts = tokens["{{KOTLIN_PACKAGE}}"].split(".")
        return {**tokens, "{{KOTLIN_PACKAGE}}": ".".join(f"`{part}`" if part in PluginScaffold.KOTLIN_WORDS else part for part in parts)}

    @staticmethod
    def reserved_word(package: str) -> str | None:
        """The first part of a package that Java reserves, or nothing for a package that Java and Kotlin compile."""
        return next((part for part in package.split(".") if part in PluginScaffold.JAVA_WORDS), None)

    @staticmethod
    def substitute(text: str, tokens: dict[str, str]) -> str:
        for token, value in tokens.items():
            text = text.replace(token, value)
        return text

    @staticmethod
    def check_package(identifier: str, package: str) -> None:
        if not PluginScaffold.PACKAGE.fullmatch(package):
            raise InvalidOptionError(
                f'The package "{package}" is not a Kotlin package such as "com.example.scanner", whose parts start with a letter and hold letters, digits and underscores. Name another with "--package".'
            )
        word = PluginScaffold.reserved_word(package)
        if word is not None:
            raise InvalidOptionError(
                f'The Android part of the plugin "{identifier}" cannot compile in the package "{package}", because Java reserves the word "{word}". Name another package with "--package", such as "com.example.{word}plugin".'
            )

    @staticmethod
    def create(folder: Path, identifier: str, package: str | None = None) -> PluginManifest:
        if not PluginScaffold.ID.fullmatch(identifier):
            raise InvalidOptionError(f'The name "{identifier}" is not a plugin id. Plugin ids are "dash-case", such as "camera-scanner".')
        if identifier != folder.name:
            raise InvalidOptionError(f'A plugin folder is named after the id of its plugin, so the folder of "{identifier}" is named "{identifier}", not "{folder.name}".')
        if folder.exists() and any(folder.iterdir()):
            raise InvalidOptionError(f"The folder `{Repository.shown(folder)}` already exists and is not empty. Name a new folder or an empty one.")

        tokens = PluginScaffold.tokens(identifier, package)
        PluginScaffold.check_package(identifier, tokens["{{KOTLIN_PACKAGE}}"])
        for source in sorted(PluginScaffold.TEMPLATE.rglob("*")):
            if not source.is_file() or source.name in PluginScaffold.IGNORED:
                continue
            target = folder / PluginScaffold.substitute(source.relative_to(PluginScaffold.TEMPLATE).as_posix(), tokens)
            target.parent.mkdir(parents=True, exist_ok=True)
            written = PluginScaffold.kotlin_tokens(tokens) if source.suffix == ".kt" else tokens
            target.write_text(PluginScaffold.substitute(source.read_text(encoding="utf-8"), written), encoding="utf-8")
        return PluginManifest.load(folder)
