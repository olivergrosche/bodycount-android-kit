"""Copies default.xex out of an Xbox 360 disc image: extract_xex.py IMAGE TARGET"""
import struct
import sys

SECTOR = 2048
image = open(sys.argv[1], "rb")
for base in (0xFD90000, 0x2080000, 0x18300000, 0):  # start of the game partition
    image.seek(base + 0x10000)
    header = image.read(28)
    if header[:20] == b"MICROSOFT*XBOX*MEDIA":
        break
else:
    sys.exit("This is not an Xbox 360 disc image.")

sector, size = struct.unpack("<II", header[20:28])
image.seek(base + sector * SECTOR)
root = image.read(size)
todo, seen = [0], set()
while todo:  # the root folder is a binary tree
    offset = todo.pop()
    if offset in seen or offset + 14 > len(root):
        continue
    seen.add(offset)
    left, right, sector, size, _, length = struct.unpack("<HHIIBB", root[offset : offset + 14])
    if left == 0xFFFF:
        continue
    if root[offset + 14 : offset + 14 + length].lower() == b"default.xex":
        image.seek(base + sector * SECTOR)
        with open(sys.argv[2], "wb") as target:
            target.write(image.read(size))
        sys.exit()
    todo += [child * 4 for child in (left, right) if child]
sys.exit("default.xex was not found in the image.")
