#pragma once

/*
    DF Co-Op Protocol Definition

    Incoming Messages (Browser -> Server):
    --------------------------------------
    
    1. Cursor Movement
    {
        "type": "cursor_move",
        "dx": <int>, // Delta X
        "dy": <int>, // Delta Y
        "dz": <int>  // Delta Z (optional)
    }

    2. Menu Selection
    {
        "type": "menu_select",
        "index": <int> // Index of the menu option to select
    }

    3. Designation (Digging, etc.)
    {
        "type": "designation",
        "mode": <int>, // Designation mode ID
        "from": [x, y, z],
        "to": [x, y, z]
    }
    
    4. Key Press (Generic Input)
    {
        "type": "input",
        "key": <string> // e.g., "Enter", "Esc", "a", "b"
    }

    Outgoing Messages (Server -> Browser):
    --------------------------------------

    1. Map Update (Tiles)
    {
        "type": "map_update",
        "tiles": [
            {
                "x": <int>,
                "y": <int>,
                "type": <int>,
                "variant": <int>,
                "fg": <int>,
                "bg": <int>
            },
            ...
        ]
    }

    2. UI State Update
    {
        "type": "ui_state",
        "screen": <string>, // Class name of current viewscreen
        "menu": <string>,   // Active virtual menu ID
        "options": [<string>, ...],
        "cursor": <int>
    }

    3. Events
    {
        "type": "event",
        "subtype": "new_unit" | "new_item" | "announcement",
        ... (subtype specific fields)
    }
*/
