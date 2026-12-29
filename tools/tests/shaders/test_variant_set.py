from haylen.shaders.variant_set import VariantSet


class VariantSetTest:
    @staticmethod
    def tags(source: str) -> list[str]:
        return [line for line in VariantSet(source).text().splitlines() if line.startswith("@variants")]

    def test_each_tag_gives_the_program_with_the_fewest_features_and_the_one_with_the_most(self):
        source = "@program glow glow_vs glow_fs\n@variants glow glass [plain|wide soft] [mask]\n@variants glow (direct|solid)\n"
        assert VariantSetTest.tags(source) == ["@variants glow (glass)", "@variants glow (glass) (mask) (soft) (wide)", "@variants glow (direct|solid)"]
        assert VariantSet(source).text().startswith("@program glow glow_vs glow_fs\n")

    def test_a_program_without_features_joins_the_first_choice_of_its_tag(self):
        assert VariantSetTest.tags("@variants glow [mask] [wide]\n") == ["@variants glow [mask]", "@variants glow (mask) (wide)"]

    def test_a_plain_lit_tag_also_gives_each_choice_alone_and_stereo_stays_out(self):
        source = "@variants glow (lit) [uv|maps] [shadows] [stereo]\n@variants glow (additive) (lit) [uv|maps]\n@variants glow (stereo) [uv]\n"
        lit = ["(lit)", "(lit) (maps) (shadows)", "(lit) (uv)", "(lit) (maps)", "(lit) (shadows)"]
        additive = ["(additive) (lit)", "(additive) (lit) (maps)"]
        assert VariantSetTest.tags(source) == [f"@variants glow {features}" for features in lit + additive]
