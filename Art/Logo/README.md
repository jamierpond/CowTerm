# CowTerm logo

The mark is `]=(:)` set in JetBrains Mono Bold, a cow's face lying on its
side. The icon puts it, with a white outline, on a white squircle of black and
white cowhide. The wordmark is the mark, the name and a block cursor on one
line: `CowTermWordmark-light.svg` is for light backgrounds and
`CowTermWordmark-dark.svg` for dark ones.

The cowhide comes from `cowhide-rug.jpg`, "cowhide rug" by meta_maria_hb on
Flickr
(https://live.staticflickr.com/3705/18941730855_92338b2255.jpg), released
under CC0 1.0, so it is in the public domain. The script turns the photo into
black and white, cuts a square from it and traces that into vector shapes.

Every file here except the photo and this README is generated. To remake them:

    just logo

which runs `scripts/make-logo.py`. It needs `uv`, `nix` (for potrace),
ImageMagick and `rsvg-convert`. The layout numbers come from the design
prototype, `Prototypes/logo-options.html`.
