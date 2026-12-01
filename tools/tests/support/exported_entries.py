import re
from typing import ClassVar

from tests.support.namespace_scope import NamespaceScope


class ExportedEntries:
    """Reads the functions with C linkage that a C, C++ or Objective-C++ source defines, the entries that code of another language calls, and names the ones whose body does more than forward to a class through the guard of the entries, `platform::BoundaryGuard`: one statement that runs `BoundaryGuard::run` with the name of the function, whose body is one statement in turn."""

    LINKAGE = re.compile(r'\bextern\s*"C"\s*')
    NAME = re.compile(r"(\w+)\s*\((?:[^()]|\([^()]*\))*\)\s*(?:noexcept\s*)?$")
    GUARD = re.compile(r"^(?:return\s+)?haylen::platform::BoundaryGuard::run\(__func__,\s*(?:[^,\[\]]+,\s*)?\[&?\]\s*(?:\(\)\s*->\s*[\w:<>*]+\s*)?\{(?P<body>.*)\}\);$", re.DOTALL)
    CONTROL = re.compile(r"^(?:if|for|while|do|switch|try|const|constexpr|static|auto|using|throw)\b")
    OPENERS: ClassVar[dict[str, str]] = {"(": ")", "{": "}", "[": "]"}

    @staticmethod
    def definitions(text: str) -> list[tuple[str, str]]:
        """The name and the code of the body of every function with C linkage that the source defines, from a block of C linkage or a definition that names its linkage."""
        code = NamespaceScope.stripped(text)
        found = []
        index = 0
        while (linkage := ExportedEntries.LINKAGE.search(code, index)) is not None:
            start = linkage.end()
            if code.startswith("{", start):
                end = NamespaceScope.matching_brace(code, start)
                found += ExportedEntries.scan(code[start + 1 : end])
                index = end + 1
                continue
            found += ExportedEntries.scan(code[start:], once=True)
            index = start
        return found

    @staticmethod
    def scan(code: str, once: bool = False) -> list[tuple[str, str]]:
        """The functions that a stretch of code defines at its own level, or only the first declaration of it with `once`."""
        found = []
        head = ""
        index = 0
        while index < len(code):
            character = code[index]
            if character == ";":
                if once:
                    break
                head = ""
                index += 1
                continue
            if character != "{":
                head += character
                index += 1
                continue

            end = NamespaceScope.matching_brace(code, index)
            name = ExportedEntries.NAME.search(head.strip())
            if name:
                found.append((name.group(1), code[index + 1 : end]))
            if once:
                break
            head = ""
            index = end + 1
        return found

    @staticmethod
    def top_level(statement: str) -> str:
        """The characters of a statement outside every parenthesis, brace and bracket, so the separators of its arguments and initializers drop out."""
        kept = []
        closing: list[str] = []
        for character in statement:
            if character in ExportedEntries.OPENERS:
                closing.append(ExportedEntries.OPENERS[character])
                continue
            if closing and character == closing[-1]:
                closing.pop()
                continue
            if not closing:
                kept.append(character)
        return "".join(kept)

    @staticmethod
    def is_single_call(statement: str) -> bool:
        """Whether a statement is one call, maybe returned, with no control flow, declaration or assignment of its own."""
        statement = statement.strip()
        if not statement.endswith(";") or "(" not in statement:
            return False
        expression = re.sub(r"^return\s+", "", statement[:-1].strip())
        level = ExportedEntries.top_level(expression)
        assigns = re.search(r"(?<![=!<>])=(?!=)", level)
        return ";" not in level and assigns is None and not ExportedEntries.CONTROL.match(expression)

    @staticmethod
    def problems(text: str) -> list[str]:
        found = []
        for name, body in ExportedEntries.definitions(text):
            statement = " ".join(body.split())
            guarded = ExportedEntries.GUARD.match(statement)
            if guarded is None:
                found.append(f'the function "{name}" does not run its body through "BoundaryGuard::run" with its name')
            elif not ExportedEntries.is_single_call(guarded.group("body")):
                found.append(f'the function "{name}" does more than one call through the guard')
        return found
