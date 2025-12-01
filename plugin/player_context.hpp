#pragma once

#include <string>
#include <vector>
#include <unordered_map>

struct PlayerContext {
    int id;   // websocket client id

    // Viewport state
    int view_x, view_y, view_z;
    int cursor_x, cursor_y, cursor_z;

    // UI state
    std::string active_menu;
    int menu_cursor;
    std::vector<std::string> menu_options;

    // Interaction mode
    enum Mode { NORMAL, DESIGNATE_RECT, BUILD, LOOK } mode;

    // Pause state
    bool wants_pause = false;

    // Dirty flags for incremental updates
    bool viewport_dirty;
    bool ui_dirty;

    // Cache for diffing
    std::vector<int> last_tiles;
    struct TileCache {
        int type;
        int variant;
        int fg;
        int bg;
        bool operator!=(const TileCache& other) const {
            return type != other.type || variant != other.variant || fg != other.fg || bg != other.bg;
        }
    };
    std::vector<TileCache> tile_cache; // Flattened 80x25 array

    PlayerContext() : 
        id(-1), 
        view_x(0), view_y(0), view_z(0), 
        cursor_x(-1), cursor_y(-1), cursor_z(-1),
        menu_cursor(0), 
        mode(NORMAL), 
        viewport_dirty(true), ui_dirty(true) 
    {
        tile_cache.resize(80 * 25, {-1, -1, -1, -1});
    }
};

// Global player map
extern std::unordered_map<int, PlayerContext> players;

// Helper functions
PlayerContext& get_or_create_player(int id);
void remove_player(int id);
