#include "tiles.hpp"
#include "df/world.h"
#include "df/map_block.h"
#include "df/tiletype.h"
#include "df/tiletype_shape.h"
#include "df/tiletype_material.h"
#include "df/tile_designation.h"
#include "df/tile_dig_designation.h"
#include "df/unit.h"
#include "df/building.h"
#include "df/building_type.h"
#include "df/item.h"
#include "modules/Maps.h"
#include "modules/Units.h"
#include "modules/Buildings.h"
#include "DataDefs.h"

using namespace DFHack;
using namespace df::enums;

// Map DF tiletype shape to a display character (ASCII)
static int shape_to_char(df::tiletype_shape shape) {
    switch (shape) {
        case tiletype_shape::WALL:          return '#';
        case tiletype_shape::FORTIFICATION: return '+';
        case tiletype_shape::FLOOR:         return '.';
        case tiletype_shape::STAIR_UP:      return '<';
        case tiletype_shape::STAIR_DOWN:    return '>';
        case tiletype_shape::STAIR_UPDOWN:  return 'X';
        case tiletype_shape::RAMP:          return '^';
        case tiletype_shape::RAMP_TOP:      return ' ';
        case tiletype_shape::EMPTY:         return ' ';
        case tiletype_shape::BRANCH:        return '|';
        case tiletype_shape::TRUNK_BRANCH:  return '|';
        case tiletype_shape::TWIG:          return ':';
        case tiletype_shape::SAPLING:       return 'i';
        case tiletype_shape::SHRUB:         return '"';
        case tiletype_shape::BOULDER:       return '*';
        case tiletype_shape::PEBBLES:       return ',';
        case tiletype_shape::BROOK_BED:     return '~';
        case tiletype_shape::BROOK_TOP:     return '~';
        case tiletype_shape::ENDLESS_PIT:   return ' ';
        case tiletype_shape::NONE:          return ' ';
        default:                            return '?';
    }
}

// Map DF tiletype material to a foreground color (0-15, DF standard palette)
static int material_to_fg(df::tiletype_material mat, df::tiletype_shape shape) {
    bool is_wall = (shape == tiletype_shape::WALL || shape == tiletype_shape::FORTIFICATION);
    switch (mat) {
        case tiletype_material::STONE:         return is_wall ? 7 : 8;
        case tiletype_material::SOIL:          return 6;
        case tiletype_material::GRASS_LIGHT:   return 10;
        case tiletype_material::GRASS_DARK:    return 2;
        case tiletype_material::GRASS_DRY:     return 6;
        case tiletype_material::GRASS_DEAD:    return 8;
        case tiletype_material::PLANT:         return 2;
        case tiletype_material::TREE:           return 6;
        case tiletype_material::MINERAL:       return is_wall ? 15 : 7;
        case tiletype_material::CONSTRUCTION:  return 15;
        case tiletype_material::LAVA_STONE:    return 4;
        case tiletype_material::FEATURE:       return 3;
        case tiletype_material::FROZEN_LIQUID: return 11;
        case tiletype_material::FIRE:          return 12;
        case tiletype_material::CAMPFIRE:      return 12;
        case tiletype_material::ASHES:         return 8;
        case tiletype_material::MAGMA:         return 4;
        case tiletype_material::POOL:          return 9;
        case tiletype_material::BROOK:         return 9;
        case tiletype_material::RIVER:         return 1;
        case tiletype_material::DRIFTWOOD:     return 6;
        case tiletype_material::MUSHROOM:      return 5;
        case tiletype_material::ROOT:          return 6;
        case tiletype_material::AIR:           return 0;
        default:                               return 7;
    }
}

