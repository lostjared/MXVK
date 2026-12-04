# Text Map

The demo scrolls a text file with the same word shuffle and alternating case as `twist-app`. The scrolling characters reveal a looping video or a still PNG on a black background.

```text
text_map --text "input.txt" --input "clip.mp4" --delay 50000 --resolution 1280x720 --font-size 32 --output "result.mp4" --codec libx264 --fps 30 --crf 18
```

```text
text_map --text "input.txt" --image "picture.png"
```

`--text` selects the text file and `--delay` sets the microseconds between chunks of up to 16 characters. The default delay is 50000. Use `0` to advance as fast as the display allows. The first pass starts uppercase by default. Pass `--lower` to start lowercase.

Add `--as-is` to scroll UTF-8 text in order with its original case, punctuation, symbols, line breaks, and blank lines. Spaces are preserved, and tabs advance to the next four-column tab stop. Long lines still wrap at the window edge, and the file repeats.

`--input` selects a video for silent, looping playback through the glyphs. Use `--image` to select a PNG for the same effect. When neither a video nor a PNG is specified, the demo uses the bundled `intro.png`. The existing `--texture` option also accepts a PNG, and `--image` takes precedence if both image options are supplied. The scrolling text uses the bundled `font.ttf` by default. Pass `--font "path/to/font.ttf"` or `--font-path "path/to/font.ttf"` to use another font. If both are supplied, `--font` takes precedence. Set the glyph size with `--font-size`.

Add `--stop` to play the input video once and exit. If you also pass `--output`, the recording is finalized before exit.

`--output` records the masked result through MXWrite at the requested resolution. `--codec` (also `--encode-codec`) selects the encoder. `--crf` and `--cq` are aliases for the same quality setting. `--fps` sets the recording rate, which defaults to the input video's reported frame rate or 30 FPS for a still image. Run `--help` for the available switches.

## Controls

- `Escape` - quit

## How It Works

The demo reads runs of ASCII letters and digits, shuffles them each pass, and joins them with spaces. It alternates case across letters and flips the starting case after each pass. The stream wraps at the window edge and scrolls upward as rows fill.

Each glyph is rasterized once into a shared atlas. The renderer reuses those glyphs as the text scrolls. The fragment shader samples the image in window coordinates and uses glyph coverage to preserve antialiased edges.

