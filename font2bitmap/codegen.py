'''
// Font data (pixel values for each character)
const uint8_t fontData[] PROGMEM = {
    0x00, 0x11, 0x22,       // Data for 'A' (3 bytes)
    0x33, 0x44,             // Data for 'B' (2 bytes)
    0x55, 0x66, 0x77, 0x88, // Data for 'C' (4 bytes)
    // Add more characters here
};

// Metadata: Start index and length for each character
const uint8_t fontOffsets[][2] PROGMEM = {
    {0, 3}, // 'A' starts at index 0, length 3
    {3, 2}, // 'B' starts at index 3, length 2
    {5, 4}, // 'C' starts at index 5, length 4
    // Add more offsets here
};


'''

import encoding

def generate_C_code(chars: list[str], bitmaps: list) -> str:
    font_array = '''
    // Font data (pixel bitmap for each character)
    const uint8_t fontData[] PROGMEM = {\n
    '''
    
    offsets_array = '''
    // Metadata: Start index and length for each character
    const int fontOffsets[][2] PROGMEM = {
    
    '''
    
    offset = 0
    for i, (c, b) in enumerate(zip(chars, bitmaps)):
        enc = encoding.toVerticalEncodedBitmap(b)
        bytes_ = "\t" + ", ".join([hex(b) for b in enc.a])
        comment =f", //{i}, char '{c}', {enc.H} x {enc.W} pixels, ({len(enc)} bytes)"
        font_array = font_array  + bytes_ + comment + "\n"
        
        offsets = "\t{" + f"{offset}, " + f"{len(enc)}" + "}, //" + f"{i}, char '{c}', starts at index {offset}, len {len(enc)}" 
        offset = offset + len(enc)
        
        offsets_array = offsets_array + offsets + "\n"
        
    font_array += "};"
    offsets_array += "};"
        
        
    return font_array, offsets_array