// Get display character for a building tile
static int building_to_char(df::building* bld) {
    switch (bld->getType()) {
        case building_type::Chair:          return 'h';
        case building_type::Bed:            return 'b';
        case building_type::Table:          return 't';
        case building_type::Coffin:         return 'n';
        case building_type::FarmPlot:       return '+';
        case building_type::Furnace:        return 14; // ♫
        case building_type::TradeDepot:     return 'D';
        case building_type::Door:           return '+';
        case building_type::Floodgate:      return 'X';
        case building_type::Box:            return 'h';
        case building_type::Weaponrack:     return 'r';
        case building_type::Armorstand:     return 'A';
        case building_type::Workshop:       return 20; // ¶
        case building_type::Cabinet:        return 'n';
        case building_type::Statue:         return 234; // Ω
        case building_type::WindowGlass:    return 'Y';
        case building_type::WindowGem:      return 'Y';
        case building_type::Well:           return 'O';
        case building_type::Bridge:         return '=';
        case building_type::RoadDirt:       return '+';
        case building_type::RoadPaved:      return '+';
        case building_type::SiegeEngine:    return 'S';
        case building_type::Trap:           return '^';
        case building_type::AnimalTrap:     return '^';
        case building_type::Support:        return 'I';
        case building_type::ArcheryTarget:  return 'A';
        case building_type::Chain:          return '-';
        case building_type::Cage:           return '#';
        case building_type::Stockpile:      return 'P';
        case building_type::Civzone:        return 'Z';
        case building_type::Weapon:         return '/';
        case building_type::Hatch:          return 'X';
        case building_type::GrateWall:      return '#';
        case building_type::GrateFloor:     return '#';
        case building_type::BarsVertical:   return '|';
        case building_type::BarsFloor:      return '=';
        case building_type::GearAssembly:   return '*';
        case building_type::AxleHorizontal: return '=';
        case building_type::AxleVertical:   return '|';
        case building_type::WaterWheel:     return 'W';
        case building_type::Windmill:       return 'W';
        case building_type::TractionBench:  return 'v';
        case building_type::Slab:           return '=';
        case building_type::NestBox:        return 'N';
        case building_type::Hive:           return 'H';
        case building_type::Bookcase:       return 'n';
        case building_type::Instrument:     return 6;
        case building_type::DisplayFurniture: return '#';
        case building_type::OfferingPlace:  return 'o';
        case building_type::Construction:   return 0; // Use tiletype char instead
        default:                            return '?';
    }
}

// Color for a building
static int building_to_fg(df::building* bld) {
    if (!bld->flags.bits.exists) return 8; // Under construction: dark gray
    switch (bld->getType()) {
        case building_type::Workshop: return 6;  // brown
        case building_type::Furnace:  return 12; // light red
        case building_type::Trap:     return 13; // light magenta
        case building_type::Bridge:   return 7;  // light gray
        case building_type::Door:     return 6;  // brown
        case building_type::Well:     return 9;  // light blue
        case building_type::FarmPlot: return 2;  // green
        default:                      return 15; // white
    }
}

// Get a character/color for a unit. Returns the unit's profession-based display char.
static int unit_to_char(df::unit* unit) {
    if (Units::isCitizen(unit, true)) return 1; // ☺
    if (unit->enemy.undead) return 'Z';
    if (Units::isAnimal(unit)) return 'a';
    return 2; // ☻ (non-citizen humanoid)
}

static int unit_to_fg(df::unit* unit) {
    if (unit->enemy.undead) return 8;  // dark gray for undead
    if (Units::isCitizen(unit, true)) return 15; // white for citizens
    if (Units::isAnimal(unit)) return 6; // brown for animals
    if (unit->flags1.bits.merchant) return 3; // cyan for merchants
    if (unit->flags1.bits.diplomat) return 11; // light cyan for diplomats
    if (Units::isDanger(unit)) return 12; // light red for hostiles
    return 7; // light gray default
}

