"""Convert the GeoNames cities5000.zip download to the map's bundled asset."""

import argparse
import struct
import zipfile
from pathlib import Path


def build(archive: Path, output: Path) -> None:
    cities = []
    with zipfile.ZipFile(archive) as source, source.open("cities5000.txt") as table:
        for line in table:
            row = line.decode("utf-8").rstrip("\r\n").split("\t")
            feature = row[7]
            if row[8] == "RU" or feature in {"PPLX", "PPLQ", "PPLH", "PPLW"}:
                continue
            name = row[1].encode("utf-8")
            if len(name) > 255:
                continue
            latitude, longitude = (round(float(row[column]) * 100) for column in (4, 5))
            prominence = max(int(row[14]), 700_000 if feature == "PPLC" else 0)
            cities.append((prominence, latitude, longitude, name))
    cities.sort(reverse=True)
    with output.open("wb") as target:
        for prominence, latitude, longitude, name in cities:
            target.write(struct.pack("<IhhB", prominence, latitude, longitude, len(name)))
            target.write(name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.archive, args.output)
