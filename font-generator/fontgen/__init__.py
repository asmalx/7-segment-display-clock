"""Font generator for the 7-segment dot display: TTF/OTF font -> C++ font file.

Modules:
    glyphs   render the characters of a font as bitmaps of a fixed height
    encode   pack the bitmaps for the firmware and write font<N>.cpp
    display  preview: the glyph sheet, and text as it looks on the clock
    cli      command line: python -m fontgen --help
    gui      window with a live preview: python -m fontgen.gui
"""
