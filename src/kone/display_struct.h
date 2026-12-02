#ifndef DISPLAY_STRUCT_H
#define DISPLAY_STRUCT_H

#include <stdint.h>

#define DISP_ASCII_LO 32    // Lower limit of ASCII printable chars (incl.)
#define DISP_ASCII_HI 126   // Upper limit of ASCII printable chars (incl.)
#define DISP_ASCII_BS 8     // Backspace: clears the cell before the cursor
#define REG_ID_DISP_CHAR 19 // CPU register ID for send char
#define REG_ID_DISP_SET 18  // CPU register ID for send set bit

// DRP/DCP are uint8_t, and the stack starts below the display block.
static_assert(DISP_NCOLS >= 1 && DISP_NCOLS <= 256, "DISP_NCOLS out of range");
static_assert(DISP_NROWS >= 1 && DISP_NROWS <= 256, "DISP_NROWS out of range");
static_assert(DISP_NCOLS * DISP_NROWS < 65536 - 256,
              "the display block leaves no room for the stack");

typedef struct Display {
    uint8_t DM[DISP_NROWS * DISP_NCOLS]; // display memory
    uint8_t DRP;                         // display row pointer
    uint8_t DCP;                         // display column pointer
    uint8_t wrap;     // last cell written; the next char clears the screen
    uint32_t version; // bumped on every change, so unchanged frames are skipped
} Display;

#endif
