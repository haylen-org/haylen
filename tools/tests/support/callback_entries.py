import re
from pathlib import Path

from tests.support.exported_entries import ExportedEntries
from tests.support.namespace_scope import NamespaceScope


class CallbackEntries:
    """Finds the callbacks that the engine hands to C libraries and systems as function pointers, so a rule test checks that each one runs through the guard of the entries, `platform::BoundaryGuard`, or, for the functions of the tables of the plugin contract, through `core::ContractGuard`, which turns a failure into the result of the call. A callback is a static member function whose address the engine passes or stores instead of calling it, and it is a callback of C when its signature holds what only C interfaces pass: the `void*` of user data, the `argv` of an entry point, the calling conventions of Windows or the types of a C library that the engine uses. Lambdas that take the `void*` of a C callback count too, since a callback of C is a static member function of its class."""

    CLASS = re.compile(r"\b(?:class|struct)\s+(?:\w+::)*(\w+)(?:\s+final)?\s*(?::[^{;()]*)?\{")
    STATIC = re.compile(r"\bstatic\s+(?!constexpr\b|inline\b|const\b)(?:[\w:<>,]+[\s*&]+)+?(\w+)\s*\(")
    DEFINITION = re.compile(r"\b(\w+)::(\w+)\s*\(")
    REFERENCE = re.compile(r"(?<=[=(,{])\s*(&?)\s*((?:\w+::)*)(\w+)\b(?!\s*(?:[(.\[<\w]|::|->))")
    LAMBDA = re.compile(r"\[\]\s*\([^()]*\bvoid\s*\*")
    GUARD = re.compile(r"^(?:return\s+)?(?:haylen::)?(?:(?:platform::)?BoundaryGuard::run(?:Realtime)?\(__func__,|(?:core::)?ContractGuard::(?:run|call)\()")
    C_SIGNATURE = re.compile(
        r"void\s*\*|char\s*\*\s*\w*\s*\[\]|\b(?:b2\w+|ma_\w+|SDL_\w+|wl_\w+|WGPU\w+|Vk\w+|VKAPI_\w+|hb_\w+|ANative\w+|AChoreographer\w*|GameActivity\w*|ALooper\w*|AMedia\w+|HWND|HMONITOR|HDC|LPARAM|WPARAM|BOOLEAN|siginfo_t|ffi_cif|CALLBACK|WINAPI|Gl::Enum)\b"
    )
    KEYWORDS = frozenset({"int", "void", "bool", "char", "float", "double", "long", "short", "unsigned", "signed", "auto", "const", "operator"})

    def __init__(self, sources: dict[str, str]) -> None:
        self.code = {name: NamespaceScope.stripped(text) for name, text in sources.items()}
        self.statics: dict[str, set[str]] = {}
        self.owners: dict[str, list[str]] = {}
        self.definitions: dict[str, list[tuple[str, int]]] = {}
        for name, text in self.code.items():
            self.index(name, text)

    def index(self, name: str, text: str) -> None:
        """Reads the classes of a source with their static member functions and the definitions of member functions that it holds."""
        defined = []
        for head in CallbackEntries.CLASS.finditer(text):
            start = head.end() - 1
            body = text[start : NamespaceScope.matching_brace(text, start)]
            owner = head.group(1)
            defined.append(owner)
            for declaration in CallbackEntries.STATIC.finditer(body):
                if declaration.group(1) in CallbackEntries.KEYWORDS:
                    continue
                self.statics.setdefault(owner, set()).add(declaration.group(1))
                self.definitions.setdefault(f"{owner}::{declaration.group(1)}", []).append((name, start + declaration.end() - 1))
        for definition in CallbackEntries.DEFINITION.finditer(text):
            self.definitions.setdefault(f"{definition.group(1)}::{definition.group(2)}", []).append((name, definition.end() - 1))
        self.owners[name] = list(dict.fromkeys([Path(name).stem, *defined]))

    def callbacks(self) -> dict[str, list[str]]:
        """Every static member function whose address the sources take, as `Class::name`, with the sources that take it. An unqualified name that a source also gives a variable of its own is that variable."""
        found: dict[str, list[str]] = {}
        for name, text in self.code.items():
            for reference in CallbackEntries.REFERENCE.finditer(text):
                qualifier = reference.group(2).rstrip(":").split("::")[-1]
                function = reference.group(3)
                if not qualifier and re.search(rf"[\w>&*]\s+{function}\s*[={{]", text):
                    continue
                owners = [qualifier] if qualifier else self.owners[name]
                owner = next((candidate for candidate in owners if function in self.statics.get(candidate, set())), None)
                if owner is not None:
                    found.setdefault(f"{owner}::{function}", []).append(name)
        return found

    def c_callbacks(self) -> dict[str, list[str]]:
        """The callbacks whose signature only a C interface hands over."""
        return {callback: places for callback, places in self.callbacks().items() if any(CallbackEntries.is_c_signature(head) for head in self.heads(callback))}

    @staticmethod
    def is_c_signature(head: str) -> bool:
        """Whether a declaration names a type that only a C interface hands over and takes no reference, which C has none of."""
        parameters = head[head.index("(") :]
        return CallbackEntries.C_SIGNATURE.search(head) is not None and "&" not in parameters

    def heads(self, callback: str) -> list[str]:
        """The declarations and definitions of a static member function up to the end of their parameter lists."""
        found = []
        for name, parenthesis in self.definitions.get(callback, []):
            text = self.code[name]
            start = max(text.rfind(";", 0, parenthesis), text.rfind("{", 0, parenthesis), text.rfind("}", 0, parenthesis)) + 1
            end = CallbackEntries.closing(text, parenthesis)
            if end is not None:
                found.append(text[start : end + 1])
        return found

    def bodies(self, callback: str) -> list[str]:
        """The bodies of every definition of a static member function, outside its class or inside it."""
        bodies = (CallbackEntries.body_after(self.code[name], parenthesis) for name, parenthesis in self.definitions.get(callback, []))
        return [body for body in bodies if body is not None]

    @staticmethod
    def closing(text: str, parenthesis: int) -> int | None:
        """The position of the parenthesis that closes the one at the position."""
        depth = 0
        for position in range(parenthesis, len(text)):
            if text[position] == "(":
                depth += 1
            elif text[position] == ")":
                depth -= 1
                if depth == 0:
                    return position
        return None

    @staticmethod
    def body_after(text: str, parenthesis: int) -> str | None:
        """The body of the definition whose parameter list opens at the parenthesis, or nothing for a declaration or a call."""
        end = CallbackEntries.closing(text, parenthesis)
        if end is None:
            return None
        head = re.match(r"(?:\s*(?:const|noexcept|override|final|->\s*[\w:<>*&]+))*\s*", text[end + 1 :]).group(0)
        start = end + 1 + len(head)
        if not text.startswith("{", start):
            return None
        return text[start + 1 : NamespaceScope.matching_brace(text, start)]

    @staticmethod
    def is_guarded(body: str) -> bool:
        """Whether a body is one statement that runs through the guard with the name of its function, or is empty and so runs nothing that fails."""
        statement = " ".join(body.split())
        if not statement:
            return True
        return CallbackEntries.GUARD.match(statement) is not None and statement.endswith(");") and ";" not in ExportedEntries.top_level(statement[:-1])

    def problems(self, outside: dict[str, str]) -> list[str]:
        """The callbacks of C whose bodies do not run through the guard, apart from the ones that a C++ interface calls, and the lambdas that stand for callbacks of C."""
        found = []
        for callback, places in sorted(self.c_callbacks().items()):
            bodies = self.bodies(callback)
            if callback not in outside and not (bodies and all(CallbackEntries.is_guarded(body) for body in bodies)):
                found.append(f'the callback "{callback}" of {places[0]} does not run its body through the guard')
        for name, text in self.code.items():
            found += [f"{name} hands a lambda to a C interface instead of a static member function" for _ in CallbackEntries.LAMBDA.finditer(text)]
        return found
