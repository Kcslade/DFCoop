#pragma once

/*
    DF Co-Op Protocol Definition (Normalized)
    ==========================================

    Architecture: DF-authoritative, keyboard/menu-tree driven.
    Server is the single source of truth for all game state.
    Clients send DF interface key names; server feeds them to the active viewscreen.

    ============================================
    Incoming Messages (Browser -> Server)
    ============================================

    1. Keyboard Input (primary interaction model)
    {
        "type": "input",
        "keys": [<string>, ...]
        // Array of DF interface key names from key_map (e.g. "CURSOR_UP", "SELECT",
        // "LEAVESCREEN"), OR single characters (e.g. "d", "b") which the server
        // maps to STRING_A### keys for viewscreen feed.
    }

    2. Cursor Position (direct positioning, e.g. from mouse click)
    {
        "type": "cursor",
        "x": <int>,  // World X coordinate
        "y": <int>,  // World Y coordinate
        "z": <int>   // World Z coordinate
    }

    3. Designation (area operations)
    {
        "type": "designate",
        "x": <int>, "y": <int>, "z": <int>,
        "width": <int>, "height": <int>,
        "mode": <string>  // "mine", "channel", "up_stair", "down_stair",
                          // "up_down_stair", "ramp", "remove", "smooth",
                          // "engrave", "chop", "gather", "traffic_high",
                          // "traffic_normal", "traffic_low", "traffic_restricted",
                          // "dump", "forbid", "melt", "hide" (and un- variants)
    }

    4. Build Command
    {
        "type": "build",
        "x": <int>, "y": <int>, "z": <int>,
        "building_type": <string>,
        "building_subtype": <string>,
        "width": <int>, "height": <int>,
        "direction": <int>
    }

    5. Look / Inspect
    {
        "type": "look",
        "x": <int>, "y": <int>, "z": <int>
    }

    6. Pause Toggle
    {
        "type": "pause_toggle"
    }

    7. Chat
    {
        "type": "chat",
        "text": <string>
    }

    8. Item Modification
    { "type": "modify_item", "id": <int>, "action": <string>, "value": <bool> }

    9. Job Commands
    { "type": "job_cancel"|"job_suspend"|"job_resume", "id": <int> }

    10. Workshop Commands
    { "type": "workshop_add_task"|"workshop_remove_task"|"workshop_set_repeat",
      "building_id": <int>, "job_id": <int>, "job_type": <string>, "repeat": <bool> }

    11. Military / Unit Commands
    { "type": "create_squad"|"assign_dwarf_to_squad"|"set_squad_alert"|
              "assign_schedule_order"|"assign_uniform"|"assign_equipment_item"|
              "squad_kill_order"|"squad_move_order"|"toggle_labor"|
              "assign_noble"|"assign_room"|"read_skills",
      ... (command-specific fields) }

    12. Viewport Scroll (Phase 3: per-player independent viewport)
    {
        "type": "view_move",
        "dx": <int>,  // Tiles to scroll X (negative=left)
        "dy": <int>,  // Tiles to scroll Y (negative=up)
        "dz": <int>   // Z-levels to scroll (positive=up)
    }

    13. Set Player Name (Phase 4)
    {
        "type": "set_name",
        "name": <string>  // Max 32 characters
    }

    ============================================
    Outgoing Messages (Server -> Browser)
    ============================================

    1. Full Map Update
    {
        "type": "map_update",
        "view_x": <int>, "view_y": <int>, "view_z": <int>,
        "cursor_x": <int>, "cursor_y": <int>, "cursor_z": <int>,
        "width": <int>, "height": <int>,
        "paused": <bool>,
        "tiles": [<int>, ...]
        // Flat array: [ch, fg, bg, ch, fg, bg, ...] for width*height tiles.
        // ch = ASCII char code, fg = foreground color 0-15, bg = background color 0-15.
        // Tile order: row-major (y outer, x inner).
    }

    2. Differential Map Update
    {
        "type": "map_diff",
        "view_x": <int>, "view_y": <int>, "view_z": <int>,
        "cursor_x": <int>, "cursor_y": <int>, "cursor_z": <int>,
        "paused": <bool>,
        "changes": [<int>, ...]
        // Flat array: [tileIndex, ch, fg, bg, tileIndex, ch, fg, bg, ...]
        // tileIndex = y * width + x
    }

    3. UI State Update
    {
        "type": "ui_state",
        "screen": <string>,       // Viewscreen class name
        "in_game": <bool>,        // True if in fortress mode
        "in_menu": <bool>,        // True if in title/menu
        "mode": <int>,            // Sidebar mode (plotinfo main.mode)
        "mode_name": <string>,    // Human-readable sidebar mode name (Phase 3)
        "cursor_active": <bool>,  // True if DF cursor is visible (Phase 3)
        "menu": <string>,         // Player's active menu context
        "cursor": <int>,          // Menu cursor position
        "options": [<string>, ...],
        "sidebar": {              // Phase 5: Mode-specific content (present when relevant)
            // QueryBuilding (mode 3) / ViewBuilding (mode 14):
            "building_name": <string>,
            "building_type": <int>,
            "building_subtype": <int>,
            "constructed": <bool>,
            "jobs": [{ "id": <int>, "type": <int>, "repeat": <bool>, "suspended": <bool> }],
            // Look (mode 6):
            "units": [{ "id": <int>, "name": <string>, "profession": <int> }],
            // UnitList (mode 7): same "units" array format
            // ViewUnits (mode 16):
            "unit_name": <string>, "unit_id": <int>, "profession": <int>,
            // JobList (mode 9):
            "jobs": [{ "id": <int>, "type": <int>, "suspended": <bool>, "x": <int>, "y": <int>, "z": <int> }]
        }
    }

    4. Events — Split in Phase 5:
    4a. Announcements (global broadcast to all players)
    {
        "type": "events",
        "data": [
            { "type": "announcement", "id": <int>, "text": <string>, "color": <int>, "year": <int>, "time": <int> }
        ]
    }

    4b. Viewport Entities (per-player, spatially filtered)
    {
        "type": "events",
        "data": [
            { "type": "units", "data": [{...}] },   // Filtered to player viewport ± 1 Z-level
            { "type": "items", "data": [{...}] }     // Filtered to player viewport, max 200
        ]
    }

    5. Combat Reports (per-player)
    {
        "type": "combat_reports",
        "reports": [{ "id": <int>, "type": <int>, "text": <string>, "year": <int>, "time": <int> }]
    }

    6. Announcements (per-player)
    {
        "type": "announcements",
        "announcements": [{ "id": <int>, "type": <int>, "text": <string>, "year": <int>, "time": <int> }]
    }

    7. Pause Status
    {
        "type": "pause_status",
        "paused": <bool>,
        "player_id": <int>
    }

    8. Look Result (per-player response)
    {
        "type": "look_result",
        "x": <int>, "y": <int>, "z": <int>,
        "tile_type": <int>, "designation": <int>,
        "items": [{...}], "units": [{...}], "building": {...}
    }

    9. Skills Result (per-player response)
    {
        "type": "skills",
        "unit_id": <int>,
        "skills": [{ "id": <int>, "rating": <int>, "experience": <int> }]
    }

    10. Welcome (Phase 3/4: sent on connect)
    {
        "type": "welcome",
        "player_id": <int>,
        "is_host": <bool>,
        "view_x": <int>, "view_y": <int>, "view_z": <int>
    }

    11. Player List (Phase 4: broadcast periodically and on connect/disconnect)
    {
        "type": "player_list",
        "players": [
            { "id": <int>, "name": <string>, "is_host": <bool>,
              "view_x": <int>, "view_y": <int>, "view_z": <int> }
        ]
    }

    12. Error Message (Phase 5: server -> client)
    {
        "type": "error",
        "message": <string>
    }

    13. Chat Message (Phase 5: server -> client broadcast)
    {
        "type": "chat",
        "name": <string>,    // Sender name
        "text": <string>     // Message text
    }

    ============================================
    Key Mapping (Phase 5 additions)
    ============================================

    The server key_map supports:
    - Standard DF keys: CURSOR_UP/DOWN/LEFT/RIGHT, SELECT, LEAVESCREEN, etc.
    - Diagonal: CURSOR_UPLEFT, CURSOR_UPRIGHT, CURSOR_DOWNLEFT, CURSOR_DOWNRIGHT + _FAST variants
    - Context/second scroll: CONTEXT_SCROLL_UP/DOWN/PAGE_UP/PAGE_DOWN, SECONDSCROLL_UP/DOWN/PAGEUP/PAGEDOWN
    - F-keys: D_HOTKEY1 through D_HOTKEY16
    - OPTION1 through OPTION20
    - Designation sub-modes: D_DESIGNATE_DIG thru D_DESIGNATE_TRAFFIC, D_DESIGNATE_REMOVE
    - Dynamic CUSTOM_* keys: CUSTOM_A-Z, CUSTOM_SHIFT_A-Z, CUSTOM_CTRL_A-Z, CUSTOM_ALT_A-Z
    - Text input: BACKSPACE, DELETE, STRING_A000 (space)

    WebSocket: Port 5000, path /coop
    Tile color palette: Standard DF 16-color (0=black, 1=blue, 2=green, 3=cyan,
    4=red, 5=magenta, 6=brown, 7=lgray, 8=dgray, 9=lblue, 10=lgreen, 11=lcyan,
    12=lred, 13=lmagenta, 14=yellow, 15=white)
*/
