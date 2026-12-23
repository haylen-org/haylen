import html
import os
import urllib.parse
from pathlib import Path

from haylen.engine.gltf_samples import GltfSamples


class GltfPage:
    """The local page of the proof of glTF, which shows the images that Haylen drew of every sample model beside the official one, for a person who judges what no tolerance does. It names every image by its path on this machine, so it holds no copy of the samples."""

    CAPTURES = "captures"
    DOCUMENT = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>glTF 2.0 in Haylen</title>
<style>
body {{ background: #16181c; color: #e8eaed; font: 15px/1.5 system-ui, sans-serif; margin: 24px; }}
section {{ border-top: 1px solid #33373e; padding: 12px 0; }}
h2 {{ font-size: 18px; margin: 0 0 8px; }}
div {{ display: flex; flex-wrap: wrap; gap: 12px; }}
figure {{ margin: 0; }}
img {{ background: #24272d; height: 256px; min-width: 128px; object-fit: contain; }}
figcaption {{ color: #a6acb5; font-size: 13px; }}
</style>
</head>
<body>
<h1>glTF 2.0 in Haylen</h1>
{problems}
{models}
</body>
</html>
"""

    def __init__(self, samples: GltfSamples, output: Path) -> None:
        self.samples = samples
        self.output = output
        self.file = output / "index.html"

    def write(self, problems: list[str]) -> Path:
        listed = "\n".join(f"<li>{html.escape(problem)}</li>" for problem in problems)
        summary = f"<h2>Problems</h2>\n<ul>\n{listed}\n</ul>" if problems else "<p>Every check passed.</p>"
        models = "\n".join(self.section(model) for model in self.samples.models())
        self.file.write_text(GltfPage.DOCUMENT.format(problems=summary, models=models), encoding="utf-8")
        return self.file

    def apis(self) -> list[str]:
        """The graphics APIs that drew the models, by the names of their images."""
        return sorted({image.stem for image in (self.output / GltfPage.CAPTURES).rglob("*.png")})

    def section(self, model: GltfSamples.Model) -> str:
        figures = [self.figure(model.screenshot, "Official image")]
        for file in model.files:
            folder = (self.output / GltfPage.CAPTURES / file).parent
            figures += [self.figure(image, f"{folder.name}, {image.stem}") for image in sorted(folder.glob("*.png"))]
        return f"<section>\n<h2>{html.escape(model.label)}</h2>\n<div>\n{'\n'.join(figures)}\n</div>\n</section>"

    def figure(self, image: Path, caption: str) -> str:
        address = urllib.parse.quote(Path(os.path.relpath(image, self.output)).as_posix())
        return f'<figure><img src="{address}" alt="{html.escape(caption)}" loading="lazy"><figcaption>{html.escape(caption)}</figcaption></figure>'
