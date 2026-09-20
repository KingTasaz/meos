#ifndef GLYPHS_H
#define GLYPHS_H

#include "types.h"

#define glyphWidth 8
#define glyphHeight 10

typedef struct glyph {
    uint8_t rows[glyphHeight];
} glyph;


extern glyph charmap[256];


#endif