from importlib import resources

from haylen.core.schema_validator import SchemaValidator


class SchemaValidatorTest:
    def test_a_schema_of_the_tooling_is_read_once_so_a_file_that_is_rewritten_meanwhile_never_reaches_a_validation(self, tmp_path, monkeypatch):
        validator = SchemaValidator.of("plugin.schema.json")
        # An editor that writes the schema in place leaves it empty for a moment.
        (tmp_path / "plugin.schema.json").write_text("", encoding="utf-8")
        monkeypatch.setattr(resources, "files", lambda package: tmp_path)

        assert SchemaValidator.of("plugin.schema.json") is validator

    def test_a_problem_names_the_items_of_a_list_in_words_and_counts_them_from_one(self):
        assert SchemaValidator.subject(["content", "delivery", 2, "mode"]) == 'The key "mode" of item 3 of "content.delivery"'
        assert SchemaValidator.subject(["plugins", 0]) == 'Item 1 of "plugins"'
        assert SchemaValidator.subject(["window", "title"]) == 'The key "window.title"'
        assert SchemaValidator.subject([]) == "The file"

        schema = {"type": "object", "properties": {"delivery": {"type": "array", "items": {"type": "object", "required": ["mode"]}}}}
        assert SchemaValidator(schema).problems({"delivery": [{"mode": "required"}, {}]}) == ['Item 2 of "delivery" needs "mode".']

    def test_a_key_that_breaks_the_rule_of_the_names_of_its_object_is_named_as_a_key(self):
        problems = SchemaValidator.of("haylen.schema.json").problems({"plugins": {"Camera Scanner": {}}})
        assert problems == ['The key "plugins" has the key "Camera Scanner", which does not have the form of its names.']

    def test_a_list_of_the_wrong_length_says_how_many_items_it_holds_and_takes(self):
        schema = {"type": "object", "properties": {"gravity": {"type": "array", "minItems": 3, "maxItems": 3}, "tags": {"type": "array", "minItems": 1}}}

        assert SchemaValidator(schema).problems({"gravity": [0, -9.81]}) == ['The key "gravity" holds 2 items, and it takes at least 3.']
        assert SchemaValidator(schema).problems({"gravity": [0, 1, 2, 3]}) == ['The key "gravity" holds 4 items, and it takes at most 3.']
        assert SchemaValidator(schema).problems({"tags": []}) == ['The key "tags" must not be empty.']
