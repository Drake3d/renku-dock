#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
#
# Draws the Dock icons in the RenkuOS style, both on a frosted dock shelf in
# the RenkuOS colors, their rising sizes reading as the dock's magnification:
#   Rising dots: the RenkuOS logo's three dots (navy, navy, orange)
#   App tiles:   three application tiles, the largest orange
# The user picks one in the Dock preferences. This writes the .hvif files
# next to this script and the icon resources in ../Dock.rdef and
# ../DockPreferences.rdef (rising dots is the default icon).
#
#   make_icons.py                 write the icons and update the rdefs
#   make_icons.py --preview DIR   also render PNGs with hvif2png into DIR
#                                 (set RENKU_SOURCE to the RenkuOS tree)

import glob
import os
import re
import subprocess
import sys

from hvif import Gradient, Icon, Solid, ellipse, polygon, rdef_hex, rgb, \
	rounded_rect

HERE = os.path.dirname(os.path.abspath(__file__))

# RenkuOS colors, from data/artwork/RenkuOS logo.svg
NAVY = "#1D2A3A"
ORANGE = "#FC5B01"
PAPER = "#EFE9DD"
OUTLINE = rgb("#0E151F")


def shelf(icon):
	# shadow on the ground, falling to the lower right
	icon.fill(Gradient.linear((34, 54), (36, 63), [
			(0, rgb("#000000", 120)), (1, rgb("#000000", 0))]),
		polygon((6, 55), (60, 53), (64, 60), (12, 64)))

	# the shelf seen a little from above: a frosted top and a navy front
	top = polygon((7, 43), (57, 43), (63, 49), (1, 49))
	front = rounded_rect(1, 48, 63, 58, 3)
	icon.fill(Gradient.linear((32, 58), (32, 48), [
			(0, rgb("#0B121B")), (0.5, rgb(NAVY)), (1, rgb("#40618C"))]),
		front)
	icon.fill(Gradient.linear((16, 42), (44, 52), [
			(0, rgb("#FFFFFF")), (0.6, rgb(PAPER)), (1, rgb("#BFC6D0"))]),
		top)
	icon.stroke(Solid(OUTLINE), 1, front)
	icon.stroke(Solid(OUTLINE), 1, top)
	# a highlight along the front edge of the top
	icon.stroke(Solid(rgb("#FFFFFF", 160)), 1,
		polygon((4, 49.5), (60, 49.5)), round_joins=False, min_scale=0.75)


def sphere(icon, center, radius, light, mid, dark):
	x, y = center
	icon.fill(Gradient.radial((x - radius * 0.35, y - radius * 0.4),
			radius * 1.5, [(0, rgb(light)), (0.45, rgb(mid)),
			(1, rgb(dark))]),
		ellipse(center, radius))
	icon.stroke(Solid(OUTLINE), 1, ellipse(center, radius))
	# glossy highlight, dropped at small sizes
	icon.fill(Gradient.linear((x, y - radius * 0.9), (x, y - radius * 0.1), [
			(0, rgb("#FFFFFF", 200)), (1, rgb("#FFFFFF", 0))]),
		ellipse((x - radius * 0.15, y - radius * 0.5), radius * 0.6,
			radius * 0.38), min_scale=0.5)


def contact_shadow(icon, center, rx):
	icon.fill(Gradient.radial(center, rx, [(0, rgb("#000000", 90)),
			(1, rgb("#000000", 0))], squash=0.3),
		ellipse(center, rx, rx * 0.3))


def dots_on_shelf():
	"""A: the logo's dots as spheres on the shelf"""
	icon = Icon()
	shelf(icon)
	# rising like the logo, and crowding like magnified icons
	dots = [((8, 39.5), 6.5, "#6A82A8", NAVY, "#0B121B"),
		((22.5, 36), 10, "#6A82A8", NAVY, "#0B121B"),
		((46, 31), 15, "#FFC59E", ORANGE, "#9E3300")]
	for (x, y), r, *_ in dots:
		contact_shadow(icon, (x + 1.5, 46.5), r * 0.95)
	for center, r, light, mid, dark in dots:
		sphere(icon, center, r, light, mid, dark)
	# the running indicator under the largest
	icon.fill(Solid(rgb(PAPER)), ellipse((46, 53), 1.8), min_scale=0.75)
	return icon


