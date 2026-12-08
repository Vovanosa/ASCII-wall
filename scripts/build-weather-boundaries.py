"""Pack Natural Earth GeoJSON lines for the World Weather map."""

import argparse
import json
import struct
from pathlib import Path


def simplify(points, tolerance=0.018):
    """Keep endpoints and vertices outside the tolerance of each line segment."""
    kept = {0, len(points) - 1}
    pending = [(0, len(points) - 1)]
    while pending:
        start, end = pending.pop()
        ax, ay = points[start]
        bx, by = points[end]
        dx, dy = bx - ax, by - ay
        length = dx * dx + dy * dy
        furthest, limit = start, tolerance * tolerance
        for i in range(start + 1, end):
            x, y = points[i][0] - ax, points[i][1] - ay
            fraction = min(1, max(0, (x * dx + y * dy) / length)) if length else 0
            distance = (x - fraction * dx) ** 2 + (y - fraction * dy) ** 2
            if distance > limit:
                furthest, limit = i, distance
        if furthest != start:
            kept.add(furthest)
            pending.extend(((start, furthest), (furthest, end)))
    return [points[i] for i in sorted(kept)]


def segments(line):
    start = 0
    for i in range(1, len(line)):
        if abs(line[i][0] - line[i - 1][0]) > 180:
            yield line[start:i]
            start = i
    yield line[start:]


def build(source, target):
    data = json.loads(source.read_text(encoding="utf-8"))
    with target.open("wb") as output:
        for feature in data["features"]:
            geometry = feature["geometry"]
            if geometry is None:
                continue
            lines = geometry["coordinates"]
            if geometry["type"] == "LineString":
                lines = [lines]
            elif geometry["type"] != "MultiLineString":
                raise ValueError(f"Unexpected geometry: {geometry['type']}")
            for line in lines:
                for segment in segments(line):
                    if len(segment) < 2:
                        continue
                    points = []
                    for x, y in simplify(segment):
                        point = round(x * 100), round(y * 100)
                        if not points or points[-1] != point:
                            points.append(point)
                    for start in range(0, len(points) - 1, 255):
                        chunk = points[start:start + 256]
                        x, y = zip(*chunk)
                        output.write(struct.pack("<Hhhhh", len(chunk), min(x), min(y), max(x), max(y)))
                        output.write(struct.pack("<" + "hh" * len(chunk), *(v for point in chunk for v in point)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("target", type=Path)
    args = parser.parse_args()
    build(args.source, args.target)
