from typing import Any

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_type import ContractType
from haylen.contract.cpp_layer_writer import CppLayerWriter


class FakeWriter:
    """Writes the fakes of the test kit `haylen::test`, one for every service and interface of the description: a final class that derives the provider of the C++ layer, records the name of every call in `calls` in the order of the calls and answers each call through the function of `answers` of the same name, which the test sets and which receives the arguments of the call. A call that the test sets no answer for returns what a provider without the function answers, or the empty value of its type for a function that every provider gives, and releases the callbacks that it received, so a test hands a fake to a registry or a plugin and checks what reached it."""

    FOLDER = "haylen/test"
    NAMESPACE = "test"

    def __init__(self, description: ContractDescription) -> None:
        self.description = description
        self.layer = CppLayerWriter(description)

    @staticmethod
    def name(context: str, holder: str) -> str:
        """The class of the fake of a service or an interface, with the context in front, since two contexts may hold an entry of one name, such as `FakeCoreTypes` and `FakeAssetsTypes`."""
        return f"Fake{ContractNames.context(context)}{holder}"

    def files(self, document: dict[str, Any]) -> dict[str, str]:
        """The fakes of a context by their paths relative to the public headers of the test kit."""
        context = document["context"]
        return {f"{FakeWriter.FOLDER}/{FakeWriter.name(context, holder['name'])}.hpp": self.fake(document, category, holder) for category, holder in self.description.holders(document)}

    def fake(self, document: dict[str, Any], category: str, holder: dict[str, Any]) -> str:
        context = document["context"]
        name = holder["name"]
        fake = FakeWriter.name(context, name)
        provider = f"haylen::{context}::{ContractNames.provider(name)}"
        functions = holder.get("functions", [])
        callbacks = any(ContractType.parse(parameter["type"]).kind == "callback" for function in functions for parameter in function["parameters"])
        uses = {"<functional>", "<string_view>", "<vector>", f'"haylen/{ContractNames.folder(context)}/{ContractNames.provider(name)}.hpp"'}
        if callbacks:
            uses.add('"haylen/core/ContractCallback.hpp"')
        qualified = ContractNames.qualified(context, None, name)
        lines = [
            "#pragma once",
            "",
            *self.layer.includes(uses),
            "",
            f"namespace haylen::{FakeWriter.NAMESPACE} {{",
            "",
            f"// A fake of the {category} `{qualified}`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.",
            f"class {fake} final : public {provider} {{",
            "  public:",
            "    struct Answers {",
            *(f"        {self.answer(context, name, function)};" for function in functions),
            "    };",
            "",
            *([f"    {fake}() : {ContractNames.provider(name)}(this) {{}}", ""] if "capabilities" in holder else []),
            "    Answers answers;",
            "    std::vector<std::string_view> calls;",
        ]
        for function in functions:
            lines += ["", *self.override(context, name, function)]
        kept = [function for function in functions if FakeWriter.returns_variant(function)]
        if kept:
            lines += ["", "  private:", *(f"    haylen::core::Variant {function['name']}Result;" for function in kept)]
        lines += ["};", "", f"}} // namespace haylen::{FakeWriter.NAMESPACE}"]
        return "\n".join(lines) + "\n"

    @staticmethod
    def returns_variant(function: dict[str, Any]) -> bool:
        return "returns" in function and ContractType.parse(function["returns"]["type"]).kind in ContractType.VARIANTS

    def answer(self, context: str, owner: str, function: dict[str, Any]) -> str:
        """The member of `answers` of a function, whose function takes the parameters of the function and returns what it returns, a variant by value."""
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        result_type = self.layer.cpp_type(context, owner, returned, FakeWriter.NAMESPACE)
        _, parameters, _ = self.layer.provider_signature(context, owner, function, FakeWriter.NAMESPACE)
        return f"std::function<{result_type}({parameters})> {function['name']}"

    def override(self, context: str, owner: str, function: dict[str, Any]) -> list[str]:
        result_type, parameters, qualifier = self.layer.provider_signature(context, owner, function, FakeWriter.NAMESPACE)
        name = function["name"]
        arguments = ", ".join(parameter["name"] for parameter in function["parameters"])
        call = f"answers.{name}({arguments})"
        nodiscard = CppLayerWriter.nodiscard(function)
        lines = [f"    {nodiscard}{result_type} {name}({parameters}){qualifier} override {{", f'        calls.emplace_back("{name}");']
        if FakeWriter.returns_variant(function):
            return [*lines, f"        {name}Result = answers.{name} ? {call} : haylen::core::Variant();", f"        return {name}Result;", "    }"]
        returning = "return " if "returns" in function else ""
        if "optional" in function:
            base = f"haylen::{context}::{ContractNames.provider(owner)}::{name}({arguments})"
            leaving = [] if returning else ["            return;"]
            return [*lines, f"        if (answers.{name}) {{", f"            {returning}{call};", *leaving, "        }", f"        {returning}{base};", "    }"]
        callbacks = [parameter["name"] for parameter in function["parameters"] if ContractType.parse(parameter["type"]).kind == "callback"]
        lines += [f"        if (answers.{name}) {{", f"            {returning}{call};"]
        if callbacks and not returning:
            lines.append("            return;")
        lines.append("        }")
        lines += [f"        haylen::core::ContractCallback({callback}).release();" for callback in callbacks]
        if returning:
            lines.append("        return {};")
        return [*lines, "    }"]
