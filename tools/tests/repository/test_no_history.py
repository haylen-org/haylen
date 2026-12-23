import re
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class NoHistoryTest:
    """Every file describes only what exists now, so no text tells of a rename, an earlier name, an earlier design or a change, which git holds. The words of a rule, such as "no backward-compatibility shims", and of behavior that happens at run time, such as "a node that is no longer in the tree", pass."""

    # The wording that tells of the history of the repository in English, which every file is written in, each with its signs, the texts in lowercase one of which every phrase of the wording holds, so a file is searched only for the wording whose signs it holds.
    ENGLISH: ClassVar[dict[str, tuple[str, ...]]] = {
        r"\bformerly\b": ("formerly",),
        r"\bpreviously (?:called|named|known as)\b": ("previously ",),
        r"\bused to be\b": ("used to be",),
        r"\b(?:was|were|has been|have been|got) renamed\b": (" renamed",),
        r"\brenamed from\b": ("renamed from",),
        r"\b(?:now|no longer) (?:called|named)\b": ("now called", "now named", "no longer called", "no longer named"),
        r"\b(?:the|its|their) (?:old|former|earlier|previous) (?:name|names|spelling|api|apis|type name|module name)\b": (" old ", " former ", " earlier ", " previous "),
        r"\bfor (?:backwards?|legacy) compatibility\b": (" compatibility",),
        r"\bcompatibility alias(?:es)?\b": ("compatibility alias",),
        r"`[^`\n]+`[^.`\n]{0,20}\b(?:no|without an?) alias\b": (" alias",),
        r"`[^`\n]+` (?:became|was replaced by) `[^`\n]+`": ("` became `", "` was replaced by `"),
        r"\brenamed to `": ("renamed to `",),
        r"\b(?:was|were|has been|have been) replaced (?:by|with) `": ("replaced by `", "replaced with `"),
        r"`[^`\n]+` (?:is|are) now `": (" now `",),
        r"\b(?:is|are) now (?:called|named|known as|spelled)\b": ("now called", "now named", "now known as", "now spelled"),
        # A phrase in quotes is the mention of its words, such as the list of the phrases that this test finds.
        r"(?<!\")\b(?:the|its|their) new (?:name|names|spelling)\b": (" new name", " new spelling"),
        r"\buntil now\b": ("until now",),
        r"\binstead of the (?:old|former|earlier|previous)\b": ("instead of the ",),
    }
    # The wording that tells of history in Portuguese, which only the plan of the owner is written in.
    PORTUGUESE: ClassVar[dict[str, tuple[str, ...]]] = {
        r"\bvir(?:ou|aram)\b": ("virou", "viraram"),
        r"\b(?:foi|foram) renomead[oa]s?\b": (" renomead",),
        r"\brenome(?:ou|aram)\b": ("renomeou", "renomearam"),
        r"\brenomead[oa]s? (?:para|de)\b": ("renomead",),
        r"\bsem alias\b": ("sem alias",),
        r"\bnomes? antigos?\b": (" antigo",),
        r"\bantes (?:era|eram|se chamava|se chamavam)\b": ("antes ",),
        r"\bnão (?:é|são) mais\b": (" mais",),
        r"\bpass(?:ou|aram) a se chamar\b": (" a se chamar",),
        r"\bdeix(?:ou|aram) de\b": ("deixou de", "deixaram de"),
    }
    PORTUGUESE_FILES = ("KANBAN.md",)
    # The patches of dependencies hold the text of their projects.
    SKIPPED = ("engine/cmake/patches/",)

    @staticmethod
    def text(name: str) -> str | None:
        """The text of a file, or nothing for a binary file."""
        content = (Repository.ROOT / name).read_bytes()
        if b"\0" in content:
            return None
        try:
            return content.decode("utf-8")
        except UnicodeDecodeError:
            return None

    @staticmethod
    def phrases(text: str, wording: dict[str, tuple[str, ...]]) -> list[tuple[int, str]]:
        """The phrases of a text that tell of history, each with its line."""
        lowered = text.lower()
        patterns = [pattern for pattern, signs in wording.items() if any(sign in lowered for sign in signs)]
        return [(text.count("\n", 0, match.start()) + 1, match.group(0)) for pattern in patterns for match in re.finditer(pattern, text, re.IGNORECASE)]

    @staticmethod
    def found(name: str, wording: dict[str, tuple[str, ...]]) -> list[str]:
        return [f"{name}:{number}: {phrase}" for number, phrase in NoHistoryTest.phrases(NoHistoryTest.text(name) or "", wording)]

    def test_no_file_records_history(self):
        own = Path(__file__).resolve().relative_to(Repository.ROOT).as_posix()
        found = []
        for name in TrackedFiles.names():
            if name == own or name.startswith(NoHistoryTest.SKIPPED):
                continue
            found += NoHistoryTest.found(name, NoHistoryTest.ENGLISH)
            if name in NoHistoryTest.PORTUGUESE_FILES:
                found += NoHistoryTest.found(name, NoHistoryTest.PORTUGUESE)
        assert found == []

    def test_the_wording_tells_history_from_the_present(self):
        history = (
            "The type was renamed to `Gauge`.",
            "The function `ui.gauge`, formerly `ui.meter`, draws a gauge.",
            "The component `gauge`, with no alias, draws a gauge.",
            "The type `Meter` became `Gauge`.",
            "The option is kept for backward compatibility.",
            "Its old name still works.",
            "The module is renamed to `haylen.gauge`.",
            "The option was replaced by `scale`.",
            "The function `ui.meter` is now `ui.gauge`.",
            "The component is now called a gauge.",
            "Apps take the new name of the module.",
            "Until now the renderer drew every layer.",
            "The guide keeps this format instead of the earlier one.",
        )
        present = (
            "No shortcuts, dead or obsolete code, legacy compatibility paths or backward-compatibility shims.",
            "A 3D type that arrives with the name of a 2D type renames both in the same change, with no alias.",
            "An element that is no longer there ignores it.",
            "A renamed or copied file stores nothing new.",
            "Every write replaces the old file.",
            "Enums keep their names, so old names keep their meaning.",
            "public boolean requestFocus(int direction, Rect previouslyFocusedRect)",
            "A plugin named after a verb is renamed to the thing it owns.",
            "The module file was removed, and no code of the app requires it.",
            "A swapchain that was replaced by a new one presents nothing.",
            "The window is now visible, so its first frame shows.",
            'The test finds "the new name" and "renamed to".',
        )
        history_pt = (
            "- [x] O `ui::Meter` virou `ui::Gauge`, sem alias.",
            "Os arquivos foram renomeados com traço.",
            "A resposta não é mais copiada a cada `await`.",
        )
        present_pt = ("- [ ] Renomear o componente com o nome comum da área.", "Um arquivo temporário renomeado no sucesso.")
        assert [line for line in history if not NoHistoryTest.phrases(line, NoHistoryTest.ENGLISH)] == []
        assert [line for line in present if NoHistoryTest.phrases(line, NoHistoryTest.ENGLISH)] == []
        assert [line for line in history_pt if not NoHistoryTest.phrases(line, NoHistoryTest.PORTUGUESE)] == []
        assert [line for line in present_pt if NoHistoryTest.phrases(line, NoHistoryTest.PORTUGUESE)] == []
