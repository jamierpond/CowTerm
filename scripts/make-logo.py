#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["fonttools==4.60.1"]
# ///
"""Writes CowTerm's logo files into Art/Logo from JetBrains Mono Bold and the
cowhide photo there: the icon (the mark on a white squircle of hide) as SVG
and as a 1024-pixel PNG, and the one-line wordmark for light and dark
backgrounds, plus a full-bleed square icon for the iPhone app, and the Mac
app's icons: Terminal/AppIcon.icon, the Icon Composer icon macOS 26 and later
show, and Terminal/Icon.svg and Terminal/Icon.png for everything else. The layout is ported
from Prototypes/logo-options.html. Needs ImageMagick, potrace and rsvg-convert on PATH; `just logo` supplies
potrace through nix.

    scripts/make-logo.py
"""
import json
import os
import re
import subprocess
import tempfile

from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont

repository = os.path.normpath(os.path.join(os.path.dirname(__file__), ".."))
font_path = os.path.join(repository, "Terminal/Resources/JetBrainsMono-Bold.ttf")
logo_folder = os.path.join(repository, "Art/Logo")
app_icon_folder = os.path.join(repository, "Terminal")
hide_photo_path = os.path.join(logo_folder, "cowhide-rug.jpg")

ink = "#151515"
white = "#ffffff"
hide_patch_colour = "#000000"
mark_characters = ["]", "=", "(", ":", ")"]
mark_shifts_in_ems = [0, -0.14, -0.06, -0.25, -0.25]
name = "CowTerm"
name_tracking_in_ems = -0.08
outline_width_per_font_size = 0.2

icon_box_size = 100
squircle_path = "M50 0C86 0 100 14 100 50S86 100 50 100 0 86 0 50 14 0 50 0Z"
icon_mark_font_size = 33
icon_png_pixels = 1024
# Terminal/Icon.png, for Linux, Windows and macOS before 26, keeps the old icon's 800-pixel squircle on a 1024 canvas.
mac_icon_canvas_pixels = 1024
mac_icon_squircle_pixels = 800
# macOS 26 and later draw an Icon Composer icon in the system's own shape; anything else goes on a grey plate.
icon_composer_canvas_pixels = 1024
icon_composer_layer_name = "CowTermIcon"
icon_composer_description = {
    "fill": {"solid": "srgb:1.00000,1.00000,1.00000,1.00000"},
    "groups": [{
        "layers": [{"image-name": f"{icon_composer_layer_name}.svg", "name": icon_composer_layer_name}],
        "shadow": {"kind": "none", "opacity": 0},
        "specular": False,
        "translucency": {"enabled": False, "value": 0},
    }],
    "supported-platforms": {"squares": ["macOS"]},
}

hide_mask_commands = ["-colorspace", "Gray", "-blur", "0x0.8", "-resize", "300%", "-blur", "0x2", "-threshold", "62%"]
hide_sample_crop = "360x360+668+380"
hide_sample_pixels = 360
# Patches and holes smaller than this many pixels of the sample are left out: they read as flecks of dirt at Dock size.
smallest_hide_patch_area_in_pixels = 400

wordmark_font_size = 100
wordmark_gap_in_ems = 0.5
cursor_reserved_width_in_ems = 0.75
cursor_width_in_ems = 0.55
cursor_height_in_ems = 1.0
cursor_top_above_baseline_in_ems = 0.82
wordmark_margin_in_ems = 0.1
decimal_places = 3


def format_number(value):
    text = f"{value:.{decimal_places}f}".rstrip("0").rstrip(".")
    return "0" if text == "-0" else text


class GlyphFont:
    def __init__(self, path):
        self.font = TTFont(path)
        self.glyph_set = self.font.getGlyphSet()
        self.character_map = self.font.getBestCmap()
        self.units_per_em = self.font["head"].unitsPerEm

    def get_glyph(self, character):
        return self.glyph_set[self.character_map[ord(character)]]

    # The same numbers the prototype took from canvas measureText, in ems.
    def measure_glyph(self, character):
        glyph = self.get_glyph(character)
        bounds_pen = BoundsPen(self.glyph_set)
        glyph.draw(bounds_pen)
        left, bottom, right, top = (value / self.units_per_em for value in bounds_pen.bounds)
        return {
            "advance": glyph.width / self.units_per_em,
            "ink_left": left,
            "ink_right": right,
            "ink_bottom": bottom,
            "ink_top": top,
            "ink_centre_below_baseline": -(bottom + top) / 2,
        }

    def draw_glyph_path(self, character, pen_x, baseline, size):
        scale = size / self.units_per_em
        path_pen = SVGPathPen(self.glyph_set, ntos=format_number)
        self.get_glyph(character).draw(TransformPen(path_pen, (scale, 0, 0, -scale, pen_x, baseline)))
        return f'<path d="{path_pen.getCommands()}"/>'


