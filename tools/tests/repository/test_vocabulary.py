import re
from pathlib import Path

from haylen.contract.contract_generator import ContractGenerator
from haylen.core.repository import Repository


class VocabularyTest:
    """The faces of the plugin contract speak one vocabulary: a registration is an `add` that a `remove`, a `Connection` or the end of an owner undoes, never a `register`, the entry of a plugin is `haylen_plugin_<id>` and its definition, never an `init` or an `onLoad`, nothing stops hearing with an `unlisten`, and a hold ends with `release`. The tests read the identifiers of the boundary header, of every file that the description generates and of the plugin, its definition and the plugin set, outside their comments and strings, and each face of a platform joins them once it speaks the vocabulary."""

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
    )
    IDENTIFIER = re.compile(r"\b[A-Za-z_][A-Za-z0-9_]*\b")
    STRING = re.compile(r'"(?:\\.|[^"\\\n])*"')
    COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.DOTALL)
    WORD = re.compile(r"[A-Z]+(?![a-z])|[A-Z]?[a-z0-9]+")

    @staticmethod
    def files() -> list[Path]:
        boundary = Repository.ENGINE / "include" / "haylen" / "contract" / "HaylenContract.h"
        generated = ContractGenerator.repository(Repository.ROOT, "clang-format").generated_files() + ContractGenerator.tests(Repository.ROOT, "clang-format").generated_files()
        return [boundary, *generated, *(Repository.ROOT / face for face in VocabularyTest.FACES)]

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
            for identifier in sorted(VocabularyTest.identifiers(path.read_text(encoding="utf-8"))):
                words = VocabularyTest.words(identifier)
                for sequence, instead in VocabularyTest.FORBIDDEN:
                    if VocabularyTest.holds(words, sequence):
                        found.append(f'{path.relative_to(Repository.ROOT).as_posix()} names "{identifier}", where the vocabulary says {instead}')
        assert found == [], f"These names of the faces of the contract are outside its vocabulary: {found}."
