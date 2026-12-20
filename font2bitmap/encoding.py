
import numpy as np

class VerticalEncodedBitmap:
    def __init__(self, width: int, height: int, enc_array: list[int]):
        self.a: list[int] = enc_array # in C should be a pointer
        self.W, self.H = width, height
        
    def __len__(self):
        return len(self.a)
            
    def at(self, i: int, j: int) -> int:
        pixel_index = i + j * self.H
        bk = pixel_index // 8 # byte index 
        bi = pixel_index % 8  # bit index in bk
        return (self.a[bk] & (1 << bi)) > 0
    
    def bitmap(self):
        a = np.zeros((self.H, self.W))
        for i in range(self.H):
            for j in range(self.W):
                a[i,j] = self.at(i,j)
        return a    
    
    
    
    
'''
Encodes bitmap to bytes vertically
b1 c2 .
b2 c3 . 
b3 c4 .
b4 c5 .
b5 c6 .
b6 c7 .
b7 c8 .
b8 d1 . 
c1 d2 .

'''
    
def toVerticalEncodedBitmap(bitmap) -> VerticalEncodedBitmap:
    h, w = bitmap.shape
    enc_bytes = []
    b = 0
    bk = 0
    for bj in range(w): # iterate over w
        for bi in range(h): #iterate over h
            b = b | (int(bitmap[bi, bj]) << bk)
            bk += 1

            if bk==8:
                bk = 0
                enc_bytes.append(b & 255)
                b = 0

    # last partial byte (padded with zero bits): without it up to 7 pixels
    # are lost and the firmware computes the width one column too small
    if bk > 0:
        enc_bytes.append(b & 255)

    return VerticalEncodedBitmap(w, h, enc_bytes)
            
    