// Encode tiles as flat array: [ch, fg, bg, ch, fg, bg, ...] for width*height tiles
// starting from (origin_x, origin_y) at z-level origin_z
// Overlays units, buildings, and items on top of terrain.
std::vector<int> encode_tiles_for(int origin_x, int origin_y, int origin_z, int width, int height) {
    std::vector<int> tiles;
    tiles.reserve(width * height * 3);

    // Pre-index units by tile position for fast lookup
    std::unordered_map<uint64_t, df::unit*> unit_map;
    for (auto* unit : df::global::world->units.active) {
        if (!unit || unit->pos.z != origin_z) continue;
        if (unit->pos.x < origin_x || unit->pos.x >= origin_x + width) continue;
        if (unit->pos.y < origin_y || unit->pos.y >= origin_y + height) continue;
        if (unit->flags1.bits.caged || unit->flags1.bits.hidden_in_ambush) continue;
        uint64_t key = ((uint64_t)unit->pos.x << 32) | (uint64_t)(unsigned int)unit->pos.y;
        // First unit at position wins (could prioritize citizens later)
        if (unit_map.find(key) == unit_map.end()) {
            unit_map[key] = unit;
        }
    }

    // Pre-index buildings by tile position for fast lookup (avoids O(n) Buildings::findAtTile per tile)
    std::unordered_map<uint64_t, df::building*> building_map;
    for (auto* bld : df::global::world->buildings.all) {
        if (!bld) continue;
        // Buildings span from (x1,y1,z) to (x2,y2,z) — index every tile they cover
        if (bld->z != origin_z) continue;
        int bx1 = std::max(bld->x1, origin_x);
        int by1 = std::max(bld->y1, origin_y);
        int bx2 = std::min(bld->x2, origin_x + width - 1);
        int by2 = std::min(bld->y2, origin_y + height - 1);
        for (int by = by1; by <= by2; ++by) {
            for (int bx = bx1; bx <= bx2; ++bx) {
                uint64_t key = ((uint64_t)(unsigned int)bx << 32) | (uint64_t)(unsigned int)by;
                if (building_map.find(key) == building_map.end()) {
                    building_map[key] = bld;
                }
            }
        }
    }

    for (int y = origin_y; y < origin_y + height; ++y) {
        for (int x = origin_x; x < origin_x + width; ++x) {
            df::map_block* block = Maps::getTileBlock(x, y, origin_z);
            if (!block) {
                tiles.push_back(' ');
                tiles.push_back(0);
                tiles.push_back(0);
                continue;
            }

            int lx = x & 15;
            int ly = y & 15;

            df::tiletype tt = block->tiletype[lx][ly];
            df::tile_designation des = block->designation[lx][ly];

            // Hidden (unexplored) tile
            if (des.bits.hidden) {
                tiles.push_back(' ');
                tiles.push_back(0);
                tiles.push_back(0);
                continue;
            }

            // Extract shape and material via DFHack attribute lookup
            df::tiletype_shape shape = ENUM_ATTR(tiletype, shape, tt);
            df::tiletype_material mat = ENUM_ATTR(tiletype, material, tt);

            int ch = shape_to_char(shape);
            int fg = material_to_fg(mat, shape);
            int bg = 0;

            // Liquid overlay
            if (des.bits.flow_size > 0) {
                ch = '~';
                if (des.bits.liquid_type == 1) {
                    fg = 12; bg = 4; // magma: bright red on red
                } else {
                    fg = 9; bg = 1;  // water: bright blue on blue
                }
            }

            // Building overlay (below units, above terrain)
            uint64_t bkey = ((uint64_t)(unsigned int)x << 32) | (uint64_t)(unsigned int)y;
            auto bit = building_map.find(bkey);
            df::building* bld = (bit != building_map.end()) ? bit->second : nullptr;
            if (bld) {
                int bch = building_to_char(bld);
                if (bch > 0) {
                    ch = bch;
                    fg = building_to_fg(bld);
                }
                // Construction buildings use the tiletype char but get the building color
                else if (bld->getType() == building_type::Construction) {
                    fg = bld->flags.bits.exists ? 15 : 8;
                }
            }

            // Item overlay — show top item on ground (only floors/open spaces, not inside walls)
            if (!bld && shape != tiletype_shape::WALL && shape != tiletype_shape::FORTIFICATION) {
                for (int32_t item_id : block->items) {
                    df::item* item = df::item::find(item_id);
                    if (item && item->pos.x == x && item->pos.y == y && item->pos.z == origin_z) {
                        if (!item->flags.bits.in_building && !item->flags.bits.in_inventory
                            && !item->flags.bits.hidden && !item->flags.bits.in_job) {
                            ch = '*';
                            fg = 14; // yellow for items on ground
                            break; // Show first visible item only
                        }
                    }
                }
            }

            // Designation highlight
            if (des.bits.dig != tile_dig_designation::No) {
                bg = 8; // dark gray background
            }

            // Unit overlay (highest priority, on top of everything)
            uint64_t ukey = ((uint64_t)(unsigned int)x << 32) | (uint64_t)(unsigned int)y;
            auto uit = unit_map.find(ukey);
            if (uit != unit_map.end()) {
                ch = unit_to_char(uit->second);
                fg = unit_to_fg(uit->second);
                // Keep the terrain bg so units are displayed in context
            }

            tiles.push_back(ch);
            tiles.push_back(fg);
            tiles.push_back(bg);
        }
    }
    return tiles;
}
