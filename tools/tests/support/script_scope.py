import json
import posixpath
import re
from pathlib import Path


class ScriptScope:
    """Reads the statements that a JavaScript source makes at its top level and names the ones that the code rules forbid there. A script holds classes, its imports and the one entry that the platform dictates, which forwards to a class: a call of a method of a class, such as `HaylenRuntime.install(Module)`, the `self.onmessage` of a worker, the `registerProcessor` of an audio worklet, the global `Module` that Emscripten reads, or the `load(context)` that the web module of a plugin exports."""

    WHITESPACE = re.compile(r"\s+")
    # A slash starts a regular expression literal after these characters, and a division anywhere else.
    REGEX_STARTS = frozenset("(,=:[!&|?{};+-*%<>~^")
    DECLARATION = re.compile(r"^(?:export )?class [A-Z]\w*\b")
    # The statements that end with the brace of their block, without a semicolon.
    BLOCK = re.compile(r"^(?:export (?:default )?)?(?:class|(?:async )?function)\b")
    IMPORT = re.compile(r"^import\b")
    ENTRIES = (
        re.compile(r"^(?:await )?[A-Z]\w*\.\w+\([^;]*\)$"),
        re.compile(r"^new [A-Z]\w*\([^;]*\)\.\w+\([^;]*\)$"),
        re.compile(r"^self\.onmessage = \(event\) => [A-Z]\w*\.\w+\(event\)$"),
        re.compile(r'^registerProcessor\("[\w-]*", [A-Z]\w*\)$'),
        re.compile(r"^var Module = "),
        re.compile(r"^export default function load\(context\) \{ return [A-Z]\w*\.load\(context\); \}$"),
    )
    SCRIPT_TAG = re.compile(r"<script(?P<attributes>[^>]*)>(?P<code>.*?)</script>", re.DOTALL)
    # The module that an import or an export of a module names, a file next to it or the module of a plugin that the import map of the page resolves.
    IMPORT_SOURCE = re.compile(r"^\s*(?:import|export)\b[^;]*?\bfrom\s*[\"']([^\"']+)[\"']", re.MULTILINE)
    PLUGIN_MODULE = "haylen-plugin:"

    @staticmethod
    def stripped(text: str) -> str:
        """The code of a script without its comments and the contents of its strings, template literals and regular expressions, so only the code that declares remains."""
        code = []
        index = 0
        significant = ""
        while index < len(text):
            character = text[index]
            following = text[index + 1] if index + 1 < len(text) else ""
            if character == "/" and following == "/":
                index = text.find("\n", index)
                index = len(text) if index < 0 else index
                continue
            if character == "/" and following == "*":
                index = text.find("*/", index + 2) + 2
                continue
            if character in "\"'`" or (character == "/" and (significant == "" or significant in ScriptScope.REGEX_STARTS)):
                index = ScriptScope.skip_literal(text, index, character)
                code.append(character * 2)
                significant = character
                continue
            code.append(character)
            if not character.isspace():
                significant = character
            index += 1
        return "".join(code)

    @staticmethod
    def skip_literal(text: str, index: int, quote: str) -> int:
        """Returns the index after the literal that starts at `index`, whose escapes it skips, with the classes of a regular expression, where a slash ends nothing."""
        position = index + 1
        in_class = False
        while position < len(text):
            character = text[position]
            if character == "\\":
                position += 2
                continue
            if quote == "/" and character == "[":
                in_class = True
            elif quote == "/" and character == "]":
                in_class = False
            elif character == quote and not in_class:
                return position + 1
            position += 1
        return position

    @staticmethod
    def statements(code: str) -> list[str]:
        """The statements of the top level, each with its whitespace collapsed, where a statement ends with a semicolon or with the brace that closes a declaration at the top level."""
        statements = []
        current = []
        depth = 0
        for character in code:
            current.append(character)
            if character in "([{":
                depth += 1
            elif character in ")]}":
                depth -= 1
            text = "".join(current).strip()
            block_ends = character == "}" and depth == 0 and ScriptScope.BLOCK.match(text)
            if depth == 0 and (character == ";" or block_ends):
                statements.append(ScriptScope.WHITESPACE.sub(" ", text.rstrip(";")).strip())
                current = []
        rest = "".join(current).strip()
        if rest:
            statements.append(ScriptScope.WHITESPACE.sub(" ", rest))
        return statements

    @staticmethod
    def problems(text: str) -> list[str]:
        """The top-level statements of a script that are neither a class, an import nor an entry, each by its first words."""
        found = []
        for statement in ScriptScope.statements(ScriptScope.stripped(text)):
            if ScriptScope.DECLARATION.match(statement) or ScriptScope.IMPORT.match(statement):
                continue
            if any(entry.match(statement) for entry in ScriptScope.ENTRIES):
                continue
            found.append(" ".join(statement.split(" ")[:4]))
        return found

    @staticmethod
    def inline_scripts(page: str) -> list[str]:
        """The code of the scripts that a page holds inline, leaving out the scripts that it loads, its import maps and its placeholders."""
        return [match.group("code") for match in ScriptScope.SCRIPT_TAG.finditer(page) if "src=" not in match.group("attributes") and match.group("code").strip()]

    @staticmethod
    def plugin_module(root: Path, name: str, plugin: str) -> str | None:
        """The web module of the plugin `plugin` that a module of the plugins folder of `name` imports, by the `webModule` of its `plugin.json`, as the import map of the page resolves it."""
        parts = name.split("/")
        if "plugins" not in parts:
            return None
        plugins = parts[: len(parts) - parts[::-1].index("plugins")]
        folder = "/".join([*plugins, plugin])
        manifest = root / folder / "plugin.json"
        if not manifest.is_file():
            return None
        contributions = json.loads(manifest.read_text(encoding="utf-8")).get("contributions", [])
        module = next((entry for entry in contributions if entry.get("type") == "webModule"), None)
        return posixpath.normpath(f"{folder}/{module['path']}") if module else None

    @staticmethod
    def imports(root: Path, name: str, text: str) -> list[str]:
        """The modules of the repository that the module `name` imports, by their paths from the root of the repository."""
        found = []
        for source in ScriptScope.IMPORT_SOURCE.findall(text):
            if source.startswith(ScriptScope.PLUGIN_MODULE):
                target = ScriptScope.plugin_module(root, name, source[len(ScriptScope.PLUGIN_MODULE) :])
            elif source.startswith("."):
                target = posixpath.normpath(posixpath.join(posixpath.dirname(name), source))
            else:
                target = None
            if target is not None:
                found.append(target)
        return found

    @staticmethod
    def cycles(graph: dict[str, list[str]]) -> list[list[str]]:
        """Every cycle of imports of a graph of modules, each as the modules it passes through and the module it starts from again."""
        found = []
        finished: set[str] = set()
        for start in sorted(graph):
            ScriptScope.visit(graph, start, [], finished, found)
        return found

    @staticmethod
    def visit(graph: dict[str, list[str]], module: str, path: list[str], finished: set[str], found: list[list[str]]) -> None:
        if module in path:
            found.append([*path[path.index(module) :], module])
            return
        if module in finished:
            return
        for target in graph.get(module, []):
            ScriptScope.visit(graph, target, [*path, module], finished, found)
        finished.add(module)