def calculate_mark_layout(glyph_font):
    shapes = {character: glyph_font.measure_glyph(character) for character in mark_characters}
    starts = []
    shift_so_far = 0
    for index, character in enumerate(mark_characters):
        shift_so_far += mark_shifts_in_ems[index]
        starts.append(index * shapes[character]["advance"] + shift_so_far)
    drops = [0.0] * len(mark_characters)
    open_shape, colon_shape, close_shape = shapes["("], shapes[":"], shapes[")"]
    snout_centre = (starts[2] + open_shape["ink_right"] + starts[4] + close_shape["ink_left"]) / 2
    starts[3] = snout_centre - (colon_shape["ink_left"] + colon_shape["ink_right"]) / 2
    drops[3] = open_shape["ink_centre_below_baseline"] - colon_shape["ink_centre_below_baseline"]
    return {"starts": starts, "drops": drops, "width": starts[4] + close_shape["advance"], "shapes": shapes}


def place_mark_glyphs(glyph_font, left, baseline, size):
    layout = calculate_mark_layout(glyph_font)
    return [(character, left + layout["starts"][index] * size, baseline + layout["drops"][index] * size)
            for index, character in enumerate(mark_characters)]


def place_name_glyphs(glyph_font, left, baseline, size):
    step = (glyph_font.measure_glyph("C")["advance"] + name_tracking_in_ems) * size
    return [(character, left + index * step, baseline) for index, character in enumerate(name)]


def calculate_name_width(glyph_font, size):
    return (glyph_font.measure_glyph("C")["advance"] + name_tracking_in_ems) * len(name) * size


def draw_glyphs(glyph_font, placed_glyphs, size):
    return "".join(glyph_font.draw_glyph_path(character, x, y, size) for character, x, y in placed_glyphs)


# Every character's outline is drawn before any is filled, so no outline covers a neighbouring character.
def draw_outlined_glyphs(glyph_font, placed_glyphs, size):
    paths = draw_glyphs(glyph_font, placed_glyphs, size)
    outline_width = format_number(size * outline_width_per_font_size)
    outline = (f'<g fill="{white}" stroke="{white}" stroke-width="{outline_width}" '
               f'stroke-linejoin="round">{paths}</g>')
    return outline + f'<g fill="{ink}">{paths}</g>'


def calculate_mark_ink_centre(layout):
    # The middle of the drawn shapes, not of the character cells: the bracket and the
    # closing parenthesis sit off-centre in their cells, which pushed the face left.
    first_character, last_character = mark_characters[0], mark_characters[-1]
    ink_left = layout["starts"][0] + layout["shapes"][first_character]["ink_left"]
    ink_right = layout["starts"][-1] + layout["shapes"][last_character]["ink_right"]
    return (ink_left + ink_right) / 2


def draw_outlined_mark_centred_on(glyph_font, centre_x, centre_y, size):
    layout = calculate_mark_layout(glyph_font)
    baseline = centre_y - layout["shapes"]["("]["ink_centre_below_baseline"] * size
    left = centre_x - calculate_mark_ink_centre(layout) * size
    return draw_outlined_glyphs(glyph_font, place_mark_glyphs(glyph_font, left, baseline, size), size)


def run(arguments):
    subprocess.run(arguments, check=True)


def trace_hide_sample(work_folder):
    bitmap_path = os.path.join(work_folder, "hide-sample.pbm")
    traced_path = os.path.join(work_folder, "hide-sample.svg")
    run(["magick", hide_photo_path, *hide_mask_commands, "-crop", hide_sample_crop, "+repage", bitmap_path])
    run(["potrace", "--svg", "--flat", "--turdsize", str(smallest_hide_patch_area_in_pixels),
         "--output", traced_path, bitmap_path])
    with open(traced_path) as traced_file:
        traced = traced_file.read()
    transform = re.search(r'<g transform="([^"]*)"', traced).group(1)
    path_data = re.search(r'<path d="([^"]*)"', traced, re.S).group(1)
    scale = format_number(icon_box_size / hide_sample_pixels)
    path_data = " ".join(path_data.split())
    return f'<g transform="scale({scale}) {transform}"><path d="{path_data}"/></g>'


def draw_icon_art(glyph_font, hide_paths):
    centre = icon_box_size / 2
    hide = f'<rect width="{icon_box_size}" height="{icon_box_size}" fill="{white}"/><g fill="{hide_patch_colour}">{hide_paths}</g>'
    return hide + draw_outlined_mark_centred_on(glyph_font, centre, centre, icon_mark_font_size)


def draw_squircle_icon(art):
    return (f'<defs><clipPath id="squircle"><path d="{squircle_path}"/></clipPath></defs>'
            f'<g clip-path="url(#squircle)">{art}</g>')


def draw_mac_app_icon(art):
    margin = (mac_icon_canvas_pixels - mac_icon_squircle_pixels) / 2
    scale = mac_icon_squircle_pixels / icon_box_size
    return f'<g transform="translate({format_number(margin)} {format_number(margin)}) scale({format_number(scale)})">{draw_squircle_icon(art)}</g>'


