from haylen.contract.fake_writer import FakeWriter
from tests.contract.test_contract_generator import ContractGeneratorTest


class FakeWriterTest:
    """Every service and interface of a description has a fake of the test kit, which derives its provider, records each call and answers with what the test sets, or with an empty value and the release of the callbacks that it received."""

    @staticmethod
    def files(tmp_path) -> dict[str, str]:
        document = ContractGeneratorTest.document()
        watch = {"name": "watch", "documentation": "Watches.", "thread": "frame", "errors": [], "parameters": [{"name": "moved", "type": "callback<Point>", "documentation": "The callback."}]}
        document["services"][0]["functions"].append(watch)
        description = ContractGeneratorTest.description(tmp_path, [document])
        return FakeWriter(description).files(description.contexts[0][1])

    def test_each_service_and_interface_has_a_fake_that_derives_its_provider(self, tmp_path):
        files = FakeWriterTest.files(tmp_path)

        assert sorted(files) == ["haylen/test/FakeTestPainter.hpp", "haylen/test/FakeTestShapes.hpp"]
        assert "class FakeTestShapes final : public haylen::test::ShapesProvider {" in files["haylen/test/FakeTestShapes.hpp"]
        assert "class FakeTestPainter final : public haylen::test::PainterProvider {" in files["haylen/test/FakeTestPainter.hpp"]

    def test_a_fake_records_each_call_and_answers_with_what_the_test_sets_or_an_empty_value(self, tmp_path):
        fake = FakeWriterTest.files(tmp_path)["haylen/test/FakeTestShapes.hpp"]

        assert "        std::function<ShapesClient::Point(std::string_view label)> find;" in fake
        assert "    [[nodiscard]] ShapesClient::Point find(std::string_view label) override {" in fake
        assert '        calls.emplace_back("find");' in fake
        assert "            return answers.find(label);" in fake
        assert "        return {};" in fake

    def test_a_fake_keeps_the_variant_it_returns_and_releases_the_callbacks_without_an_answer(self, tmp_path):
        fake = FakeWriterTest.files(tmp_path)["haylen/test/FakeTestShapes.hpp"]

        assert "        getValueResult = answers.getValue ? answers.getValue() : haylen::core::Variant();" in fake
        assert "    haylen::core::Variant getValueResult;" in fake
        assert "        haylen::core::ContractCallback(moved).release();" in fake
        assert '#include "haylen/core/ContractCallback.hpp"' in fake
