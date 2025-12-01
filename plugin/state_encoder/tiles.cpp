#include "tiles.hpp"
#include "df/world.h"
#include "df/map_block.h"
#include "df/tiletype.h"
#include "df/tile_designation.h"
#include "modules/Maps.h"
#include "json/json.h"

using namespace DFHack;
using namespace df::enums;

std::vector<int> encode_tiles_for(int center_x, int center_y, int center_z, int width, int height) {
    std::vector<int> tiles;
    tiles.reserve(width * height * 4);
    int start_x = center_x - width / 2;
    int start_y = center_y - height / 2;
    int end_x = start_x + width;
    int end_y = start_y + height;

    for (int z = center_z; z < center_z + 1; ++z) {
        for (int y = start_y; y < end_y; ++y) {
            for (int x = start_x; x < end_x; ++x) {
                df::map_block* block = Maps::getTileBlock(x, y, z);
                if (!block) {
                    // Void tile
                    tiles.push_back(0); // type
                    tiles.push_back(0); // designation
                    tiles.push_back(0); // material/variant
                    tiles.push_back(0); // color
                    continue;
                }

                int lx = x & 15;
                int ly = y & 15;

                df::tiletype type = block->tiletype[lx][ly];
                df::tile_designation des = block->designation[lx][ly];
                
                // Extract more data
                int material = 0; 
                int color = 0;    
                
                // Material and Color extraction is complex in DF.
                // Natural tiles depend on geology layers (Region/World data).
                // Constructed tiles might store material in specific structures.
                // For this implementation, we rely on the client to render based on 'tiletype' 
                // and 'designation' (hidden/light/flow).
                // Future improvements could use Maps::getTileMaterial(x,y,z) if available.
                
                tiles.push_back((int)type);
                tiles.push_back((int)des.whole);
                tiles.push_back(material);
                tiles.push_back(color);
            }
        }
    }
    return tiles;
}