def write_icon_composer_icon(art):
    icon_folder = os.path.join(app_icon_folder, "AppIcon.icon")
    os.makedirs(os.path.join(icon_folder, "Assets"), exist_ok=True)
    scale = format_number(icon_composer_canvas_pixels / icon_box_size)
    canvas = icon_composer_canvas_pixels
    layer = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{canvas}" height="{canvas}" viewBox="0 0 {canvas} {canvas}">'
             f'<g transform="scale({scale})">{art}</g></svg>\n')
    write_text(os.path.join(icon_folder, "Assets", f"{icon_composer_layer_name}.svg"), layer)
    write_text(os.path.join(icon_folder, "icon.json"), json.dumps(icon_composer_description, indent=2) + "\n")


def wrap_svg(content, view_box, title):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{view_box}">'
            f'<title>{title}</title>{content}</svg>\n')


def calculate_ink_bounds(glyph_font, placed_glyphs, size):
    lefts, tops, rights, bottoms = [], [], [], []
    for character, x, y in placed_glyphs:
        shape = glyph_font.measure_glyph(character)
        lefts.append(x + shape["ink_left"] * size)
        rights.append(x + shape["ink_right"] * size)
        tops.append(y - shape["ink_top"] * size)
        bottoms.append(y - shape["ink_bottom"] * size)
    return min(lefts), min(tops), max(rights), max(bottoms)


def draw_line_wordmark(glyph_font, colour):
    size = wordmark_font_size
    baseline = 0
    mark_width = calculate_mark_layout(glyph_font)["width"] * size
    gap = wordmark_gap_in_ems * size
    total = mark_width + gap + calculate_name_width(glyph_font, size) + cursor_reserved_width_in_ems * size
    mark_glyphs = place_mark_glyphs(glyph_font, 0, baseline, size)
    name_glyphs = place_name_glyphs(glyph_font, mark_width + gap, baseline, size)
    cursor_left = total - cursor_width_in_ems * size
    cursor_top = baseline - cursor_top_above_baseline_in_ems * size
    cursor_width = cursor_width_in_ems * size
    cursor_height = cursor_height_in_ems * size
    cursor = (f'<rect x="{format_number(cursor_left)}" y="{format_number(cursor_top)}" '
              f'width="{format_number(cursor_width)}" height="{format_number(cursor_height)}"/>')
    left, top, right, bottom = calculate_ink_bounds(glyph_font, mark_glyphs + name_glyphs, size)
    top = min(top, cursor_top)
    right = max(right, cursor_left + cursor_width)
    bottom = max(bottom, cursor_top + cursor_height)
    margin = wordmark_margin_in_ems * size
    view_box = " ".join(format_number(value) for value in
                        (left - margin, top - margin, right - left + 2 * margin, bottom - top + 2 * margin))
    content = f'<g fill="{colour}">{draw_glyphs(glyph_font, mark_glyphs + name_glyphs, size)}{cursor}</g>'
    return wrap_svg(content, view_box, "CowTerm")


def write_text(path, text):
    with open(path, "w") as output:
        output.write(text)
    print(os.path.relpath(path, repository))


def write_png_from_svg(svg_path, png_path, pixels):
    run(["rsvg-convert", "--width", str(pixels), "--height", str(pixels), "--output", png_path, svg_path])
    print(os.path.relpath(png_path, repository))


def main():
    glyph_font = GlyphFont(font_path)
    with tempfile.TemporaryDirectory() as work_folder:
        hide_paths = trace_hide_sample(work_folder)
    art = draw_icon_art(glyph_font, hide_paths)
    icon_view_box = f"0 0 {icon_box_size} {icon_box_size}"
    icon_svg_path = os.path.join(logo_folder, "CowTermIcon.svg")
    write_text(icon_svg_path, wrap_svg(draw_squircle_icon(art), icon_view_box, "CowTerm"))
    write_png_from_svg(icon_svg_path, os.path.join(logo_folder, "CowTermIcon.png"), icon_png_pixels)
    # iOS wants an opaque square and rounds the corners itself, so there the hide fills the whole square.
    write_text(os.path.join(logo_folder, "CowTermIcon-square.svg"), wrap_svg(art, icon_view_box, "CowTerm"))
    mac_icon_view_box = f"0 0 {mac_icon_canvas_pixels} {mac_icon_canvas_pixels}"
    mac_icon_svg_path = os.path.join(app_icon_folder, "Icon.svg")
    write_text(mac_icon_svg_path, wrap_svg(draw_mac_app_icon(art), mac_icon_view_box, "CowTerm"))
    write_png_from_svg(mac_icon_svg_path, os.path.join(app_icon_folder, "Icon.png"), mac_icon_canvas_pixels)
    write_icon_composer_icon(art)
    write_text(os.path.join(logo_folder, "CowTermWordmark-light.svg"), draw_line_wordmark(glyph_font, ink))
    write_text(os.path.join(logo_folder, "CowTermWordmark-dark.svg"), draw_line_wordmark(glyph_font, white))


if __name__ == "__main__":
    main()
