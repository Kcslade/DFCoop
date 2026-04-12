#pragma once
#include <vector>

// Encode tiles as flat array: [ch, fg, bg, ch, fg, bg, ...] for width*height tiles
// starting from (origin_x, origin_y) at z-level origin_z.
// ch = ASCII character code, fg = foreground color 0-15, bg = background color 0-15
std::vector<int> encode_tiles_for(int origin_x, int origin_y, int origin_z, int width, int height);
