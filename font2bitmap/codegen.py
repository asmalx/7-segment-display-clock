'''
Generates the C++ font arrays in the format of src/fonts.h:

// Font data (pixel bitmap for each character)
const uint8_t fontBitmap1[] PROGMEM = {
    0x0, 0x11, ...,     // 0, char '!', 33 x 7 pixels, (29 bytes)
    ...
};

// Metadata: start index of each character, plus the end of the array
const uint16_t fontOffsets1[] PROGMEM = {
    0,      // 0, char '!', starts at index 0, len 29
    ...
    8887,   // end of array
};

The firmware expects the characters '!' .. '~' in order, and a height of
at least 8 pixels (the width is computed from the byte count).
'''

import encoding

def generate_C_code(chars: list[str], bitmaps: list, name: str = "1") -> tuple[str, str]:
    """Returns (bitmap array, offsets array) as C++ source for src/fonts.cpp."""
    font_lines = [
        "// Font data (pixel bitmap for each character)",
        f"const uint8_t fontBitmap{name}[] PROGMEM = {{",
    ]
    offset_lines = [
        "// Metadata: start index of each character, plus the end of the array",
        f"const uint16_t fontOffsets{name}[] PROGMEM = {{",
    ]

    offset = 0
    for i, (c, b) in enumerate(zip(chars, bitmaps)):
        enc = encoding.toVerticalEncodedBitmap(b)
        data = ", ".join(hex(v) for v in enc.a)
        font_lines.append(f"  {data}, // {i}, char '{c}', {enc.H} x {enc.W} pixels, ({len(enc)} bytes)")
        offset_lines.append(f"  {offset}, // {i}, char '{c}', starts at index {offset}, len {len(enc)}")
        offset += len(enc)

    offset_lines.append(f"  {offset} // end of array")
    font_lines.append("};")
    offset_lines.append("};")

    if offset > 0xFFFF:
        raise ValueError(f"font bitmap has {offset} bytes, the offsets are 16 bit")

    return "\n".join(font_lines), "\n".join(offset_lines)
