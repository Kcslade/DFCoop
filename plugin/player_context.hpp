#pragma once

#include <string>
#include <vector>
#include <unordered_map>

struct PlayerContext {
    int id;   // websocket client id

    // Viewport state (per-player independent viewport)
    int view_x, view_y, view_z;
    int cursor_x, cursor_y, cursor_z;
    bool viewport_initialized = false;  // Set true on first frame sync from DF

    // UI state
    // (Menus are rendered via DF tile data; no structured menu state needed)

    // Interaction mode
    enum Mode { NORMAL, DESIGNATE_RECT, BUILD, LOOK } mode;

    // Multiplayer role state (Phase 3/4)
    bool is_host = false;               // First connected player
    std::string player_name = "Player"; // Display name

    // Pause state
    bool wants_pause = false;

    // Dirty flags for incremental updates
    bool viewport_dirty;
    bool ui_dirty;

    // Cache for diffing
    std::vector<int> last_tiles;

    PlayerContext() : 
        id(-1), 
        view_x(0), view_y(0), view_z(0), 
        cursor_x(-1), cursor_y(-1), cursor_z(-1),
        mode(NORMAL), 
        viewport_dirty(true), ui_dirty(true) 
    {
    }
};

// Global player map
extern std::unordered_map<int, PlayerContext> players;

// Helper functions
PlayerContext& get_or_create_player(int id);
void remove_player(int id);
