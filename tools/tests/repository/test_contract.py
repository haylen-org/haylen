from haylen.contract.c_header_writer import CHeaderWriter
from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_generator import ContractGenerator
from haylen.contract.contract_names import ContractNames
from haylen.contract.reference_writer import ReferenceWriter
from haylen.core.repository import Repository


class ContractTest:
    """The plugin contract of the repository is what its description generates: the version records the digest of the description and of the description of the tests, every context has its C header and every service and interface its client and provider, no generated file of either was edited by hand and the reference page lists the description. The command "haylen engine contract --check" of the format job compares every byte with the generator, and these tests need no "clang-format"."""

    @staticmethod
    def generator() -> ContractGenerator:
        return ContractGenerator.repository(Repository.ROOT, "clang-format")

    @staticmethod
    def description() -> ContractDescription:
        return ContractTest.generator().load()

    @staticmethod
    def generator_of_tests() -> ContractGenerator:
        return ContractGenerator.tests(Repository.ROOT, "clang-format")

    def test_the_version_records_the_digest_of_the_description(self):
        for generator in (ContractTest.generator(), ContractTest.generator_of_tests()):
            description = generator.load()
            assert description.digest() == description.recorded, generator.shown(generator.paths.description)

    def test_every_context_has_its_c_header_and_every_service_and_interface_its_client_and_provider(self):
        generator = ContractTest.generator()
        generated = set(generator.generated_files())
        expected = {generator.paths.include / CHeaderWriter.VERSION}
        for _, document in ContractTest.description().contexts:
            context = document["context"]
            include = generator.paths.layers[document.get("layer", ContractGenerator.CORE)]
            expected.add(include / CHeaderWriter.FOLDER / ContractNames.c_header(context))
            for entry in document.get("services", []) + document.get("interfaces", []):
                expected.add(include / "haylen" / context / f"{ContractNames.client(entry['name'])}.hpp")
                expected.add(include / "haylen" / context / f"{ContractNames.provider(entry['name'])}.hpp")
        assert expected <= generated

    def test_no_generated_file_was_edited_by_hand(self):
        generated = ContractTest.generator().generated_files() + ContractTest.generator_of_tests().generated_files()
        edited = [path.relative_to(Repository.ROOT).as_posix() for path in generated if ContractGenerator.edited_by_hand(path)]
        assert edited == []

    def test_the_reference_page_lists_the_description(self):
        generator = ContractTest.generator()
        reference = generator.paths.reference
        assert reference is not None
        page = reference.read_text(encoding="utf-8")
        assert page == ReferenceWriter(ContractTest.description()).page()
