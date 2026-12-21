"""Writes the effect files and the catalog of the particle library of the test project from the definitions of its effects.

The file `effect-library.json` next to this tool defines the library: its categories with their titles, and in each one its effects with their name, style, kind, the view they suit when a layer does not say it, and their layers. Each layer names one builder of this tool with its arguments, such as a soft halo, a flare, a ring, sparkles, rising icons, puffs or debris, and the values `$standing` and `$resting` measure an offset on a piece. The builders take the pieces of the atlases `content/particles-2d/library/textures/effects.json`, `sequences.json` and `pixel.json`, which the tool `pack-particle-textures.py` packs. An effect of one layer becomes a file of one emitter and the others composite files of inline emitters, one folder for each category, and `catalog.json` lists them with their name, style, kind and the view they suit. Run it from the repository with `uv run samples/tests/tools/particles-2d/write-effect-library.py` after packing the atlases.
"""

import json
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import ClassVar

from haylen_art.png_image import Image


class EffectLibrary:
    """The effects of the particle library, which an instance builds from their definitions and the pieces of the atlases and writes as effect files with their catalog."""

    LIBRARY = Path(__file__).resolve().parents[2] / "content" / "particles-2d" / "library"
    TEXTURES = LIBRARY / "textures"
    DEFINITIONS = Path(__file__).with_name("effect-library.json")
    ATLAS_NAMES = ("effects", "sequences", "pixel")
    TAU = 6.2832
    QUARTER = 1.5708
    # Rings, circles and swirls on the ground lie on a plane tilted by this angle.
    GROUND = 1.15
    # Side view: the emitter sits on the floor of a platform game, where pieces land, bounce and roll, and motion runs along the floor.
    FLOOR: ClassVar[dict[str, object]] = {"type": "floor", "y": 0, "bounce": 0.35, "friction": 0.35}
    LEFT = 3.1416
    DUST: ClassVar[dict[str, object]] = {"blend": "alpha", "frameMode": "random", "rotation": [0, TAU]}
    # Pixel art snaps to art pixels of this many units.
    ART_PIXEL = 4
    # The builder that each key of a layer of the definitions names, where `sidePuffs` adds the two layers `left` and `right`.
    BUILDERS: ClassVar[dict[str, str]] = {
        "emitter": "emitter",
        "halo": "halo",
        "flare": "flare",
        "ring": "ring",
        "burst": "burst",
        "rising": "rising",
        "ground": "ground",
        "sidePuffs": "side_puffs",
        "chunks": "chunks",
        "collect": "collect",
        "pixel": "pixel",
    }
    # The values of the definitions that a builder measures on a piece of the atlases, each a list of the arguments of its method.
    MEASURES: ClassVar[dict[str, str]] = {"$standing": "standing", "$resting": "resting"}
    EFFECT_KEYS = frozenset({"id", "name", "style", "kind", "view", "layers"})
    KINDS = frozenset({"once", "endless", "loop"})
    VIEWS = frozenset({"top", "side", "any"})

    @dataclass
    class Effect:
        """An effect of the library: its category, its identifier, its name, its style, whether it plays once or loops, the view it suits and its layers."""

        category: str
        id: str
        name: str
        style: str
        kind: str
        view: str
        layers: list[tuple[str, dict]] = field(default_factory=list)

    def __init__(self, atlases: dict[str, dict], images: dict[str, Image]) -> None:
        self.atlases = atlases
        self.images = images
        self.effects: list[EffectLibrary.Effect] = []

    @staticmethod
    def load() -> EffectLibrary:
        """Reads the atlases that the tool "pack-particle-textures.py" packs, with their images."""
        atlases = {name: json.loads((EffectLibrary.TEXTURES / f"{name}.json").read_text(encoding="utf-8"))["frames"] for name in EffectLibrary.ATLAS_NAMES}
        images = {name: Image.read(str(EffectLibrary.TEXTURES / f"{name}.png")) for name in atlases}
        return EffectLibrary(atlases, images)

    @staticmethod
    def definitions() -> list[dict]:
        """Reads the categories of `effect-library.json` and stops with a sentence on the first entry that does not follow its form."""
        categories = json.loads(EffectLibrary.DEFINITIONS.read_text(encoding="utf-8"))["categories"]
        seen: set[str] = set()
        for category in categories:
            if set(category) != {"id", "title", "effects"}:
                sys.exit(f'The category "{category.get("id")}" of `effect-library.json` needs exactly the keys "id", "title" and "effects".')
            for entry in category["effects"]:
                file = f"{category['id']}/{entry.get('id')}"
                where = f'The effect "{file}" of `effect-library.json`'
                if file in seen:
                    sys.exit(f"{where} is defined twice.")
                seen.add(file)
                if not {"id", "name", "style", "kind", "layers"} <= set(entry) <= EffectLibrary.EFFECT_KEYS:
                    sys.exit(f'{where} needs the keys "id", "name", "style", "kind" and "layers", and may have "view".')
                if entry["kind"] not in EffectLibrary.KINDS or entry.get("view", "any") not in EffectLibrary.VIEWS:
                    sys.exit(f'{where} needs the kind "once", "endless" or "loop", and a view of "top", "side" or "any".')
                for layer in entry["layers"]:
                    EffectLibrary.check_layer(where, layer)
        return categories

    @staticmethod
    def check_layer(where: str, layer: dict) -> None:
        """Stops with a sentence when a layer does not name exactly one builder, or names a layer that `sidePuffs` names itself."""
        builders = [key for key in layer if key in EffectLibrary.BUILDERS]
        others = set(layer) - set(builders) - {"name"}
        named = "name" in layer
        if len(builders) != 1 or others or named == (builders[0] == "sidePuffs"):
            sys.exit(f'{where} has a layer that does not name one builder of {", ".join(EffectLibrary.BUILDERS)} with its own "name", which only "sidePuffs" leaves out.')

    def value(self, value: object) -> object:
        """Returns a value of the definitions with every measure of a piece, such as `{"$standing": ["light-beam", 300, 340]}`, measured."""
        if isinstance(value, dict):
            if len(value) == 1 and next(iter(value)) in EffectLibrary.MEASURES:
                measure, arguments = next(iter(value.items()))
                return getattr(self, EffectLibrary.MEASURES[measure])(*arguments)
            return {key: self.value(item) for key, item in value.items()}
        if isinstance(value, list):
            return [self.value(item) for item in value]
        return value

    def layers(self, entries: list[dict]) -> list[tuple[str, dict]]:
        """Builds the layers of an effect from their definitions."""
        built: list[tuple[str, dict]] = []
        for entry in entries:
            key = next(key for key in entry if key in EffectLibrary.BUILDERS)
            result = getattr(self, EffectLibrary.BUILDERS[key])(**self.value(entry[key]))
            if key == "sidePuffs":
                built.extend(result)
            else:
                built.append((entry["name"], result))
        return built

    def define(self, categories: list[dict]) -> None:
        """Adds every effect of the definitions, category by category, in the order of the catalog."""
        for category in categories:
            for entry in category["effects"]:
                self.effect(category["id"], entry["id"], entry["name"], entry["style"], entry["kind"], *self.layers(entry["layers"]), view=entry.get("view"))

    def atlas_of(self, piece: str) -> str:
        """Returns the atlas that holds a piece or the frames of a sheet."""
        for name, atlas in self.atlases.items():
            if piece in atlas or f"{piece}-1" in atlas:
                return name
        sys.exit(f'No atlas has a piece "{piece}".')

    def frames(self, piece: str) -> list[list[int]]:
        """Returns the frame of a piece, or the frames `<piece>-1` to `<piece>-<count>` of a sheet."""
        atlas = self.atlases[self.atlas_of(piece)]
        names = [piece] if piece in atlas else [f"{piece}-{index}" for index in range(1, 9) if f"{piece}-{index}" in atlas]
        return [[atlas[name]["frame"][key] for key in ("x", "y", "w", "h")] for name in names]

    def standing(self, piece: str, start: float, end: float) -> list[float]:
        """The offset that stands a piece on the point of the effect: its brightest row, such as the foot of a beam, lands there halfway through its growth from the start to the end height, so a column rises from the middle of the ring on the ground under it."""
        frame = self.atlases["effects"][piece]["frame"]
        rows = [sum(self.images["effects"].alpha(frame["x"] + column, frame["y"] + row) for column in range(frame["w"])) for row in range(frame["h"])]
        foot = (rows.index(max(rows)) + 0.5) / frame["h"] - 0.5
        return [0, round(-foot * (start + end) / 2, 1)]

    def resting(self, piece: str, size: float) -> list[float]:
        """The offset that rests a piece of the given height on the point of the effect: the lowest row that any of its frames lights, such as the base of a splash or the foot of a bolt, lands there."""
        image = self.images[self.atlas_of(piece)]
        lowest = 0.0
        for x, y, width, height in self.frames(piece):
            lit = [row for row in range(height) if sum(image.alpha(x + column, y + row) > 64 for column in range(width)) > width // 64]
            lowest = max(lowest, (max(lit) + 0.5) / height - 0.5)
        return [0, round(-lowest * size, 1)]

    @staticmethod
    def color(rgb: str, alpha: float = 1.0) -> str:
        return f"#{round(alpha * 255):02X}{rgb.lstrip('#').upper()}"

    @staticmethod
    def fade(rgb: str, peak: float = 1.0, rise: float = 0.15, hold: float | None = None) -> dict:
        """Colors that rise to the peak alpha early in the life, optionally hold it, and fade out by the end."""
        if hold is None:
            return {"colors": [EffectLibrary.color(rgb, 0), EffectLibrary.color(rgb, peak), EffectLibrary.color(rgb, 0)], "colorTimes": [0, rise, 1]}
        return {"colors": [EffectLibrary.color(rgb, 0), EffectLibrary.color(rgb, peak), EffectLibrary.color(rgb, peak), EffectLibrary.color(rgb, 0)], "colorTimes": [0, rise, hold, 1]}

    def emitter(self, piece: str, **options) -> dict:
        layer = {"texture": f"../textures/{self.atlas_of(piece)}.png", "filter": "linear", "frames": self.frames(piece), "blend": "additive"}
        layer.update(options)
        return layer

    @staticmethod
    def once(count: int | list[int], duration: float = 0.05, delay: float = 0.0, **extra) -> dict:
        timing = {"rate": 0, "bursts": [{"time": 0, "count": count, **extra}], "cycle": "once", "duration": duration}
        if delay:
            timing["delay"] = delay
        return timing

    @staticmethod
    def steady(rate: float, prewarm: float = 0.0) -> dict:
        timing = {"rate": rate}
        if prewarm:
            timing["prewarm"] = prewarm
        return timing

    @staticmethod
    def still(size: float, end: float | None = None, curve: object = "quadOut") -> dict:
        """A particle that stays where it is born and grows from its size to its end size."""
        return {"speed": 0, "startSize": size, "endSize": size if end is None else end, "sizeCurve": curve}

    @staticmethod
    def pop(size: float, settle: float = 0.25, speed: object = 0) -> dict:
        """A particle that pops to its full size early and shrinks to a share of it."""
        return {"speed": speed, "startSize": 0, "endSize": size, "sizeCurve": {"points": [0, 1.15, 1, settle]}}

    def effect(self, category: str, id: str, name: str, style: str, kind: str, *layers: tuple[str, dict], view: str | None = None) -> None:
        """Adds an effect, whose view is `top` when something of it lies on the ground, `side` for the floor of a side view and `any` otherwise."""
        if view is None:
            view = "top" if any("tilt" in layer for _, layer in layers) else "any"
        self.effects.append(EffectLibrary.Effect(category, id, name, style, kind, view, list(layers)))

    def halo(self, rgb: str, size: float, life: float, alpha: float = 0.4, timing: dict | None = None, **extra) -> dict:
        """A large soft glow behind an effect, which gives the light of the effect to everything around it."""
        glow = {"colors": [EffectLibrary.color(rgb, 0), EffectLibrary.color(rgb, alpha), EffectLibrary.color(rgb, alpha * 0.35), EffectLibrary.color(rgb, 0)], "colorTimes": [0, 0.12, 0.45, 1]}
        return self.emitter("soft-dot", **(timing or EffectLibrary.once(1)), maxParticles=4, lifetime=life, **EffectLibrary.still(size * 0.7, size), **glow, **extra)

    def flare(self, piece: str, rgb: str, size: float, life: float, timing: dict | None = None, rotation: object = 0, spin: object = 0, settle: float = 0.25, alpha: float = 1.0, **extra) -> dict:
        return self.emitter(
            piece, **(timing or EffectLibrary.once(1)), maxParticles=8, lifetime=life, **EffectLibrary.pop(size, settle), rotation=rotation, spin=spin, **EffectLibrary.fade(rgb, alpha, 0.1), **extra
        )

    def ring(self, rgb: str, start: float, end: float, life: float, piece: str = "ring-thin", timing: dict | None = None, alpha: float = 1.0, tilt: float = 0.0, **extra) -> dict:
        layer = self.emitter(piece, **(timing or EffectLibrary.once(1)), maxParticles=8, lifetime=life, **EffectLibrary.still(start, end, "quadOut"), **EffectLibrary.fade(rgb, alpha, 0.08), **extra)
        if tilt:
            layer["tilt"] = tilt
        return layer

    def burst(self, piece: str, rgb: str, count: int, speed: list[float], life: list[float], size: list[float], timing: dict | None = None, alpha: float = 1.0, **extra) -> dict:
        """Pieces thrown out in every direction that slow down, shrink and fade."""
        options = {
            "maxParticles": count * 2,
            "lifetime": life,
            "speed": speed,
            "spread": EffectLibrary.TAU,
            "damping": 3.5,
            "startSize": size,
            "endSize": 0,
            "sizeCurve": "quadIn",
            "rotation": [0, EffectLibrary.TAU],
            **EffectLibrary.fade(rgb, alpha, 0.05),
        }
        options.update(extra)
        return self.emitter(piece, **(timing or EffectLibrary.once(count)), **options)

    def rising(self, piece: str, rgb: str, rate: float, width: float, speed: list[float], life: list[float], size: list[float], alpha: float = 1.0, **extra) -> dict:
        """Pieces that rise from a strip and fade, such as sparkles and status icons."""
        options = {
            "maxParticles": 64,
            "lifetime": life,
            "speed": speed,
            "direction": -EffectLibrary.QUARTER,
            "spread": 0.3,
            "shape": "ellipse",
            "shapeSize": [width, width * 0.3],
            "startSize": size,
            "endSizeScale": 0.6,
            "sizeCurve": {"points": [0, 1.2, 1]},
            **EffectLibrary.fade(rgb, alpha, 0.15, 0.6),
        }
        options.update(extra)
        return self.emitter(piece, **EffectLibrary.steady(rate, max(life) if isinstance(life, list) else life), **options)

    def ground(self, piece: str, rgb: str, size: float, life: float, rate: float, spin: float, alpha: float = 1.0, **extra) -> dict:
        """A circle that lies on the ground and keeps turning, crossfading with the next one so it never blinks."""
        options = {"maxParticles": 6, "lifetime": life, **EffectLibrary.still(size), "spin": spin, "tilt": EffectLibrary.GROUND, "localSpace": True, **EffectLibrary.fade(rgb, alpha, 0.25, 0.75)}
        options.update(extra)
        return self.emitter(piece, **EffectLibrary.steady(rate, life), **options)

    def side_puffs(self, count: int, speed: list[float], size: list[float], grow: float, life: list[float], rgb: str = "FFFFFF", alpha: float = 0.9) -> list[tuple[str, dict]]:
        """Dust puffs that roll away along the floor to both sides."""
        return [
            (
                name,
                self.emitter(
                    "dust",
                    **EffectLibrary.once(count),
                    maxParticles=count * 2,
                    lifetime=life,
                    speed=speed,
                    direction=direction,
                    spread=0.35,
                    damping=4.5,
                    gravity=[0, -40],
                    startSize=size,
                    endSize=[size[0] * grow, size[1] * grow],
                    sizeCurve="quadOut",
                    **EffectLibrary.DUST,
                    **EffectLibrary.fade(rgb, alpha, 0.05, 0.4),
                ),
            )
            for name, direction in (("left", EffectLibrary.LEFT - 0.15), ("right", 0.15))
        ]

    def chunks(self, piece: str, count: int, speed: list[float], size: list[float], rgb: str = "FFFFFF", spread: float = 2.2, blend: str = "alpha", **extra) -> dict:
        """Pieces that fly up, fall back, bounce on the floor and settle, such as the bricks of a broken block."""
        options = {
            "maxParticles": count * 2,
            "lifetime": [1.1, 1.6],
            "speed": speed,
            "direction": -EffectLibrary.QUARTER,
            "spread": spread,
            "gravity": [0, 1500],
            "startSize": size,
            "endSizeScale": 1,
            "rotation": [0, EffectLibrary.TAU],
            "spin": [-9, 9],
            "spinCurve": "quadOut",
            "frameMode": "random",
            "collision": EffectLibrary.FLOOR,
            "blend": blend,
            **EffectLibrary.fade(rgb, 1, 0.02, 0.85),
        }
        options.update(extra)
        return self.emitter(piece, **EffectLibrary.once(count), **options)

    def collect(self, piece: str, rgb: str, size: float, blend: str = "alpha", **extra) -> dict:
        """A collected item that pops, rises and fades away."""
        options = {
            "maxParticles": 2,
            "lifetime": 0.6,
            "speed": 260,
            "direction": -EffectLibrary.QUARTER,
            "spread": 0,
            "damping": 4,
            "startSize": size * 0.6,
            "endSize": size,
            "sizeCurve": {"points": [0, 1.25, 1]},
            "blend": blend,
            **EffectLibrary.fade("FFFFFF", 1, 0.02, 0.6),
        }
        options.update(extra)
        return self.emitter(piece, **EffectLibrary.once(1), **options)

    def pixel(self, piece: str, art: int, **options) -> dict:
        """A layer of a pixel art piece of the given size in art pixels, which keeps its palette by stepping between its colors."""
        layer = {
            "texture": "../textures/pixel.png",
            "filter": "nearest",
            "frames": self.frames(piece),
            "blend": "alpha",
            "startSize": art * EffectLibrary.ART_PIXEL,
            "endSize": art * EffectLibrary.ART_PIXEL,
            "rotationStep": EffectLibrary.QUARTER,
            "colorBlend": "steps",
            "pixelSnap": EffectLibrary.ART_PIXEL,
        }
        layer.update(options)
        return layer

    @staticmethod
    def largest(value: object) -> float:
        """The largest number of a value that is a number or a list of numbers."""
        if isinstance(value, (int, float)):
            return float(value)
        if isinstance(value, list) and value and all(isinstance(item, (int, float)) for item in value):
            return float(max(value))
        return 0.0

    @staticmethod
    def brightness(value: str) -> float:
        red, green, blue = (int(value[index : index + 2], 16) for index in (3, 5, 7))
        return 0.2126 * red + 0.7152 * green + 0.0722 * blue

    @staticmethod
    def light_glowing(layers: list[tuple[str, dict]]) -> list[tuple[str, dict]]:
        """Gives an effect that glows, one with layers that add their light, emission on those layers and a light in the brightest color of the largest of them, which fades with its particles, so it lights what stands around it at night."""
        glowing = [layer for _, layer in layers if layer.get("blend", "additive") == "additive" and "colors" in layer]
        if not glowing:
            return layers
        lit = [(name, dict(layer)) for name, layer in layers]
        for _, layer in lit:
            if layer.get("blend", "additive") == "additive" and "colors" in layer:
                layer.setdefault("emission", 1)
        if any("light" in layer or "particleLights" in layer for _, layer in lit):
            return lit
        candidates = [layer for _, layer in lit if layer.get("blend", "additive") == "additive" and "colors" in layer]
        main = max(candidates, key=lambda layer: max(EffectLibrary.largest(layer.get("startSize", 0)), EffectLibrary.largest(layer.get("endSize", 0))))
        size = max(EffectLibrary.largest(main.get("startSize", 0)), EffectLibrary.largest(main.get("endSize", 0)))
        brightest = max(main["colors"], key=lambda value: (int(value[1:3], 16) > 0, EffectLibrary.brightness(value)))
        main["light"] = {"radius": round(min(max(size * 2.5, 220.0), 520.0)), "color": "#FF" + brightest[3:9], "intensity": 1.4, "fade": "count"}
        return lit

    @staticmethod
    def write_effect(entry: EffectLibrary.Effect) -> None:
        folder = EffectLibrary.LIBRARY / entry.category
        folder.mkdir(exist_ok=True)
        # An offset belongs to an entry of a composite file, so a single layer with one stays in a composite.
        layers = EffectLibrary.light_glowing(entry.layers)
        single = len(layers) == 1 and "offset" not in layers[0][1]
        document = layers[0][1] if single else {"emitters": [{"name": name, **layer} for name, layer in layers]}
        (folder / f"{entry.id}.particles").write_text(json.dumps(document, indent=4) + "\n", encoding="utf-8")

    @staticmethod
    def main() -> None:
        categories = EffectLibrary.definitions()
        library = EffectLibrary.load()
        library.define(categories)
        titles = {category["id"]: category["title"] for category in categories}
        listed: dict[str, list[dict]] = {}
        for entry in library.effects:
            EffectLibrary.write_effect(entry)
            listed.setdefault(entry.category, []).append({"id": entry.id, "name": entry.name, "style": entry.style, "kind": entry.kind, "view": entry.view})
        catalog = {"categories": [{"id": key, "title": titles[key], "effects": value} for key, value in listed.items()]}
        (EffectLibrary.LIBRARY / "catalog.json").write_text(json.dumps(catalog, indent=1) + "\n", encoding="utf-8")


if __name__ == "__main__":
    EffectLibrary.main()
