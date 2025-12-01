# Project Progress: DFCoop (Dwarf Fortress Co-op Plugin)

## Overview
This project aims to enable multiplayer cooperative gameplay in Dwarf Fortress by creating a DFHack plugin that acts as a WebSocket server. This server streams game state to connected clients and accepts commands to control the game.

## Architecture
- **Plugin (`coopserver`)**: A C++ plugin for DFHack that runs within the Dwarf Fortress process.
- **Communication**: JSON over WebSockets.
- **State Management**: Delta-compressed updates for map tiles, full updates for UI state.

## Progress Summary

### 1. Core Plugin Structure
- **`coopserver.cpp`**: The main entry point.
  - Implemented standard DFHack plugin hooks (`plugin_init`, `plugin_onupdate`, etc.).
  - Integrated a WebSocket server loop to handle network traffic without blocking the game main loop (too much).
  - Implemented a command queue to safely execute client actions during the DFHack thread execution.

### 2. Player Management (`player_context.hpp`)
- Created a `PlayerContext` structure to track:
  - Connection ID.
  - Viewport coordinates (x, y, z).
  - Cursor position.
  - Last known state (for delta compression).
  - Pause requests.

### 3. State Encoding (`state_encoder/`)
- **Tiles**: Implemented logic to read `df::map_block` data and serialize tile types, designations, items, units, and buildings into JSON.
- **UI**: Implemented serialization for basic UI state (current viewscreen, menu context).
- **Events**: Implemented streaming of reports (combat logs) and announcements.

### 4. Command Handling
Implemented a robust switch-case system to handle incoming JSON commands:
- **Cursor Movement**: Updates server-side cursor and viewport.
- **Designations**: Mining, chopping, gathering, etc.
- **Building**: Construction of walls, floors, workshops, and furniture.
- **Job Management**: Canceling, suspending, and prioritizing jobs.
- **Squad Control**: Creating squads, assigning orders (move, kill), and managing equipment.
- **Unit Management**: Toggling labors, assigning nobles/rooms.

### 5. Technical Challenges & Fixes
- **API Compliance**: Adapted code to match the specific DFHack API version available in the headers.
  - Replaced non-existent static methods (e.g., `df::job::find`) with manual linked-list traversal helpers.
  - Fixed memory allocation using `df::allocate<T>` instead of raw `new` where appropriate for DF structures.
- **Compilation**: Configured `CMakeLists.txt` and `c_cpp_properties.json` for proper include paths and build settings.

## Current Status
The backend C++ plugin code is feature-complete for the initial prototype. It compiles (pending final user verification) and implements the core loop of "Read Game State -> Send to Client -> Receive Command -> Execute in Game".

## Next Steps
1. **Build Verification**: Compile the plugin against a live DFHack development environment.
2. **Frontend Development**: Create the web client to render the JSON data and send commands.
3. **Testing**: Test synchronization and performance with multiple connected clients.
