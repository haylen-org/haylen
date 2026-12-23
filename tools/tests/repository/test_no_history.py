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
