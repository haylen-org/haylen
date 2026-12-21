import re
from pathlib import Path

from haylen.contract.contract_generator import ContractGenerator
from haylen.core.repository import Repository


class VocabularyTest:
    """The faces of the plugin contract speak one vocabulary: a registration is an `add` that a `remove`, a `Connection` or the end of an owner undoes, never a `register`, the entry of a plugin is `haylen_plugin_<id>` and its definition, never an `init` or an `onLoad`, nothing stops hearing with an `unlisten`, and a hold ends with `release`. The tests read the identifiers of the boundary header, of every file that the description generates, of the plugin, its definition and the plugin set and of the native faces of Apple platforms and Android with their implementations, outside their comments and strings, and each face of a platform joins them once it speaks the vocabulary."""

    # The sequences of words that an identifier never holds, by the word of the vocabulary that takes their place.
    FORBIDDEN: tuple[tuple[tuple[str, ...], str], ...] = (
        (("register",), '"add" and "remove"'),
        (("unregister",), '"remove", the "Connection" or the end of the owner'),
        (("unlisten",), 'the "Connection" or the end of the owner'),
        (("init",), 'the entry "haylen_plugin_<id>" or "define"'),
        (("initialize",), 'the entry "haylen_plugin_<id>" or "define"'),
        (("on", "load"), '"start"'),
        (("load", "with", "context"), '"start"'),
        (("end", "hold"), '"release"'),
    )
    FACES = (
        "engine/include/haylen/core/Plugin.hpp",
        "engine/include/haylen/core/PluginDefinition.hpp",
        "engine/include/haylen/core/PluginSet.hpp",
        "engine/src/core/Plugin.cpp",
        "engine/src/core/PluginDefinition.cpp",
        "engine/src/core/PluginSet.cpp",
        "engine/src/runtime/apple/HaylenConnection.mm",
        "engine/src/runtime/apple/HaylenPluginContext.mm",
        "engine/platform/apple/swift/HaylenPluginContext+Async.swift",
        "engine/platform/apple/swift/HaylenScreen+Async.swift",
    )
    # The Android face, which plugins compile against, and the classes of the engine library that implement it and start the plugins.
    ANDROID_FACE = "engine/platform/android/haylen-plugin-api/src/main/java/dev/haylen/plugin"
    ANDROID_RUNTIME = "engine/platform/android/haylen/src/main/java/dev/haylen"
    ANDROID_RUNTIME_FILES = ("HaylenRuntime*.java", "HaylenPlugins.java", "HaylenPluginProvider.java")
    ANDROID_COROUTINES = "engine/platform/android/haylen-coroutines/src/main/kotlin/dev/haylen/plugin/HaylenCoroutines.kt"
    # The headers of the Apple face, besides the registry of the handlers of an app, which the local plugin of the app replaces.
    APPLE_FACE = "engine/include/haylen/platform/apple"
    APPLE_OUTSIDE = frozenset({"HaylenBridge.h"})
    # The names that a system gives the methods of its delegates, which a face repeats as the system spells them.
    SYSTEM_NAMES = frozenset({"didRegisterForRemoteNotificationsWithDeviceToken", "didFailToRegisterForRemoteNotificationsWithError"})
    # The initializers of Objective-C and Swift, which those languages name `init`, as they name every object they make.
    INITIALIZER = re.compile(r"init(With[A-Z][A-Za-z0-9]*)?")
    INITIALIZING = frozenset({".m", ".mm", ".swift"})
    IDENTIFIER = re.compile(r"\b[A-Za-z_][A-Za-z0-9_]*\b")
    STRING = re.compile(r'"(?:\\.|[^"\\\n])*"')
    COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.DOTALL)
    WORD = re.compile(r"[A-Z]+(?![a-z])|[A-Z]?[a-z0-9]+")

    @staticmethod
    def files() -> list[Path]:
        boundary = Repository.ENGINE / "include" / "haylen" / "contract" / "HaylenContract.h"
        generated = ContractGenerator.repository(Repository.ROOT, "clang-format").generated_files() + ContractGenerator.tests(Repository.ROOT, "clang-format").generated_files()
        apple = [path for path in sorted((Repository.ROOT / VocabularyTest.APPLE_FACE).glob("*.h")) if path.name not in VocabularyTest.APPLE_OUTSIDE]
        android = sorted((Repository.ROOT / VocabularyTest.ANDROID_FACE).glob("*.java"))
        runtime = Repository.ROOT / VocabularyTest.ANDROID_RUNTIME
        implementations = sorted(path for pattern in VocabularyTest.ANDROID_RUNTIME_FILES for path in runtime.glob(pattern))
        return [boundary, *generated, *(Repository.ROOT / face for face in VocabularyTest.FACES), *apple, *android, *implementations, Repository.ROOT / VocabularyTest.ANDROID_COROUTINES]

    @staticmethod
    def identifiers(text: str) -> set[str]:
        code = VocabularyTest.COMMENT.sub(" ", VocabularyTest.STRING.sub('""', text))
        return set(VocabularyTest.IDENTIFIER.findall(code))

    @staticmethod
    def words(identifier: str) -> list[str]:
        return [word.lower() for part in identifier.split("_") for word in VocabularyTest.WORD.findall(part)]

    @staticmethod
    def holds(words: list[str], sequence: tuple[str, ...]) -> bool:
        return any(tuple(words[start : start + len(sequence)]) == sequence for start in range(len(words) - len(sequence) + 1))

    def test_the_words_split_as_the_vocabulary_reads_them(self):
        assert VocabularyTest.words("registerType") == ["register", "type"]
        assert VocabularyTest.words("HAYLEN_CORE_INIT") == ["haylen", "core", "init"]
        assert VocabularyTest.words("loadWithContext") == ["load", "with", "context"]
        assert VocabularyTest.holds(VocabularyTest.words("endHold"), ("end", "hold"))
        assert not VocabularyTest.holds(VocabularyTest.words("holdEngine"), ("end", "hold"))
        assert VocabularyTest.identifiers('// registerType\nconst char* text = "init"; addType();') == {"const", "char", "text", "addType"}

    def test_the_faces_of_the_contract_speak_the_vocabulary(self):
        found = []
        for path in VocabularyTest.files():
            for identifier in sorted(VocabularyTest.identifiers(path.read_text(encoding="utf-8")) - VocabularyTest.SYSTEM_NAMES):
                objective = path.suffix in VocabularyTest.INITIALIZING or path.parent == Repository.ROOT / VocabularyTest.APPLE_FACE
                if objective and VocabularyTest.INITIALIZER.fullmatch(identifier):
                    continue
                words = VocabularyTest.words(identifier)
                for sequence, instead in VocabularyTest.FORBIDDEN:
                    if VocabularyTest.holds(words, sequence):
                        found.append(f'{path.relative_to(Repository.ROOT).as_posix()} names "{identifier}", where the vocabulary says {instead}')
        assert found == [], f"These names of the faces of the contract are outside its vocabulary: {found}."