def tile(icon, left, bottom, size, light, dark, mark):
	top = bottom - size
	right = left + size
	radius = size * 0.24
	body = rounded_rect(left, top, right, bottom, radius)
	icon.fill(Gradient.linear((left, top), (right, bottom), [
			(0, rgb(light)), (1, rgb(dark))]), body)
	icon.stroke(Solid(OUTLINE), 1, body)
	# a glossy top half
	icon.fill(Gradient.linear((left, top), (left, top + size * 0.5), [
			(0, rgb("#FFFFFF", 150)), (1, rgb("#FFFFFF", 0))]),
		rounded_rect(left + 1.5, top + 1.5, right - 1.5, top + size * 0.5,
			radius * 0.8), min_scale=0.5)
	# a mark in the middle: one of the logo's dots
	cx, cy, r = left + size / 2, top + size / 2, size * 0.2
	icon.fill(Solid(rgb(mark)), ellipse((cx, cy), r))


def tiles_on_shelf():
	"""B: three app tiles growing as if magnified"""
	icon = Icon()
	shelf(icon)
	tiles = [(2, 46, 12, "#55709A", NAVY, PAPER),
		(15, 46, 19, "#55709A", NAVY, PAPER),
		(35, 46, 28, "#FF9F63", "#C94300", PAPER)]
	for left, bottom, size, *_ in tiles:
		contact_shadow(icon, (left + size / 2 + 1.5, 46.5), size * 0.55)
	for left, bottom, size, light, dark, mark in tiles:
		tile(icon, left, bottom, size, light, dark, mark)
	icon.fill(Solid(rgb(PAPER)), ellipse((49, 53), 1.8), min_scale=0.75)
	return icon


# name, resource ID (as in src/model/DockIcons.h), drawing
ICONS = [
	("RisingDots", 201, "Rising dots", dots_on_shelf),
	("AppTiles", 202, "App tiles", tiles_on_shelf),
]

BEGIN = "// BEGIN ICONS: drawn by icons/make_icons.py, don't edit by hand\n"
END = "// END ICONS\n"


def update_rdef(path, icons):
	text = open(path).read()
	block = BEGIN
	block += "\nresource vector_icon {\n%s};\n" % rdef_hex(icons[0][1])
	for (name, resource_id, label, _), (_, data) in zip(ICONS, icons):
		block += '\nresource(%d, "%s") #\'VICN\' array {\n%s};\n' % (
			resource_id, label, rdef_hex(data))
	block += END
	if BEGIN in text:
		start = text.index(BEGIN)
		end = text.index(END) + len(END)
		text = text[:start] + block + text[end:]
	else:
		text = text.rstrip("\n") + "\n\n" + block
	open(path, "w").write(text)


def preview(directory):
	source = os.environ.get("RENKU_SOURCE", "/Volumes/Source/Source")
	tools = glob.glob(os.path.join(source,
		"generated.*/objects/*/*/release/tools/hvif2png/hvif2png"))
	tools = [t for t in tools if "/haiku/" not in t]
	if not tools:
		sys.exit("make_icons: no hvif2png in %s (build it with "
			"jam -q '<build>hvif2png')" % source)
	os.makedirs(directory, exist_ok=True)
	for name, *_ in ICONS:
		for size in (16, 32, 64, 128):
			subprocess.run([tools[0], "-s", str(size), "-i",
				os.path.join(HERE, name + ".hvif"), "-o",
				os.path.join(directory, "%s-%d.png" % (name, size))],
				check=True, stdout=subprocess.DEVNULL)


def main():
	icons = []
	for name, _, _, draw in ICONS:
		data = draw().encode()
		with open(os.path.join(HERE, name + ".hvif"), "wb") as f:
			f.write(data)
		icons.append((name, data))
		print("%s: %d bytes" % (name, len(data)))
	for rdef in ("Dock.rdef", "DockPreferences.rdef"):
		update_rdef(os.path.join(HERE, "..", rdef), icons)
	if len(sys.argv) == 3 and sys.argv[1] == "--preview":
		preview(sys.argv[2])


if __name__ == "__main__":
	main()
