import re
from collections.abc import Iterator
from dataclasses import dataclass
from typing import ClassVar

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources


class AndroidJni:
    """What the C++ of the Android runtime and the Java of the `haylen` library say about each other, read from their sources."""

    FOLDER = "engine/src/runtime/android/"
    JAVA = Repository.ENGINE / "platform" / "android"
    ENGINE_PACKAGE = "dev/haylen/"
    # The helpers of `android::Jni` through which each capability looks up its class and its methods of the library, a class either in a name of its own or inside the lookup of the method.
    CLASS_LOOKUP = re.compile(r'(\w+)\s*=\s*jni->findClass\("([^"]+)"\)')
    METHOD_LOOKUP = re.compile(r'(\w+)\s*=\s*jni->findMethod\((?:(\w+)|jni->findClass\("([^"]+)"\)),\s*"([^"]+)",\s*"([^"]+)"\)')
    CALL = re.compile(r"\bjni->(call\w*)\((?:\w+\.)?(\w+)")
    # The member of the union `jvalue` that an argument fills, such as the `z` of `{.z = value}`.
    ARGUMENT = re.compile(r"^(?:jvalue)?\{\.(\w) = ")
    EXPORT = re.compile(r"JNIEXPORT (\w+) JNICALL Java_dev_haylen_(\w+)_(native\w+)\(JNIEnv\*[^,]*, jclass(?:, )?([^)]*)\)")
    NATIVE = re.compile(r"\bstatic native ([\w.\[\]]+) (native\w+)\(([^)]*)\);")
    TYPES: ClassVar[dict[str, str]] = {"V": "void", "Z": "boolean", "B": "byte", "C": "char", "S": "short", "I": "int", "J": "long", "F": "float", "D": "double"}

    @dataclass(frozen=True)
    class Method:
        """A static method of the library as the runtime looks it up, in the name that holds it."""

        holder: str
        name: str
        arguments: tuple[str, ...]
        result: str

        @property
        def member(self) -> str:
            """The method as an R8 rule writes it, such as `static byte[][] launchArguments()`."""
            java = AndroidJni.java_type
            return f"static {java(self.result)} {self.name}({', '.join(java(argument) for argument in self.arguments)})"

        @property
        def signature(self) -> str:
            """The method as its Java source writes it, whose types carry no package."""
            short = AndroidJni.short_type
            return f"{short(self.result)} {self.name}({', '.join(short(argument) for argument in self.arguments)})"

    @dataclass(frozen=True)
    class Call:
        """A call of a method through a helper of `android::Jni`, with the member of `jvalue` that each argument fills, or `None` where the source names none."""

        source: str
        helper: str
        holder: str
        arguments: tuple[str | None, ...]

    @staticmethod
    def sources() -> dict[str, str]:
        return {name: text for name, text in EngineSources.read().items() if name.startswith(AndroidJni.FOLDER)}

    @staticmethod
    def java_type(descriptor: str) -> str:
        """The Java type of a JNI descriptor with its package, such as `byte[]` of `[B`."""
        element = descriptor.lstrip("[")
        name = element[1:-1].replace("/", ".") if element.startswith("L") else AndroidJni.TYPES[element]
        return name + "[]" * (len(descriptor) - len(element))

    @staticmethod
    def short_type(descriptor: str) -> str:
        return re.split(r"[.$]", AndroidJni.java_type(descriptor))[-1]

    @staticmethod
    def methods(text: str) -> Iterator[tuple[str, AndroidJni.Method]]:
        """The methods that a source looks up, each with the binary name of its class."""
        classes = dict(AndroidJni.CLASS_LOOKUP.findall(text))
        for holder, owner, inline, name, descriptor in AndroidJni.METHOD_LOOKUP.findall(text):
            arguments, result = descriptor.removeprefix("(").split(")")
            yield inline or classes[owner], AndroidJni.Method(holder, name, tuple(re.findall(r"\[*(?:L[^;]+;|\w)", arguments)), result)

    @staticmethod
    def lookups() -> dict[str, set[AndroidJni.Method]]:
        """The methods that the runtime looks up in each class of the library, by the binary name of the class."""
        found: dict[str, set[AndroidJni.Method]] = {}
        for text in AndroidJni.sources().values():
            for name in dict(AndroidJni.CLASS_LOOKUP.findall(text)).values():
                if name.startswith(AndroidJni.ENGINE_PACKAGE):
                    found.setdefault(name, set())
            for owner, method in AndroidJni.methods(text):
                found.setdefault(owner, set()).add(method)
        return found

    @staticmethod
    def calls(source: str, text: str) -> Iterator[AndroidJni.Call]:
        for match in AndroidJni.CALL.finditer(text):
            arguments = AndroidJni.split(AndroidJni.enclosed(text, text.index("(", match.end(1))))[1:]
            values = AndroidJni.split(arguments[0].strip().removeprefix("{").removesuffix("}")) if arguments else []
            kinds = tuple(found[1] if (found := AndroidJni.ARGUMENT.match(value.strip())) else None for value in values)
            yield AndroidJni.Call(source, match[1], match[2], kinds)

    @staticmethod
    def enclosed(text: str, start: int) -> str:
        """The text between the parenthesis at a place and the one that closes it."""
        depth = 0
        for place in range(start, len(text)):
            depth += {"(": 1, ")": -1}.get(text[place], 0)
            if depth == 0:
                return text[start + 1 : place]
        return ""

    @staticmethod
    def split(text: str) -> list[str]:
        """The parts of a list between the commas that no bracket encloses."""
        parts = [""]
        depth = 0
        for letter in text:
            depth += {"(": 1, "{": 1, ")": -1, "}": -1}.get(letter, 0)
            if letter == "," and depth == 0:
                parts.append("")
            else:
                parts[-1] += letter
        return parts if text.strip() else []

    @staticmethod
    def java_classes() -> dict[str, str]:
        """The source of each Java class of the Android libraries by its name."""
        return {path.stem: path.read_text(encoding="utf-8") for path in AndroidJni.JAVA.glob("*/src/main/java/**/*.java")}

    @staticmethod
    def types_of(parameters: str) -> list[str]:
        """The types of the parameters of a method in Java or C++, without their annotations and names."""
        words = [[word for word in part.split() if not word.startswith("@") and word != "final"] for part in AndroidJni.split(parameters)]
        return [part[0] for part in words]
