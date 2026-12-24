import errno
import os
import threading

from haylen.core.errors.build_error import BuildError
from haylen.development.development_reach import DevelopmentReach
from haylen.development.run_builds import RunBuilds
from haylen.development.running_app import RunningApp
from haylen.model.verification_report import VerificationReport
from haylen.pipeline.product_inputs import ProductInputs
from tests.development.development_fixture import DevelopmentFixture


class RunBuildsTest:
    class Pipeline:
        """The pipeline of a run whose builds fail while the native file of the plugin holds the word "broken", and which cannot read that file while it holds the word "locked", as an editor or a scanner of files holds one on Windows."""

        def __init__(self, fixture: DevelopmentFixture) -> None:
            self.fixture = fixture
            self.context = fixture.context
            self.product = fixture.product()
            self.requests = []

        def resolve(self, request, build_sdk):
            self.requests.append(request)
            return self.product.prepared.product

        def require(self, resolved, operation):
            return None

        def prepare(self, resolved):
            return resolved

        def build(self, prepared):
            source = self.fixture.folder / "plugins" / "kit" / "native" / "Kit.cpp"
            text = source.read_text(encoding="utf-8")
            if "locked" in text:
                raise PermissionError(errno.EACCES, os.strerror(errno.EACCES), str(source))
            if "broken" in text:
                raise BuildError("The plugin does not compile.")
            return self.product

        def verify(self, product):
            return VerificationReport(checks=())

    @staticmethod
    def pipeline(tmp_path, monkeypatch) -> RunBuildsTest.Pipeline:
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        fixture.add_environment({"KIT_KEY": "abc"})
        fixture.write("plugins/kit/native/Kit.cpp", "int kit();\n", later=False)
        return RunBuildsTest.Pipeline(fixture)

    def test_the_app_goes_on_while_a_build_fails_and_stops_once_the_next_save_builds(self, tmp_path, monkeypatch):
        pipeline = RunBuildsTest.pipeline(tmp_path, monkeypatch)
        fixture = pipeline.fixture
        assert sorted(ProductInputs.native(pipeline.product.prepared.product)) == ["plugin:kit/native/Kit.cpp", "plugin:kit/plugin.json"]
        builds = RunBuilds(pipeline, pipeline.product.prepared.product.request)
        builds.build(builds.request)

        stop = threading.Event()
        stopped = threading.Event()
        builds.follow(stop.set, stopped)
        fixture.write("plugins/kit/source/init.lua", "return {edited = true}\n")
        assert not stop.wait(1.5)
        assert len(pipeline.requests) == 1

        for number, (text, problem) in enumerate((("locked\n", "Permission denied"), ("broken\n", "The plugin does not compile.")), start=1):
            source = fixture.write("plugins/kit/native/Kit.cpp", text)
            DevelopmentFixture.wait(lambda number=number: fixture.output.getvalue().count("the next save of a native file builds it again") == number)
            assert problem in fixture.output.getvalue()
        assert not stop.is_set()
        assert builds.take() is None

        source.write_text("int kit();\n", encoding="utf-8")
        assert stop.wait(5)
        assert builds.take() == (pipeline.product, VerificationReport(checks=()))
        assert [request.spare for request in pipeline.requests] == [False, True, True, True]
        stopped.set()

    def test_a_native_file_saved_while_the_app_builds_builds_again_once_the_app_runs(self, tmp_path, monkeypatch):
        pipeline = RunBuildsTest.pipeline(tmp_path, monkeypatch)
        fixture = pipeline.fixture
        builds = RunBuilds(pipeline, pipeline.product.prepared.product.request)
        product, _ = builds.build(builds.request)
        DevelopmentFixture.later(fixture.folder / "plugins" / "kit" / "native" / "Kit.cpp")

        launch = fixture.launch(True, follow_native=builds.follow)
        with RunningApp(fixture.context, product, launch, DevelopmentReach.LOOPBACK, fixture.folder) as run:
            assert run.quitting.wait(5)
        assert builds.take() is not None
