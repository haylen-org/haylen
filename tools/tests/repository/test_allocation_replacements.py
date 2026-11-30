import re

from haylen.core.repository import Repository


class AllocationReplacementsTest:
    """A program of the engine that replaces the plain allocation functions to count what it allocates, such as a test program or a benchmark, replaces the array and nothrow forms too. A sanitizer replaces every form that a program leaves out, so a program that replaces only some forms would free the allocations of the sanitizer with its own `free`."""

    FORMS = (
        "void* operator new(std::size_t size)",
        "void* operator new[](std::size_t size)",
        "void* operator new(std::size_t size, const std::nothrow_t&)",
        "void* operator new[](std::size_t size, const std::nothrow_t& tag)",
        "void operator delete(void* memory)",
        "void operator delete(void* memory, std::size_t)",
        "void operator delete[](void* memory)",
        "void operator delete[](void* memory, std::size_t)",
        "void operator delete(void* memory, const std::nothrow_t&)",
        "void operator delete[](void* memory, const std::nothrow_t&)",
    )
    REPLACEMENT = re.compile(r"^void\*? operator (?:new|delete)(?:\[\])?\([^)]*\)", re.MULTILINE)

    @staticmethod
    def missing_forms(text: str) -> list[str]:
        """The forms that a source which replaces the plain allocation functions leaves out, or none for a source that replaces none."""
        replaced = set(AllocationReplacementsTest.REPLACEMENT.findall(text))
        if AllocationReplacementsTest.FORMS[0] not in replaced:
            return []
        return [form for form in AllocationReplacementsTest.FORMS if form not in replaced]

    def test_every_replacement_replaces_every_form(self):
        found = []
        for path in sorted(Repository.ENGINE.rglob("*.cpp")):
            missing = AllocationReplacementsTest.missing_forms(path.read_text(encoding="utf-8"))
            found += [f"{path.relative_to(Repository.ROOT).as_posix()}: {form}" for form in missing]
        assert found == []

    def test_the_scan_finds_a_replacement_that_leaves_forms_out(self):
        source = "void* operator new(std::size_t size) {\n}\n\nvoid operator delete(void* memory) noexcept {\n}\n"
        assert AllocationReplacementsTest.missing_forms(source) == list(AllocationReplacementsTest.FORMS[1:4]) + list(AllocationReplacementsTest.FORMS[5:])
        assert AllocationReplacementsTest.missing_forms("int main() {\n}\n") == []
