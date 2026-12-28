import re

from haylen.core.repository import Repository
from tests.support.android_jni import AndroidJni


class AndroidKeepRulesTest:
    """The capabilities of the Android runtime find the Java classes and static methods of the `haylen` library by name while `JNI_OnLoad` provides them, which fails the start of the app when one is missing, so the R8 rules that the library hands to apps keep every class and method that the C++ of the runtime looks up, as it looks them up."""

    RULES = Repository.ENGINE / "platform" / "android" / "haylen" / "consumer-rules.pro"
    # A lookup of JNI with a literal name, which must name no class of the library outside the helpers.
    RAW_LOOKUP = re.compile(r'\b(FindClass|GetMethodID|GetStaticMethodID|GetFieldID|GetStaticFieldID)\s*\([^;]*"' + AndroidJni.ENGINE_PACKAGE)
    KEEP = re.compile(r"-keep class ([\w.$]+) \{([^}]*)\}")

    @staticmethod
    def kept() -> dict[str, set[str]]:
        """The members that the rules keep in each class by its binary name, with `*` for a class kept whole."""
        rules = AndroidKeepRulesTest.RULES.read_text(encoding="utf-8")
        kept: dict[str, set[str]] = {}
        for name, body in AndroidKeepRulesTest.KEEP.findall(rules):
            members = {" ".join(line.strip().rstrip(";").split()) for line in body.splitlines() if line.strip()}
            kept.setdefault(name.replace(".", "/"), set()).update(members)
        return kept

    def test_the_rules_of_r8_keep_every_class_and_method_that_the_runtime_looks_up_by_name(self):
        lookups = {name: {method.member for method in methods} for name, methods in AndroidJni.lookups().items()}
        kept = AndroidKeepRulesTest.kept()

        assert "dev/haylen/HaylenActivity" in lookups
        missing_classes = sorted(name for name in lookups if name not in kept)
        missing_methods = sorted(f"{name}: {member}" for name, members in lookups.items() if name in kept and "*" not in kept[name] for member in members - kept[name])
        assert missing_classes == []
        assert missing_methods == []

    def test_the_runtime_looks_up_the_classes_of_the_library_only_through_its_helpers(self):
        raw = sorted(name for name, text in AndroidJni.sources().items() if AndroidKeepRulesTest.RAW_LOOKUP.search(text))
        assert raw == []
