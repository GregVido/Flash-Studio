"""Build the editable 60-frame MovieClip used in the documentation, without ActionScript."""

import math
import re
import struct
from pathlib import Path

import build as swf


LAB = Path(__file__).resolve().parent
palette = {name: int(rgb, 16) for name, rgb in re.findall(
    r"const (\w+):uint = 0x([0-9A-Fa-f]+)", (LAB / "Lab.as").read_text(encoding="utf-8"))}
plates = [tuple(row.split(", ")) for row in re.findall(
    r"robotPlate\(robotBody, ([^;]+)\);", (LAB / "Mascot.as").read_text(encoding="utf-8"))]


def rounded_shape(index, w, h, color, radius, alpha=255):
    w, h, r = w * 20, h * 20, min(radius * 10, w * 10, h * 10)
    if not r:
        return swf.authored_shape(index, w // 20, h // 20, color.to_bytes(3, "big"))
    points = [(r, 0), (w - r, 0), (w, r), (w, h - r), (w - r, h),
              (r, h), (0, h - r), (0, r), (r, 0)]
    controls = {2: (w, 0), 4: (w, h), 6: (0, h), 8: (0, 0)}
    move = max(1, r.bit_length() + 1)
    records = [(1, 4), (0, 4), (3, 6), (move, 5), (r, move), (0, move), (1, 1)]
    for i, current in enumerate(points[1:], 1):
        x, y = points[i - 1]
        if i in controls:
            cx, cy = controls[i]
            deltas = [cx - x, cy - y, current[0] - cx, current[1] - cy]
            count = max(2, max(abs(delta).bit_length() + 1 for delta in deltas))
            records.extend([(1, 1), (0, 1), (count - 2, 4), *((delta, count) for delta in deltas)])
        else:
            dx, dy = current[0] - x, current[1] - y
            delta = dx or dy
            if delta:
                count = max(2, abs(delta).bit_length() + 1)
                records.extend([(1, 1), (1, 1), (count - 2, 4), (0, 1), (int(bool(dy)), 1), (delta, count)])
    records.append((0, 6))
    return swf.tag(32, struct.pack("<H", index) + swf.rect(w, h) + bytes([1, 0, *color.to_bytes(3,"big"), alpha, 0]) +
                   swf.bits(*records))


def main():
    swf.WIDTH, swf.HEIGHT, swf.FPS = 640, 400, 24
    records = swf.tag(69, struct.pack("<I", 0x08)) + swf.tag(9, bytes.fromhex("141315"))
    records += rounded_shape(40, 310, 310, 0x34251e, 310)
    records += rounded_shape(41, 276, 276, 0x211614, 276)
    records += rounded_shape(42, 16, 16, 0xFFAC53, 16)
    records += rounded_shape(43, 62 * 2, 10 * 2, 0x100E0E, 20, 190)
    records += rounded_shape(44, 7 * 2, 9 * 2, palette["AQUA"], 12)
    props = []
    for i, (x, y, w, h, color, radius) in enumerate(plates, 1):
        rgb = palette[color] if color in palette else int(color, 16)
        records += rounded_shape(i, int(w) * 2, int(h) * 2, rgb, int(radius) * 2)
        props.append((i, int(x) * 2, int(y) * 2))
    props.extend([(44, -26, -38), (44, 12, -38)])
    robot = swf.place(43, 1, 87, 228)
    for frame in range(60):
        offset = round(8 * math.sin(frame * math.tau / 60))
        for depth, (character, x, y) in enumerate(props, 2):
            if not frame:
                robot += swf.place(character, depth, x + 150, y + 130 + offset)
            else:
                matrix = swf.translation((x + 150) * 20, (y + 130 + offset) * 20)
                robot += swf.tag(26, struct.pack("<BH", 5, depth) + matrix)
        robot += swf.tag(1)
    records += swf.tag(39, struct.pack("<HH", 49, 60) + robot + swf.tag(0))
    records += swf.tag(76, struct.pack("<HH", 1, 49) + b"docs.StudioRobot\0")
    for depth, (character, x, y) in enumerate(
        [(40, 165, 45), (41, 182, 62), (42, 198, 108), (42, 441, 280), (49, 170, 61)], 1):
        records += swf.place(character, depth, x, y)
    records += swf.tag(1)
    Path(__file__).with_name("Studio-Robot.swf").write_bytes(swf.wrap_swf(records))


if __name__ == "__main__":
    main()
