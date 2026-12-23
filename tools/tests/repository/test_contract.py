from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_generator import ContractGenerator
from haylen.contract.contract_names import ContractNames
from haylen.core.repository import Repository
from tests.repository import test_docs
from tests.support.tracked_files import TrackedFiles


class ContractTest:
    """Every service and interface of the plugin contract says how Lua reaches it, through the binding that its description names or through the reason that keeps it out of Lua."""

    @staticmethod
    def generator() -> ContractGenerator:
        return ContractGenerator.repository(Repository.ROOT, "clang-format")

    @staticmethod
    def description() -> ContractDescription:
        return ContractTest.generator().load()

    def test_every_service_and_interface_says_how_lua_reaches_it(self):
        # The key "lua" names a module that the Lua layer installs, or the sentence that says why no module binds the entry.
        modules = set()
        for name in TrackedFiles.names("engine/lua"):
            if name.endswith(".cpp"):
                modules.update(test_docs.DocsTest.PRELOAD.findall((Repository.ROOT / name).read_text(encoding="utf-8")))
        wrong = []
        description = ContractTest.description()
        for _, document in description.contexts:
            for category, holder in description.holders(document):
                named = f'the {category} "{ContractNames.qualified(document["context"], None, holder["name"])}"'
                reach = holder.get("lua")
                if reach is None:
                    wrong.append(f'{named} has no key "lua"')
                elif "module" in reach and reach["module"] not in modules:
                    wrong.append(f'{named} names the Lua module "{reach["module"]}", which the Lua layer does not install')
        assert wrong == [], f'Every service and interface of the contract names the Lua module that reaches it or the reason that none does, in its key "lua": {sorted(wrong)}.'
