import re
from typing import ClassVar

from tests.support.android_jni import AndroidJni


class AndroidJniTest:
    """The C++ of the Android runtime and the Java of the `haylen` library agree on the types of what crosses JNI, which no compiler compares and which ends the process of an app where they differ. The checks read the classes, the methods and the native functions by their sources, so what a class of an object holds, the type that C++ casts an object of `callObject` to and the JNI of dependencies stay out of their reach."""

    # What each helper of `android::Jni` reads from the method that it calls, as the start of its JNI descriptor.
    ANSWERS: ClassVar[dict[str, str]] = {"call": "V", "callBoolean": "Z", "callText": "[B", "callTexts": "[[B", "callObject": "[L"}
    NATIVE_TYPES: ClassVar[dict[str, str]] = {
        "void": "void",
        "boolean": "jboolean",
        "int": "jint",
        "long": "jlong",
        "float": "jfloat",
        "double": "jdouble",
        "byte[]": "jbyteArray",
        "short[]": "jshortArray",
        "int[]": "jintArray",
        "long[]": "jlongArray",
        "float[]": "jfloatArray",
    }

    @staticmethod
    def native_type(java: str) -> str:
        """The type of JNI that a native function takes for a type of Java."""
        return AndroidJniTest.NATIVE_TYPES.get(java, "jobjectArray" if java.endswith("[]") else "jobject")

    @staticmethod
    def answers(helper: str, result: str) -> bool:
        return result[0] in "[L" if helper == "callObject" else result == AndroidJniTest.ANSWERS[helper]

    def test_the_methods_that_the_runtime_looks_up_have_the_types_of_their_java_sources(self):
        sources = AndroidJni.java_classes()
        wrong = []
        for owner, methods in AndroidJni.lookups().items():
            for method in methods:
                source = sources[owner.rpartition("/")[2]]
                declared = re.findall(r"\bstatic (?!native)([\w.\[\]]+) " + method.name + r"\(([^)]*)\)", source)
                signatures = {f"{result.rpartition('.')[2]} {method.name}({', '.join(name.rpartition('.')[2] for name in AndroidJni.types_of(parameters))})" for result, parameters in declared}
                if method.signature not in signatures:
                    wrong.append(f"{owner}: {method.signature} is {sorted(signatures)} in Java")
        assert sorted(wrong) == []

    def test_each_call_passes_and_reads_the_types_of_its_method(self):
        wrong = []
        checked = 0
        for source, text in AndroidJni.sources().items():
            held = {method.holder: method for _, method in AndroidJni.methods(text)}
            for call in AndroidJni.calls(source, text):
                # A method that a function takes as its parameter has no lookup beside its call.
                if call.holder not in held:
                    continue
                checked += 1
                method = held[call.holder]
                wanted = ["l" if argument[0] in "[L" else argument.lower() for argument in method.arguments]
                passes = len(wanted) == len(call.arguments) and all(kind in (None, want) for kind, want in zip(call.arguments, wanted, strict=True))
                if not passes or not AndroidJniTest.answers(call.helper, method.result):
                    wrong.append(f"{source}: {call.helper} of {method.signature} passes {call.arguments}")
        assert checked > 60
        assert sorted(wrong) == []

    def test_the_native_methods_of_java_and_their_functions_take_the_same_types(self):
        native = AndroidJniTest.native_type
        java = {
            f"{native(result)} {owner}.{name}({', '.join(native(kind) for kind in AndroidJni.types_of(parameters))})"
            for owner, text in AndroidJni.java_classes().items()
            for result, name, parameters in AndroidJni.NATIVE.findall(text)
        }
        functions = {
            f"{result} {owner}.{name}({', '.join(AndroidJni.types_of(parameters))})" for text in AndroidJni.sources().values() for result, owner, name, parameters in AndroidJni.EXPORT.findall(text)
        }
        assert len(java) > 60
        assert sorted(java ^ functions) == []
