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
#                                 (set RENKU_SOURCE to the RenkuOS tree;
#                                 default: ../Source beside this project)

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
GREEN = "#34C759"
	# the running indicator, as in the dock
OUTLINE = rgb("#0E151F")


# A three-quarter view, as in the other RenkuOS icons: the dock's length
# runs across, its depth recedes up and to the right, so front faces keep
# their true shape.
DEPTH_X = 0.6
DEPTH_Y = 0.45
GROUND = 60.0
	# where the front bottom edge of the shelf sits

SHELF_LEFT, SHELF_RIGHT = 1.0, 50.0
SHELF_DEPTH = 14.0
SHELF_HEIGHT = 7.0

SMALL = 0.6
	# below this scale (16 and 32 pixels) outlines get thicker and the
	# finer details go


def P(x, depth, z):
	"""A point on the dock in screen coordinates."""
	return (x + depth * DEPTH_X, GROUND - z - depth * DEPTH_Y)


def outline(icon, path):
	icon.stroke(Solid(OUTLINE), 1, path, min_scale=SMALL)
	icon.stroke(Solid(OUTLINE), 2, path, max_scale=SMALL)


def shelf(icon):
	l, r, d, h = SHELF_LEFT, SHELF_RIGHT, SHELF_DEPTH, SHELF_HEIGHT

	# cast shadow, falling to the right on the ground
	icon.fill(Gradient.linear(P(r, 0, 0), (64, 64), [
			(0, rgb("#000000", 130)), (1, rgb("#000000", 0))]),
		polygon(P(l + 3, 0, 0), P(r, 0, 0), P(r, d, 0), (64, 55), (64, 63),
			(8, 63)), min_scale=SMALL)

	front = polygon(P(l, 0, 0), P(r, 0, 0), P(r, 0, h), P(l, 0, h))
	side = polygon(P(r, 0, 0), P(r, d, 0), P(r, d, h), P(r, 0, h))
	top = polygon(P(l, 0, h), P(r, 0, h), P(r, d, h), P(l, d, h))

	icon.fill(Gradient.linear(P(0, 0, 0), P(0, 0, h), [
			(0, rgb("#101A26")), (0.6, rgb(NAVY)), (1, rgb("#3D587C"))]),
		front)
	icon.fill(Gradient.linear(P(r, 0, h), P(r, d, 0), [
			(0, rgb("#22324A")), (1, rgb("#0B121B"))]), side)
	icon.fill(Gradient.linear(P(l, d, h), P(r, 0, h), [
			(0, rgb("#FFFFFF")), (0.55, rgb(PAPER)), (1, rgb("#BAC2CE"))]),
		top)
	outline(icon, front)
	outline(icon, side)
	outline(icon, top)
	# light catching the front edge of the top
	icon.stroke(Solid(rgb("#FFFFFF", 170)), 1,
		polygon(P(l + 1.5, 0, h - 1), P(r - 1, 0, h - 1)), round_joins=False,
		min_scale=SMALL)


def indicator(icon, x):
	"""The running indicator on the shelf's front, under an icon: green,
	as in the dock."""
	center = P(x, 0, SHELF_HEIGHT / 2)
	icon.fill(Solid(rgb("#146E2D")), ellipse(center, 2.3), min_scale=SMALL)
	icon.fill(Gradient.radial((center[0] - 0.5, center[1] - 0.6), 2.2, [
			(0, rgb("#8EF0A6")), (0.5, rgb(GREEN)), (1, rgb("#249A43"))]),
		ellipse(center, 1.7), min_scale=SMALL)


def contact_shadow(icon, x, depth, rx):
	center = P(x + 1, depth, SHELF_HEIGHT)
	icon.fill(Gradient.radial(center, rx, [(0, rgb("#000000", 100)),
			(1, rgb("#000000", 0))], squash=0.35),
		ellipse(center, rx, rx * 0.35), min_scale=SMALL)


