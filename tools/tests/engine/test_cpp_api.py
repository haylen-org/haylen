import re
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.engine.cpp_api import CppApi
from haylen.toolchains.llvm import Llvm
from tests.support.tooling_fixture import ToolingFixture


class CppApiTest:
    """The public C++ headers give what an app can name and has to give, without what is private, generated or left out."""

    HEADER = """#pragma once
#include <string>
#include <nlohmann/json.hpp>
namespace haylen::weather {
class Weather {
  public:
    enum class Kind { Rain, Snow };
    struct Options { float amount = 1.0F; std::string place{}; int seed; };
    using Seconds = double;
    virtual ~Weather() = default;
    virtual void fall(Seconds length, bool hard = false) = 0;
    [[nodiscard]] static int count();
    [[nodiscard]] auto readPlace() const { return std::string("sea").begin(); }
    template <typename T> T as(const nlohmann::json& value) const;
  protected:
    void keep();
  private:
    void hide();
    int hidden = 0;
};
inline int Weather::count() { return 1; }
template <typename T> T Weather::as(const nlohmann::json&) const { return T(); }
}
"""

    @pytest.fixture
    def api(self, tmp_path: Path) -> CppApi:
        context = ToolingFixture(tmp_path).context
        try:
            Llvm.library(context)
        except MissingToolchainError as missing:
            pytest.skip(f"This machine has no library of Clang that reads headers. {missing.message}")
        for name, text in {
            "engine/include/haylen/weather/Weather.hpp": CppApiTest.HEADER,
            "engine/include/haylen/weather/WeatherClient.hpp": f"{CppApi.GENERATED} from `engine/contract/weather.json`.\n#pragma once\nnamespace haylen::weather {{ class WeatherClient; }}\n",
            "engine/include/haylen/3d/clouds/Cloud3D.hpp": "#pragma once\nnamespace haylen::clouds3d { class Cloud3D {}; }\n",
            "engine/lua/include/haylen/lua/Rain.hpp": "#pragma once\n#include <lua.hpp>\nnamespace haylen::lua { class Rain { public: static int fall(lua_State* L); }; }\n",
        }.items():
            path = tmp_path / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        return CppApi(context, tmp_path, re.compile(r"/3d/"))

    def test_the_headers_give_their_declarations_by_context(self, api: CppApi):
        facts = {context: [fact.text for fact in found] for context, found in api.facts().items()}
        weather = "haylen::weather::Weather"
        fall = f"{weather}::fall(Seconds, bool) -> void"
        assert facts == {
            "weather": [
                f"{weather} class",
                f"{weather}::Kind enum",
                f"{weather}::Kind::Rain value",
                f"{weather}::Kind::Snow value",
                f"{weather}::Options class",
                f"{weather}::Options::amount field float",
                f"{weather}::Options::amount field float default 1.0F",
                f"{weather}::Options::place field std::string",
                f"{weather}::Options::place field std::string default {{ }}",
                f"{weather}::Options::seed field int",
                f"{weather}::Seconds alias double",
                fall,
                f"{fall} required",
                f"{fall} default 2 false",
                f"{weather}::count() -> int static",
                f"{weather}::readPlace() -> auto const",
                f"{weather}::as(const nlohmann::json &) -> T const",
                f"{weather}::keep() -> void",
            ],
            "lua": ["haylen::lua::Rain class", "haylen::lua::Rain::fall(lua_State *) -> int static"],
        }

    def test_a_header_that_does_not_read_fails_with_its_line(self, api: CppApi):
        (api.root / "engine/include/haylen/weather/Weather.hpp").write_text("#pragma once\nnamespace haylen::weather { class Weather { Unknown name; }; }\n", encoding="utf-8")
        with pytest.raises(BuildError) as raised:
            api.facts()
        assert "Weather.hpp:2" in raised.value.details
