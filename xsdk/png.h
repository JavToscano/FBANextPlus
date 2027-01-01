#ifndef FBA_PNG_H
#define FBA_PNG_H

// Reads a .png of up to 1024 x 1024, not interlaced, fitted to width x height R5G6B5 pixels. False if it can't.
bool png_read(const char *path, UINT16 *pixels, UINT32 width, UINT32 height);

#endif