def sphere(icon, center, radius, light, mid, dark):
	x, y = center
	icon.fill(Gradient.radial((x - radius * 0.35, y - radius * 0.4),
			radius * 1.5, [(0, rgb(light)), (0.45, rgb(mid)),
			(1, rgb(dark))]),
		ellipse(center, radius))
	outline(icon, ellipse(center, radius))
	# glossy highlight
	icon.fill(Gradient.linear((x, y - radius * 0.9), (x, y - radius * 0.1), [
			(0, rgb("#FFFFFF", 210)), (1, rgb("#FFFFFF", 0))]),
		ellipse((x - radius * 0.15, y - radius * 0.5), radius * 0.6,
			radius * 0.38), min_scale=SMALL)


def dots_on_shelf():
	"""Rising dots: the logo's dots as spheres on the shelf"""
	icon = Icon()
	shelf(icon)
	depth = SHELF_DEPTH / 2
	# rising like the logo, and crowding like magnified icons
	dots = [(3, 6.5, "#6A82A8", NAVY, "#0B121B"),
		(18.5, 10.5, "#6A82A8", NAVY, "#0B121B"),
		(40, 15.5, "#FFC59E", ORANGE, "#9E3300")]
	for x, r, *_ in dots:
		contact_shadow(icon, x, depth, r * 0.95)
	for x, r, light, mid, dark in dots:
		sphere(icon, P(x, depth, SHELF_HEIGHT + r), r, light, mid, dark)
	indicator(icon, 40)
	return icon


def tile(icon, left, size, light, dark, mark):
	depth = SHELF_DEPTH * 0.4
	thickness = 3.0
	x0, y1 = P(left, depth, SHELF_HEIGHT)
	x1, y0 = x0 + size, y1 - size
	radius = size * 0.24
	dx, dy = thickness * DEPTH_X, -thickness * DEPTH_Y

	# the tile's thickness, seen to the upper right; too fine to show at
	# small sizes
	back = rounded_rect(x0 + dx, y0 + dy, x1 + dx, y1 + dy, radius)
	icon.fill(Solid(rgb(dark)), back, min_scale=SMALL)
	icon.stroke(Solid(OUTLINE), 1, back, min_scale=SMALL)

	body = rounded_rect(x0, y0, x1, y1, radius)
	icon.fill(Gradient.linear((x0, y0), (x1, y1), [
			(0, rgb(light)), (1, rgb(dark))]), body)
	outline(icon, body)
	# a glossy top half
	icon.fill(Gradient.linear((x0, y0), (x0, y0 + size * 0.5), [
			(0, rgb("#FFFFFF", 160)), (1, rgb("#FFFFFF", 0))]),
		rounded_rect(x0 + 1.5, y0 + 1.5, x1 - 1.5, y0 + size * 0.5,
			radius * 0.8), min_scale=SMALL)
	# a mark in the middle: one of the logo's dots, at small sizes only on
	# the big tiles, where it still reads as a dot
	icon.fill(Solid(rgb(mark)),
		ellipse((x0 + size / 2, y0 + size / 2), size * 0.2),
		min_scale=SMALL if size < 20 else None)


def tiles_on_shelf():
	"""App tiles: three application tiles growing as if magnified"""
	icon = Icon()
	shelf(icon)
	tiles = [(0.5, 12, "#55709A", NAVY, PAPER),
		(13.5, 18, "#55709A", NAVY, PAPER),
		(32.5, 24, "#FF9F63", "#C94300", PAPER)]
	for left, size, *_ in tiles:
		contact_shadow(icon, left + size / 2, SHELF_DEPTH * 0.4, size * 0.55)
	for left, size, light, dark, mark in tiles:
		tile(icon, left, size, light, dark, mark)
	indicator(icon, 32.5 + 12)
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
	source = os.environ.get("RENKU_SOURCE",
		os.path.join(HERE, "..", "..", "..", "Source"))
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
