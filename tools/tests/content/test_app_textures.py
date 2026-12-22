import json
import sys

import pytest

from haylen.content.app_textures import AppTextures
from haylen.content.content_tool import ContentTool
from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.model.package_layout import PackageLayout
from haylen.model.product_folders import ProductFolders
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(sys.platform == "win32", reason="The content tool of the test is a script with a shebang.")
class AppTexturesTest:
    """The OpenEXR images of an app and of its plugins convert into the KTX2 textures of the import cache of the app through the content tool, again only when an image, its texture or the tool changed."""

    # A content tool of the tests that writes the bytes of the image as its texture, and refuses an image that holds "bad" as the real tool refuses a damaged one.
    TOOL = (
        "import sys\n"
        "image = sys.argv[sys.argv.index('--input') + 1]\n"
        "data = open(image, 'rb').read()\n"
        "if data == b'bad':\n"
        "    sys.stderr.write(f'Error: The OpenEXR image \"{image}\" is damaged, or it is not an OpenEXR file.\\n')\n"
        "    sys.exit(1)\n"
        "open(sys.argv[sys.argv.index('--output') + 1], 'wb').write(b'ktx2:' + data)\n"
    )

    @staticmethod
    def textures(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch) -> AppTextures:
        monkeypatch.setattr(Repository, "APPS", fixture.folder / "apps")
        executable = fixture.folder / "haylen-content"
        executable.write_text(f"#!{sys.executable}\n{AppTexturesTest.TOOL}", encoding="utf-8")
        executable.chmod(0o755)
        return AppTextures(fixture.context, ContentTool(fixture.context, executable))

    def test_images_convert_into_the_import_cache_until_their_textures_are_current(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        textures = AppTexturesTest.textures(fixture, monkeypatch)
        app = fixture.app({})
        plugin = fixture.plugin(app, "kit", {})
        (app / "content" / "skies").mkdir()
        (app / "content" / "skies" / "studio.exr").write_bytes(b"studio")
        (plugin / "content").mkdir()
        (plugin / "content" / "glow.exr").write_bytes(b"glow")
        package = PackageLayout.of(app, {"kit": plugin}, True)
        cache = ProductFolders.imported(app)

        assert textures.update(package) == [app / "content" / "skies" / "studio.exr", plugin / "content" / "glow.exr"]
        assert (cache / "content" / "skies" / "studio.ktx2").read_bytes() == b"ktx2:studio"
        assert (cache / "plugins" / "kit" / "content" / "glow.ktx2").read_bytes() == b"ktx2:glow"
        assert not (app / "content" / "skies" / "studio.ktx2").exists()
        assert sorted(json.loads((ProductFolders.app_folder(app) / AppTextures.RECORD).read_text(encoding="utf-8"))) == ["@kit/glow.exr", "skies/studio.exr"]
        assert textures.update(package) == []

        # A changed image and a texture that something replaced convert again, and the package carries the textures alone.
        (app / "content" / "skies" / "studio.exr").write_bytes(b"night")
        (cache / "plugins" / "kit" / "content" / "glow.ktx2").write_bytes(b"other")
        assert textures.update(package) == [app / "content" / "skies" / "studio.exr", plugin / "content" / "glow.exr"]
        assert (cache / "content" / "skies" / "studio.ktx2").read_bytes() == b"ktx2:night"
        assert [name for name in package.files() if name.startswith(("content/skies", "plugins/kit/content"))] == ["content/skies/studio.ktx2", "plugins/kit/content/glow.ktx2"]

        # The texture of an image that went away leaves the import cache.
        (plugin / "content" / "glow.exr").unlink()
        assert textures.update(package) == []
        assert not (cache / "plugins" / "kit" / "content" / "glow.ktx2").exists()

    def test_an_image_that_the_tool_refuses_fails_the_build_with_its_sentence(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        textures = AppTexturesTest.textures(fixture, monkeypatch)
        app = fixture.app({})
        (app / "content" / "sky.exr").write_bytes(b"bad")

        with pytest.raises(BuildError) as raised:
            textures.update(PackageLayout.of(app, {}, True))
        assert raised.value.message == f'The OpenEXR image "{(app / "content" / "sky.exr").resolve()}" is damaged, or it is not an OpenEXR file.'
        assert not (ProductFolders.imported(app) / "content" / "sky.ktx2").exists()
