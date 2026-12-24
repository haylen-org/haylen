"""Writes the scan of a head that the test of volumes shows, as a KTX2 file of a 3D texture with one byte for each cell.

The head is made of rounded solids: soft tissue around a skull with its eye sockets, jaw and teeth, a brain with folds and the bones of the neck. Each kind of tissue has a value of its own, as the densities of a scan have, and every edge spreads over two cells, so the rays of a volume find smooth slopes. Run it with `uv run samples/tests/tools/graphics-3d/write-head-scan.py`, which writes `samples/tests/content/graphics-3d/head-scan.ktx2`.
"""

import struct
from compression import zstd
from pathlib import Path

import numpy as np


class HeadScan:
    """Fills a grid with the values of a head and packs it as a KTX2 file."""

    # The cells along each side, and the box that they fill in units of about half a head.
    CELLS = (80, 108, 100)
    LOW = (-0.72, -1.0, -0.9)
    HIGH = (0.72, 0.944, 0.9)

    # The values of the tissues, from 0 to 1.
    SOFT = 0.3
    BRAIN = 0.5
    BONE = 1.0

    # How far the edge of a tissue spreads, in cells.
    EDGE = 2.0

    FILE = Path(__file__).resolve().parents[2] / "content" / "graphics-3d" / "head-scan.ktx2"

    # The numbers of a KTX2 file: `VK_FORMAT_R8_UNORM`, the supercompression with Zstandard and the data format descriptor of one unsigned byte.
    IDENTIFIER = b"\xabKTX 20\xbb\r\n\x1a\n"
    R8 = 9
    ZSTANDARD = 2
    LEVEL = 19

    def __init__(self) -> None:
        axes = [np.linspace(low + (high - low) * 0.5 / count, high - (high - low) * 0.5 / count, count, dtype=np.float32) for low, high, count in zip(self.LOW, self.HIGH, self.CELLS, strict=True)]
        self.cell = (self.HIGH[0] - self.LOW[0]) / self.CELLS[0]
        self.z, self.y, self.x = np.meshgrid(axes[2], axes[1], axes[0], indexing="ij")

    def ball(self, center: tuple[float, float, float], radii: tuple[float, float, float]) -> np.ndarray:
        """About how far each cell lies outside a ball with three radii."""
        offsets = [(axis - middle) / radius for axis, middle, radius in zip((self.x, self.y, self.z), center, radii, strict=True)]
        slopes = [offset / radius for offset, radius in zip(offsets, radii, strict=True)]
        near = np.sqrt(sum(offset * offset for offset in offsets))
        return near * (near - 1) / np.maximum(np.sqrt(sum(slope * slope for slope in slopes)), 1e-6)

    def pair(self, center: tuple[float, float, float], radii: tuple[float, float, float]) -> np.ndarray:
        """The same ball on both sides of the head."""
        return np.minimum(self.ball(center, radii), self.ball((-center[0], center[1], center[2]), radii))

    def post(self, center: tuple[float, float], radius: float, low: float, high: float) -> np.ndarray:
        """How far each cell lies outside a round post that leans on no axis."""
        around = np.hypot(self.x - center[0], self.z - center[1]) - radius
        return np.maximum(around, np.maximum(low - self.y, self.y - high))

    @staticmethod
    def join(first: np.ndarray, second: np.ndarray, blend: float) -> np.ndarray:
        """Two solids with a soft crease of the width between them."""
        share = np.clip(0.5 + 0.5 * (second - first) / blend, 0, 1)
        return second * (1 - share) + first * share - blend * share * (1 - share)

    @classmethod
    def cut(cls, solid: np.ndarray, hole: np.ndarray, blend: float) -> np.ndarray:
        return -cls.join(-solid, hole, blend)

    def fill(self, solid: np.ndarray) -> np.ndarray:
        share = np.clip(0.5 - solid / (self.EDGE * self.cell), 0, 1)
        return share * share * (3 - 2 * share)

    def head(self) -> np.ndarray:
        skin = self.join(self.ball((0, 0.28, -0.1), (0.58, 0.6, 0.72)), self.ball((0, -0.2, 0.2), (0.43, 0.5, 0.46)), 0.2)
        skin = self.join(skin, self.post((0, -0.2), 0.3, -2, 0), 0.24)
        skin = self.join(skin, self.ball((0, -0.09, 0.67), (0.06, 0.07, 0.1)), 0.08)
        skin = self.join(skin, self.ball((0, 0.02, 0.62), (0.04, 0.15, 0.08)), 0.1)
        skin = self.join(skin, self.pair((0.6, 0.04, -0.08), (0.06, 0.17, 0.11)), 0.05)
        skin = self.cut(skin, self.pair((0.19, 0.08, 0.66), (0.12, 0.08, 0.12)), 0.1)
        skin = self.join(skin, self.pair((0.18, 0.08, 0.51), (0.09, 0.055, 0.07)), 0.02)
        return self.join(skin, self.join(self.ball((0, -0.34, 0.63), (0.13, 0.03, 0.045)), self.ball((0, -0.405, 0.62), (0.11, 0.035, 0.045)), 0.01), 0.05)

    def skull(self) -> np.ndarray:
        vault = np.abs(self.ball((0, 0.28, -0.1), (0.485, 0.505, 0.625))) - 0.04
        face = self.ball((0, -0.12, 0.24), (0.33, 0.34, 0.32))
        face = np.maximum(face, -self.ball((0, 0.28, -0.1), (0.45, 0.47, 0.59)))
        face = self.join(face, self.pair((0.27, -0.06, 0.24), (0.07, 0.045, 0.2)), 0.08)
        bone = self.join(vault, face, 0.06)
        bone = self.cut(bone, self.pair((0.17, 0.08, 0.56), (0.125, 0.11, 0.24)), 0.04)
        bone = self.cut(bone, self.ball((0, -0.1, 0.58), (0.06, 0.1, 0.16)), 0.03)
        jaw = self.ball((0, -0.42, 0.24), (0.32, 0.2, 0.32))
        jaw = np.maximum(jaw, -self.ball((0, -0.36, 0.12), (0.24, 0.24, 0.32)))
        jaw = self.join(jaw, self.pair((0.31, -0.24, 0.06), (0.045, 0.24, 0.08)), 0.06)
        bone = self.cut(self.join(bone, jaw, 0.02), np.abs(self.y + 0.36) - 0.01, 0.02)
        teeth = np.maximum(np.abs(self.y + 0.36) - 0.075, np.abs(np.hypot(self.x / 0.23, (self.z - 0.28) / 0.25) - 1) * 0.23 - 0.03)
        teeth = np.maximum(teeth, 0.3 - self.z)
        gaps = 0.02 - 0.075 * np.abs(np.sin(np.arctan2(self.x, self.z - 0.2) * 9))
        teeth = np.maximum(np.maximum(teeth, gaps), 0.012 - np.abs(self.y + 0.36))
        spine = self.post((0, -0.24), 0.11, -2, -0.3) + 0.035 * np.cos((self.y + 0.4) * 38)
        return np.minimum(np.minimum(bone, teeth), spine)

    def brain(self) -> np.ndarray:
        folds = np.sin(self.x * 24 + 2.2 * np.sin(self.y * 13) + np.sin(self.z * 9)) * np.sin(self.z * 21 + 2 * np.sin(self.x * 11) + 1.6 * np.sin(self.y * 12))
        solid = self.ball((0, 0.3, -0.1), (0.415, 0.43, 0.55)) + 0.022 * folds
        return self.cut(solid, 0.1 * np.abs(folds) - 0.016, 0.02)

    def values(self) -> np.ndarray:
        kept = self.fill(self.head()) * self.SOFT
        inside = self.fill(self.ball((0, 0.28, -0.1), (0.45, 0.47, 0.59)))
        kept = kept * (1 - inside) + inside * 0.12
        kept += (self.BRAIN - kept) * self.fill(self.brain())
        kept += (self.BONE - kept) * self.fill(self.skull())
        return np.round(kept * 255).astype(np.uint8)

    def pack(self, values: bytes) -> bytes:
        """One level of a 3D texture, whose descriptor names one channel of red from 0 to 1."""
        stored = zstd.compress(values, level=self.LEVEL)
        block = struct.pack("<IHHBBBBBBBBBBBBBBBB", 0, 2, 40, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
        block += struct.pack("<HBBBBBBII", 0, 7, 0, 0, 0, 0, 0, 0, 255)
        descriptor = struct.pack("<I", 4 + len(block)) + block
        start = 80 + 24
        offset = start + len(descriptor)
        header = self.IDENTIFIER + struct.pack("<9I", self.R8, 1, *self.CELLS, 0, 1, 1, self.ZSTANDARD)
        header += struct.pack("<4I2Q", start, len(descriptor), 0, 0, 0, 0)
        return header + struct.pack("<3Q", offset, len(stored), len(values)) + descriptor + stored

    @staticmethod
    def main() -> None:
        scan = HeadScan()
        HeadScan.FILE.parent.mkdir(parents=True, exist_ok=True)
        HeadScan.FILE.write_bytes(scan.pack(scan.values().tobytes()))
        print(f"Wrote `{HeadScan.FILE}`.")


if __name__ == "__main__":
    HeadScan.main()
