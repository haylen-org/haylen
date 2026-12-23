import re
from typing import ClassVar

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class EngineMessagesTest:
    """The messages of the engine, of its Lua bindings, of its native code and of the content tool speak to an app developer who never saw the code of the engine, so every text that a throw, a Lua error, a rejected promise, a failure of the bridge or a log line carries is a whole sentence once its parts are joined, and holds no path of a JSON document, no name of a class, a member or a constant of the code, no code of an enum and no name of the standard library."""

    # The calls of C++ whose texts reach a person: a thrown exception, a Lua error, the reason of a bad argument, a rejected promise and a line of the log.
    CALL = re.compile(r"\bthrow\s+[\w:]+\s*[({]|\bluaL_(?:error|argerror)\s*\(|\bLog::(?:error|warning|info|debug)\s*\(|\breject(?:Handled)?\s*\(")
    # The calls of Java, Kotlin, Swift and JavaScript whose texts reach a person: a thrown exception or error, a failure of the bridge, a rejected promise and a line of the log or the console.
    NATIVE_CALL = re.compile(
        r"\bthrow\s+(?:new\s+)?\w+\s*\(|\bnew\s+(?:\w*Error|HaylenFailure)\s*\(|\bHaylenFailure\s*\(|\bLog\.[ewid]\s*\(|\bconsole\.(?:error|warn|info|log)\s*\(|\.failure\s*\(|\breject\s*\("
    )
    # A helper of a file that receives the part of a sentence that a thrown text gives and makes the whole sentence with its subject, such as the expression that does not read.
    HELPER = re.compile(r"throw\s+[a-z]\w*\s*\(")
    # An index of a list after a name, with a number or a value that the message fills in, the root of a JSON path, a constant of the code, a code of an enum, a name of the standard library, a method of the Java code of the engine, a name of a class with one of its members and a library that the engine uses.
    INTERNAL = re.compile(r"\w\[(?:\d+|\{\})\]|\$\.|\bk[A-Z][A-Za-z0-9]+\b|\bCode::|\bstd::|\bdev\.haylen\.\w+\.\w+|\b[A-Za-z_]\w*::[A-Za-z_]|\b(?:SDL|Varn|nlohmann)\b")
    # The values that a message fills in: a field of a format, of printf or of a template literal of JavaScript, and an interpolation of Swift.
    VALUE = re.compile(r"\{[^{}\s]*\}|%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z|j|t)?[sdifuxXcpg]|\$\{[^}]*\}|\\\([^)]*\)")
    LIBRARY_TEXT = re.compile(r"\b(?:ma_result_description|SDL_GetError)\s*\(")
    CONTRACT_TEXT = re.compile(r'throw std::(?:logic_error|invalid_argument|out_of_range)\(\s*(?:std::format\(\s*)?"')
    GPU_SOURCES = ("engine/src/gpu/*.cpp", "engine/src/gpu/*.hpp", "engine/src/gpu/*.mm")
    SOURCES = (
        "engine/src/*.cpp",
        "engine/src/*.hpp",
        "engine/src/*.mm",
        "engine/include/*.hpp",
        "engine/lua/src/*.cpp",
        "engine/lua/src/*.hpp",
        "engine/lua/include/*.hpp",
        "engine/tools/*.cpp",
        "engine/tools/*.hpp",
    )
    NATIVE_SOURCES = ("engine/platform/*.java", "engine/platform/*.kt", "engine/platform/*.swift", "engine/platform/*.js")
    # The tests of the Android library check the engine, and their texts reach no person.
    NATIVE_TESTS = ("/src/test/", "/src/androidTest/")
    QUOTES: ClassVar[dict[str, str]] = {'"': '"', "'": "'", "`": "`"}

    @staticmethod
    def literal_end(source: str, index: int) -> int:
        """The place after the string literal that opens at `index`, a raw string of C++ included."""
        if source.startswith('R"', index - 1) and not (source[index - 2].isalnum() or source[index - 2] == "_"):
            opening = source.index("(", index)
            closing = ")" + source[index + 1 : opening] + '"'
            return source.index(closing, opening) + len(closing)
        quote = source[index]
        end = index + 1
        while end < len(source) and source[end] != quote:
            end += 2 if source[end] == "\\" else 1
        return end + 1

    @staticmethod
    def arguments(source: str, start: int) -> tuple[list[str], int]:
        """The arguments of the call whose bracket opens before `start`, each as its text, and the place where the call ends."""
        parts = []
        depth = 1
        index = start
        begin = start
        while index < len(source) and depth > 0:
            character = source[index]
            # An apostrophe after a digit or a letter separates the digits of a number, such as 1'000, and opens no character.
            if character == "'" and source[index - 1].isalnum():
                index += 1
                continue
            if character in EngineMessagesTest.QUOTES:
                index = EngineMessagesTest.literal_end(source, index)
                continue
            if character in "([{":
                depth += 1
            elif character in ")]}":
                depth -= 1
            if (character == "," and depth == 1) or depth == 0:
                parts.append(source[begin:index])
                begin = index + 1
            index += 1
        return parts, index

    @staticmethod
    def template(argument: str) -> str | None:
        """The text of an argument with each value it joins in as a pair of braces, or nothing for an argument without a string literal."""
        argument = argument.strip()
        formatted = re.match(r"(?:std::)?format\s*\(|String\.format\s*\(", argument)
        if formatted:
            inner, _ = EngineMessagesTest.arguments(argument, formatted.end())
            return EngineMessagesTest.template(inner[0]) if inner else None
        pieces = []
        depth = 0
        begin = 0
        index = 0
        while index < len(argument):
            character = argument[index]
            if character in EngineMessagesTest.QUOTES and not (character == "'" and argument[index - 1 : index].isalnum()):
                index = EngineMessagesTest.literal_end(argument, index)
                continue
            if character in "([{":
                depth += 1
            elif character in ")]}":
                depth -= 1
            elif character == "+" and depth == 0:
                pieces.append(argument[begin:index])
                begin = index + 1
            index += 1
        pieces.append(argument[begin:])
        texts = []
        found = False
        for piece in pieces:
            literal = re.fullmatch(r"""\s*(?:std::string\s*\(\s*)?((?:R?"(?:[^"\\]|\\.)*"\s*|`(?:[^`\\]|\\.)*`\s*)+)\)?(?:s|sv)?\s*""", piece, re.S)
            if literal is None:
                texts.append("{}")
                continue
            found = True
            texts.append("".join(part[1:-1] for part in re.findall(r'"(?:[^"\\]|\\.)*"|`(?:[^`\\]|\\.)*`', literal.group(1))))
        return EngineMessagesTest.VALUE.sub("{}", "".join(texts)) if found else None

    @staticmethod
    def messages(source: str, call: re.Pattern[str]) -> list[tuple[int, str, str]]:
        """The messages of a source with their lines and calls: the first argument of each call whose text holds a word and a space, which leaves out the codes of failures and the names of the log."""
        found = []
        for match in call.finditer(source):
            parts, _ = EngineMessagesTest.arguments(source, match.end())
            for part in parts:
                text = EngineMessagesTest.template(part)
                if text is not None and re.search(r"[A-Za-z]\s", text):
                    found.append((source.count("\n", 0, match.start()) + 1, match.group(0), text))
                    break
        return found

    @staticmethod
    def is_sentence(text: str) -> bool:
        """Whether a text starts with a capital letter or a value and ends with a period, a question mark, an exclamation mark or a value."""
        text = text.replace("\\n", " ").strip()
        return (text[:1].isupper() or text.startswith(("{}", '\\"'))) and text.endswith((".", "?", "!", "{}", '.\\"'))

    @staticmethod
    def sources() -> list[tuple[str, re.Pattern[str]]]:
        native = [name for name in TrackedFiles.names(*EngineMessagesTest.NATIVE_SOURCES) if not any(part in name for part in EngineMessagesTest.NATIVE_TESTS)]
        return [(name, EngineMessagesTest.CALL) for name in TrackedFiles.names(*EngineMessagesTest.SOURCES)] + [(name, EngineMessagesTest.NATIVE_CALL) for name in native]

    def test_the_rule_joins_the_parts_of_a_message(self):
        source = 'throw std::runtime_error("The image " + path + " could not load.");\nLog::error(std::format("The file \\"{}\\" is {} bytes.", name, size));\nreject(L, promise, "denied", "The person refused.");\n'
        found = [(line, text) for line, _, text in EngineMessagesTest.messages(source, EngineMessagesTest.CALL)]
        assert found == [(1, "The image {} could not load."), (2, 'The file \\"{}\\" is {} bytes.'), (3, "The person refused.")]
        native = 'throw new IllegalStateException("The activity " + name + " is gone.");\nconsole.warn(`The page ${url} did not load.`);\n'
        assert [(line, text) for line, _, text in EngineMessagesTest.messages(native, EngineMessagesTest.NATIVE_CALL)] == [(1, "The activity {} is gone."), (2, "The page {} did not load.")]

    def test_the_rule_finds_internals_in_a_message(self):
        source = 'throw std::invalid_argument("The key \\"slices[0]\\" is wrong.");\nluaL_error(L, "The value of $.window is wrong.");\ncore::Log::error("The limit is {}.", kMaxSize);\nthrow Error(Error::Code::CorruptHeader, "The code Code::CorruptHeader failed.");\nthrow std::runtime_error(std::string("The image ") + "could not load.");\nLog::warning("Item 2 of \\"plugins\\" is fine.");\nLog::error("The Java method \\"dev.haylen.HaylenBridge.dispatch\\" threw.");\nthrow std::runtime_error("SDL lists no display.");\nthrow std::logic_error("Call \\"Model3D::create\\" first.");\n'
        assert [line for line, _, text in EngineMessagesTest.messages(source, EngineMessagesTest.CALL) if EngineMessagesTest.INTERNAL.search(text)] == [1, 2, 4, 7, 8, 9]

    def test_the_rule_finds_a_message_that_is_no_sentence(self):
        source = 'throw std::invalid_argument("the node has no choice");\nluaL_error(L, "The module %s was not found");\nthrow fail("misses a closing parenthesis");\nluaL_argerror(L, 2, "expected a table");\nthrow std::runtime_error(std::format("{} is not a font.", name));\n'
        wrong = [line for line, call, text in EngineMessagesTest.messages(source, EngineMessagesTest.CALL) if not EngineMessagesTest.exempt(call) and not EngineMessagesTest.is_sentence(text)]
        assert wrong == [1, 2]

    @staticmethod
    def exempt(call: str) -> bool:
        """Whether a call gives a part of a sentence: the short reason of a bad argument, which Lua wraps into its own sentence, or the text that a helper makes a sentence of."""
        return call.startswith("luaL_argerror") or EngineMessagesTest.HELPER.match(call) is not None

    def test_no_message_of_the_engine_holds_internals(self):
        wrong = []
        for name, call in EngineMessagesTest.sources():
            for line, _, text in EngineMessagesTest.messages((Repository.ROOT / name).read_text(encoding="utf-8"), call):
                if EngineMessagesTest.INTERNAL.search(text):
                    wrong.append(f"{name}:{line}: {text}")
        assert wrong == []

    def test_every_message_of_the_engine_is_a_sentence(self):
        wrong = []
        for name, call in EngineMessagesTest.sources():
            for line, used, text in EngineMessagesTest.messages((Repository.ROOT / name).read_text(encoding="utf-8"), call):
                if not EngineMessagesTest.exempt(used) and not EngineMessagesTest.is_sentence(text):
                    wrong.append(f"{name}:{line}: {text}")
        assert wrong == []

    def test_no_source_of_the_engine_repeats_the_text_of_a_library(self):
        """The engine tells why the audio output did not open and why the window system refused a request with a sentence of Haylen, so no source reads the text that the audio library writes for a result or that the window system writes for a failure."""
        wrong = []
        for name in TrackedFiles.names(*EngineMessagesTest.SOURCES):
            source = (Repository.ROOT / name).read_text(encoding="utf-8")
            wrong.extend(f"{name}:{source.count(chr(10), 0, match.start()) + 1}" for match in EngineMessagesTest.LIBRARY_TEXT.finditer(source))
        assert wrong == []

    def test_the_rule_finds_the_text_of_a_library(self):
        source = 'throw std::runtime_error("The window could not open. " + std::string(SDL_GetError()));\ncore::Log::error("{}", ma_result_description(result));\nthrow std::runtime_error("The window could not open.");\n'
        assert len(EngineMessagesTest.LIBRARY_TEXT.findall(source)) == 2

    def test_the_rule_finds_a_contract_described_in_words(self):
        source = 'throw std::logic_error(std::format("The pipeline {} does not exist.", id));\nthrow ContractError(ContractError::Rule::PassOrder);\nthrow std::runtime_error("The GPU ran out of memory.");\n'
        assert len(EngineMessagesTest.CONTRACT_TEXT.findall(source)) == 1

    def test_the_gpu_devices_throw_the_rule_of_a_broken_contract(self):
        """Only a bug of the engine or of a port breaks the contract of a GPU device, so the devices throw `gpu::ContractError`, whose message asks the person to report it, and never a text that describes the objects of the device."""
        wrong = []
        for name in TrackedFiles.names(*EngineMessagesTest.GPU_SOURCES):
            source = (Repository.ROOT / name).read_text(encoding="utf-8")
            for match in EngineMessagesTest.CONTRACT_TEXT.finditer(source):
                wrong.append(f"{name}:{source.count(chr(10), 0, match.start()) + 1}")
        assert wrong == []
