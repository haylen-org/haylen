import dataclasses
import threading

from haylen.development.development_reach import DevelopmentReach
from haylen.development.native_watch import NativeWatch
from haylen.development.running_app import RunningApp
from haylen.pipeline.product_inputs import ProductInputs
from tests.development.development_fixture import DevelopmentFixture


class NativeWatchTest:
    def test_a_change_of_a_native_part_restarts_the_run_and_a_change_of_the_lua_api_does_not(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        fixture.add_environment({"KIT_KEY": "abc"})
        plugin = fixture.folder / "plugins" / "kit"
        (plugin / "native").mkdir()
        (plugin / "native" / "Kit.cpp").write_text("int kit();\n", encoding="utf-8")
        product = fixture.product().prepared.product
        assert sorted(ProductInputs.native(product)) == ["plugin:kit/native/Kit.cpp", "plugin:kit/plugin.json"]

        restart = threading.Event()
        stopped = threading.Event()
        stops = []
        NativeWatch(product, restart, lambda: stops.append(True), stopped).start(NativeWatch.digest(product))
        (plugin / "source" / "init.lua").write_text("return {edited = true}\n", encoding="utf-8")
        DevelopmentFixture.later(plugin / "source" / "init.lua")
        assert not restart.wait(1.5)

        DevelopmentFixture.later(plugin / "native" / "Kit.cpp")
        assert restart.wait(5)
        assert stops == [True]
        stopped.set()

    def test_a_native_file_saved_while_the_app_builds_restarts_the_run(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        fixture.add_environment({"KIT_KEY": "abc"})
        source = fixture.folder / "plugins" / "kit" / "Kit.cpp"
        source.write_text("int kit();\n", encoding="utf-8")
        product = fixture.product()
        restart = threading.Event()
        launch = dataclasses.replace(fixture.launch(True), restart=restart, native_stamp=NativeWatch.digest(product.prepared.product))
        DevelopmentFixture.later(source)
        with RunningApp(fixture.context, product, launch, DevelopmentReach.LOOPBACK, fixture.folder):
            assert restart.wait(5)
