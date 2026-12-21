import re
from pathlib import Path
from typing import ClassVar

from tests.support.namespace_scope import NamespaceScope


class SourceScope:
    """Reads what a source of each language of the repository declares at its top level and names what the rule of its language forbids there: a function or a variable outside a type, more than one type in a file, a type that the file is not named after and, in Lua, a helper outside the table of its module."""

    CPP_TYPE = re.compile(r"^(?:class|struct|union|enum(?:\s+class|\s+struct)?)\s+(?:alignas\s*\([^)]*\)\s*)?([A-Za-z_]\w*)\s*(?:final\s*)?(?::[^{]*)?\{\}")
    OBJECTIVE_C_INTERFACE = re.compile(r"^\s*@(interface|protocol)\s+(\w+)\b(?!\s*[;,])\s*(\([^)]*\))?\s*(?::\s*(\w+))?", re.MULTILINE)
    SWIFT_DECLARATION = re.compile(
        r"^(?:@\w+(?:\([^)]*\))?\s+)*(?:(?:public|private|fileprivate|internal|open|final|nonisolated|indirect)\s+)*(func|let|var|class|struct|enum|protocol|actor|extension|typealias)\s+([A-Za-z_][\w.]*)"
    )
    KOTLIN_DECLARATION = re.compile(
        r"^(?:@[\w.]+(?:\([^)]*\))?\s+)*(?:(?:public|private|internal|protected|open|final|abstract|sealed|data|enum|annotation|inner|value|inline|const|lateinit|suspend|tailrec|operator|infix|external|fun)\s+)*(fun|val|var|typealias|class|object|interface)\s+(?:<[^>]*>\s*)?([A-Za-z_][\w.]*)"
    )
    JAVA_DECLARATION = re.compile(
        r"^(?:@[\w.]+(?:\([^)]*\))?\s+)*(?:(?:public|private|protected|abstract|final|static|sealed|non-sealed|strictfp)\s+)*(class|interface|enum|record|@interface)\s+(\w+)"
    )
    SPECIALIZATION = re.compile(r"^template\s*<\s*>")
    STATEMENT_END = re.compile(r"[;{}]")
    BRACKETS: ClassVar[dict[str, int]] = {"(": 1, "{": 1, ")": -1, "}": -1}
    LUA_TOKEN = re.compile(r"""(?P<comment>--\[(?P<level>=*)\[[\s\S]*?\](?P=level)\]|--[^\n]*)|\[(?P<long>=*)\[[\s\S]*?\](?P=long)\]|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'""")
    LUA_LOCAL_FUNCTION = re.compile(r"^local\s+function\s+([\w.]+)|^local\s+([\w]+)\s*=\s*function\b|^function\s+([A-Za-z_]\w*)\s*\(")

    @staticmethod
    def cpp_types(code: str) -> list[str]:
        """The types that the code of a C++ header, without its comments, literals and preprocessor lines, defines at namespace scope, once each whatever the branches of the preprocessor that define them, without the specializations of templates that other files declare."""
        found: list[str] = []
        for statement, _ in NamespaceScope.statements(code):
            head = " ".join(NamespaceScope.ATTRIBUTE.sub("", statement).split())
            if SourceScope.SPECIALIZATION.match(head):
                continue
            matched = SourceScope.CPP_TYPE.match(NamespaceScope.without_template_head(head))
            if matched and matched.group(1) not in found:
                found.append(matched.group(1))
        return found

    @staticmethod
    def cpp_problems(code: str) -> list[str]:
        """A C++ header defines one type at namespace scope."""
        types = SourceScope.cpp_types(code)
        return [f"the {len(types)} types {', '.join(types)}"] if len(types) > 1 else []

    @staticmethod
    def global_types(code: str) -> list[str]:
        """The types that the code of a C++ source defines outside every named namespace."""
        found = []
        scopes: list[bool] = []
        start = 0
        while (mark := SourceScope.STATEMENT_END.search(code, start)) is not None:
            index = mark.start()
            if code[index] != "{":
                if code[index] == "}":
                    scopes.pop()
                start = index + 1
                continue

            head = " ".join(NamespaceScope.ATTRIBUTE.sub("", code[start:index]).split())
            namespace = NamespaceScope.NAMESPACE.match(head)
            if namespace or head == 'extern "C"':
                scopes.append(bool(namespace and namespace.group(1)))
                start = index + 1
                continue
            matched = SourceScope.CPP_TYPE.match(NamespaceScope.without_template_head(head) + "{}")
            if matched and not any(scopes) and not SourceScope.SPECIALIZATION.match(head):
                found.append(matched.group(1))
            start = NamespaceScope.matching_brace(code, index) + 1
        return found

    @staticmethod
    def objective_c_problems(text: str, prefix: str) -> list[str]:
        """An Objective-C header declares one interface or protocol of its own, whose name starts with the prefix of its owner, besides the interface of a class of a dependency that ships no header of it and that a class of the header extends."""
        declared = [(kind, name, category, parent) for kind, name, category, parent in SourceScope.OBJECTIVE_C_INTERFACE.findall(SourceScope.without_comments(text)) if not category]
        parents = {parent for _, _, _, parent in declared}
        own = list(dict.fromkeys(name for _, name, _, _ in declared if name not in parents))
        problems = [f'the interface "{name}" without the prefix "{prefix}"' for name in own if not name.startswith(prefix)]
        if len(own) > 1:
            problems.append(f"the {len(own)} interfaces {', '.join(own)}")
        return problems

    @staticmethod
    def without_comments(text: str) -> str:
        return re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.DOTALL)

    @staticmethod
    def top_level(code: str, nested_comments: bool) -> list[str]:
        """The declarations of a source of a language with braces that start at its top level, outside every block, comment and string, each on one line even where its parameters span several."""
        lines = []
        braces = 0
        parentheses = 0
        line = ""
        index = 0
        while index < len(code):
            character = code[index]
            if code.startswith('"""', index):
                end = code.find('"""', index + 3)
                index = len(code) if end < 0 else end + 3
                line += '""' if braces == 0 else ""
                continue
            if code.startswith("//", index):
                end = code.find("\n", index)
                index = len(code) if end < 0 else end
                continue
            if code.startswith("/*", index):
                index = SourceScope.block_comment_end(code, index, nested_comments)
                continue
            if character in "\"'":
                index = SourceScope.string_end(code, index)
                line += '""' if braces == 0 else ""
                continue

            if character == "{":
                braces += 1
            elif character == "}":
                braces -= 1
            elif braces == 0 and character == "\n" and parentheses == 0:
                if line.strip():
                    lines.append(" ".join(line.split()))
                line = ""
            elif braces == 0:
                parentheses += {"(": 1, ")": -1}.get(character, 0)
                line += character
            index += 1
        if line.strip():
            lines.append(" ".join(line.split()))
        return lines

    @staticmethod
    def string_end(code: str, index: int) -> int:
        """The end of a string or character literal that starts at the index, past the expressions that Kotlin interpolates with `${...}` and Swift with `\\(...)`, which may hold strings of their own."""
        quote = code[index]
        position = index + 1
        while position < len(code) and code[position] not in (quote, "\n"):
            if code.startswith("\\(", position) or code.startswith("${", position):
                position += 2
                depth = 1
                while position < len(code) and depth > 0:
                    if code[position] in "\"'":
                        position = SourceScope.string_end(code, position)
                        continue
                    depth += SourceScope.BRACKETS.get(code[position], 0)
                    position += 1
                continue
            position += 2 if code[position] == "\\" else 1
        return position + 1

    @staticmethod
    def block_comment_end(code: str, index: int, nested: bool) -> int:
        depth = 0
        while index < len(code):
            if code.startswith("/*", index):
                depth += 1 if nested or depth == 0 else 0
                index += 2
            elif code.startswith("*/", index):
                depth -= 1
                index += 2
                if depth == 0:
                    return index
            else:
                index += 1
        return index

    @staticmethod
    def file_type(path: str) -> str:
        """The type that a file is named after, the part before the `+` of a file of extensions, such as `HaylenScreen` of `HaylenScreen+Async.swift`."""
        return Path(path).stem.split("+")[0]

    @staticmethod
    def swift_problems(text: str, path: str) -> list[str]:
        """A Swift file declares no function or variable outside a type, and declares the one type that it is named after, or extends only that type in a file named `Type+Subject.swift`."""
        problems = []
        types = []
        extended = []
        for line in SourceScope.top_level(text, nested_comments=True):
            matched = SourceScope.SWIFT_DECLARATION.match(line)
            if not matched:
                continue
            kind, name = matched.groups()
            if kind in ("func", "let", "var", "typealias"):
                problems.append(f'the {"function" if kind == "func" else "declaration"} "{name}"')
            elif kind == "extension":
                extended.append(name.split(".")[0])
            elif name not in types:
                types.append(name)
        named = SourceScope.file_type(path)
        extensions_only = "+" in Path(path).stem
        if extensions_only and types:
            problems.append(f"the types {', '.join(types)} in a file of extensions")
        if not extensions_only and types != [named]:
            problems.append(f'the types {", ".join(types) or "none"} instead of "{named}" alone')
        problems += [f'an extension of "{name}"' for name in extended if name != named]
        return problems

    @staticmethod
    def kotlin_problems(text: str, path: str) -> list[str]:
        """A Kotlin file declares no function, value, variable or alias outside a class, and declares the one class, object or interface that it is named after."""
        problems = []
        types = []
        for line in SourceScope.top_level(text, nested_comments=True):
            matched = SourceScope.KOTLIN_DECLARATION.match(line)
            if not matched:
                continue
            kind, name = matched.groups()
            if kind in ("fun", "val", "var", "typealias"):
                problems.append(f'the {"function" if kind == "fun" else "declaration"} "{name}"')
            elif name not in types:
                types.append(name)
        if types != [Path(path).stem]:
            problems.append(f'the types {", ".join(types) or "none"} instead of "{Path(path).stem}" alone')
        return problems

    @staticmethod
    def java_problems(text: str, path: str) -> list[str]:
        """A Java file declares the one class that it is named after."""
        types = [matched.group(2) for line in SourceScope.top_level(text, nested_comments=False) if (matched := SourceScope.JAVA_DECLARATION.match(line))]
        return [] if types == [Path(path).stem] else [f'the types {", ".join(types) or "none"} instead of "{Path(path).stem}" alone']

    @staticmethod
    def lua_code(text: str) -> str:
        """The code of a Lua source without its comments and the contents of its strings, so only the code that declares remains."""
        return SourceScope.LUA_TOKEN.sub(lambda token: "" if token.group("comment") is not None else '""', text)

    @staticmethod
    def lua_problems(text: str) -> list[str]:
        """A Lua file keeps its helpers in the table of its module or of a class of the file, so no function is a local or a global of its own at its top level."""
        problems = []
        for line in SourceScope.lua_code(text).splitlines():
            matched = SourceScope.LUA_LOCAL_FUNCTION.match(line)
            if matched:
                problems.append(f'the function "{next(name for name in matched.groups() if name)}"')
        return problems
