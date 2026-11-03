Run `python3 tests/test_font.py` with Python 3.10+ and a host C compiler
(`cc`, `clang`, or `gcc`). Set `CC` to select another host compiler.

The checks compile the production font initialization, UTF-8 decoder, and
rasterization loop with stubbed libnx/FreeType calls. They cover all language
settings, Korean/English switches, cached requests, pixels, and load failures.
Actual shared-font glyph shapes and in-game appearance require Switch testing.
