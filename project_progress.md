# Project Progress: DFCoop (Dwarf Fortress Co-op Plugin)

## Architecture
- **Control model**: DF-authoritative, keyboard/menu-tree driven. All input is fed to DF viewscreens as interface keys.
- **Plugin (`coopserver`)**: C++ DFHack plugin running inside DF. WebSocket server on port 5000.
- **Protocol**: JSON over WebSocket. Server sends pre-rendered tile data (char + color), not raw DF structs.
- **Client**: Browser-based. Receives rendered viewport, cursor, screen state. Sends DF interface key names.
- **Update rate**: ~10Hz tile updates with delta compression.

## Completed (Phase 1-2)

### Server (C++)
- `coopserver.cpp`: Full plugin lifecycle, WebSocket integration, ~200-entry key_map, command queue, pause arbitration, report/announcement streaming, look/inspect, building/designation/military commands. Single-character keys mapped to STRING_A for full viewscreen support.
- `ws_server.cpp/hpp`: Custom RFC 6455 WebSocket server with SHA1/Base64, multi-threaded client handling, Json::Value API.
- `player_context.hpp`: Per-player viewport, cursor, mode, dirty flags, tile cache for diffing.
- `state_encoder/tiles.cpp`: Tiletype→ASCII character + color mapping using `ENUM_ATTR(tiletype, shape/material)`. Handles walls, floors, stairs, ramps, trees, water, magma, designations, hidden tiles. Origin-based viewport encoding (3 ints per tile: ch, fg, bg).
- `state_encoder/ui_state.cpp`: Viewscreen name, sidebar mode, in_game/in_menu flags.
- `state_encoder/events.cpp`: Announcements, unit snapshots, item snapshots.
- `protocol.hpp`: Full protocol documentation matching server implementation.

### Client (JavaScript)
- `ws_client.js`: Full message dispatch for all server types (map_update, map_diff, ui_state, events, combat_reports, announcements, pause_status, look_result, skills).
- `render.js`: Canvas tile renderer handling flat [ch, fg, bg] arrays and differential updates.
- `input.js`: Browser KeyboardEvent → DF interface key name mapping (movement, selection, z-levels, hotkeys, single-character passthrough). Mouse click → tile inspection via look command.
- `main.js`: Bootstrap that wires client, renderer, input handler, and all components. Manages global app state. Render loop with cursor overlay and UI updates.
- `components/cursor.js`: Blinking cursor highlight with crosshair overlay.
- `components/viewport.js`: Z-level, cursor position, viewport origin display.
- `components/menus.js`: Screen/mode name display, menu option list, announcement panel.
- `index.html`: Full layout with canvas, UI overlay, announcements panel, status bar with connection/viewport/pause indicators.

## Current Status
Phase 1 (protocol normalization), Phase 2 (functional browser client), Phase 3 (per-player viewport + presentation state), and Phase 4 (multiplayer contention rules) are implemented. Plugin builds successfully (Release, VS 2022 x64).

## Completed (Phase 3-4)

### Server Changes
- **Per-player independent viewport**: Each player maintains their own `view_x/y/z` in `PlayerContext`. Viewports initialized from DF state on first connection, then controlled independently via `view_move` messages. Players are NOT force-synced to DF's viewport every frame.
- **`view_move` command**: Clients can scroll viewport independently with `{type: "view_move", dx, dy, dz}`. Input-driven cursor movement (`input` command) still follows DF cursor sync.
- **Host/contention system**: First connected player becomes host. Host status transfers on disconnect. `host_player_id`, `is_host` flag, `player_name`, all tracked in `PlayerContext`.
- **Player list broadcast**: `player_list` message sent to all clients periodically (~2s) and on connect/disconnect. Includes id, name, is_host, viewport position.
- **Welcome message**: `welcome` message sent to each client on connect with `player_id`, `is_host`, initial viewport.
- **Pause arbitration (Phase 4)**: Any player can pause. Host has priority — host pause overrides. Unpause requires host consent when clients want to stay paused.
- **UI state enhancement**: `mode_name` (human-readable sidebar mode), `cursor_active` flag now sent in `ui_state` messages.
- **WebSocket thread cleanup**: Fixed resource leak — detached client threads self-clean from client map. `stop()` waits for active threads via atomic counter.
- **`set_name` command**: Clients can set display name (`{type: "set_name", name: "..."}` up to 32 chars).

### Client Changes
- **Phase 3 viewport scrolling**: `Ctrl+Arrow` keys scroll viewport independently (per-player free-look). `Ctrl+Shift+Arrow` for fast scroll (10 tiles). `Ctrl+</>` for Z-level.
- **Welcome handling**: Client receives player ID and host role on connect.
- **Player list panel**: New top-left panel shows connected players with host badge and "(You)" marker.
- **Mode name from server**: Sidebar mode display uses server-provided `mode_name` instead of client-side lookup table.
- **Viewport Z-level bug fixed**: Corrected `viewZ + cursorZ` summation bug in viewport.js.
- **Status bar**: Shows host role indicator and player ID.

## Next Steps (Phase 5+)
1. **End-to-end live test**: Deploy to DFHack, verify single-client and multi-client operation.
2. **Menu extraction**: Progressive extraction of DF viewscreen content for sidebar rendering (step 8d).
3. **Full coverage audit**: Unsupported viewscreens, missing hotkeys, additional panels.
4. **Spatial filtering for events**: Replace 500-item hardcoded limit with viewport-based culling.
5. **Reconnect behavior**: Validate reconnect, state recovery, and host transfer under edge cases.

## Completed (Phase 5)

### Server Changes
- **Key map expansion**: ~100+ new keys added to key_map — diagonal cursor (8), context scroll (4), second scroll (4), OPTION1-20, D_HOTKEY1-16, D_PAUSE/D_ONESTEP, designation sub-modes (13), designation item flags (8), traffic (4), priority (2), RECENTER, FILTER, building hotkeys, BACKSPACE, DELETE, STRING_A000.
- **Dynamic CUSTOM_* key parsing**: Server-side parsing for CUSTOM_A-Z, CUSTOM_SHIFT_A-Z, CUSTOM_CTRL_A-Z, CUSTOM_ALT_A-Z using computed offsets from `df::interface_key` enum ranges.
- **Unit overlay on tiles**: `unit_to_char()` maps citizens (☺), undead ('Z'), animals ('a'), others (☻). `unit_to_fg()` colors by role: white citizens, red hostiles, brown animals, cyan merchants/diplomats. Units pre-indexed by position for O(1) lookup.
- **Building overlay on tiles**: `building_to_char()` maps 35+ building types to display characters. `building_to_fg()` colors by type with construction state awareness (dark gray when under construction).
- **Item overlay on tiles**: Ground items shown as yellow '*' on floors/open spaces (not on walls).
- **Spatial filtering for events**: Split into `encode_new_announcements()` (global broadcast) and `encode_viewport_entities()` (per-player, filtered to viewport ± 1 Z-level, 200 item cap). Announcements broadcast to all; entity snapshots are per-player.
- **Menu/sidebar content extraction**: `ui_state.cpp` now extracts mode-specific content: QueryBuilding (building info + jobs), Look (units + building at cursor), UnitList (citizens list), JobList (active jobs), ViewBuilding (building info), ViewUnits (unit at cursor). Sent in `sidebar` field of `ui_state` message.
- **Error/chat message types**: Server can now send `error` and `chat` message types.

### Client Changes
- **Full input coverage**: Complete rewrite of input.js:
  - Ctrl+letter → CUSTOM_CTRL_X, Alt+letter → CUSTOM_ALT_X, Shift+letter → CUSTOM_SHIFT_X
  - F1-F12 → D_HOTKEY1-12
  - Home/End → STANDARDSCROLL_LEFT/RIGHT
  - Backspace/Delete → BACKSPACE/DELETE
  - Right-click → LEAVESCREEN
  - Scroll wheel: normal → menu scroll, Shift+scroll → context scroll, Ctrl+scroll → Z-level
- **Sidebar rendering**: menus.js now renders server-sent sidebar content (building info, job lists, unit lists) with color-coded display.
- **Error/chat handling**: Error messages shown as `[Error]` announcements, chat messages as `[Chat] sender: text`.
- **Exponential backoff reconnect**: 1s → 2s → 4s → ... → 30s max. Resets on successful connection. Player name automatically re-sent on reconnect.
- **Documentation updated**: run_instructions.md expanded with full controls reference (Ctrl/Alt/Shift combos, F-keys, scroll wheel, right-click), multiplayer notes, troubleshooting section, port conflict warning. protocol.hpp updated with Phase 5 message types, sidebar schema, key mapping section.

### Build
- All Phase 5 changes compile successfully: `coopserver.plug.dll` (Release, x64, VS 2022).

## Completed (Phase 6 — Quality Pass + Multi-Player Cursor Presence)

### Audit & Bug Fixes

#### CRITICAL
- **Pause logic fixed**: Host unpause now correctly overrides all client pauses. Previously `any_client_pause` could prevent host from unpausing—now only `host_wants_pause || host_client_pause` determines pause state, giving host true authority.
- **Name prompt on connect**: Added modal name entry UI (index.html). Players are prompted on `welcome` message. Name sent via `sendSetName()` and persisted for reconnect.

#### HIGH
- **Chat sender name**: Server now injects `player.player_name` into chat broadcasts. Chat no longer shows "Anonymous" for all.
- **WebSocket message size limit**: Added 1MB cap in `ws_server.cpp` `recv_frame()` — prevents memory exhaustion DoS.
- **Numpad diagonal movement**: Added Home/End/PageUp/PageDown as CURSOR_UPLEFT/DOWNLEFT/UPRIGHT/DOWNRIGHT with Shift=FAST variants in input.js.
- **tiletype_shape::NONE**: Now renders as space instead of '?' in tiles.cpp.

#### MEDIUM
- **Look result display**: Uses dedicated `#look-info` element instead of overwriting connection status. Auto-hides after 5s.
- **Chat input UI**: Added chat bar (input + send button) in bottom-right of overlay. Enter to send, Escape to blur. Chat/name input stops game key propagation.
- **Announcements panel hidden when empty**: Panel starts with `display:none`, shown on first announcement.
- **WebSocket close frame**: Server now responds with proper close frame (opcode 0x88) instead of silent disconnect.
- **WebSocket ping/pong**: Server handles ping frames (opcode 0x09) with pong response, and ignores pong frames.

### Signature Feature: Multi-Player Cursor Presence
- **What**: Every connected player's cursor is rendered live on other players' maps with unique colored markers and name labels.
- **Server**: `broadcast_player_list` now includes `cursor_x/y/z` per player. Broadcast frequency increased from 2s to 0.5s for smooth presence updates. Player cursor state synced from DF after each input feed.
- **Client**: `cursor.js` completely overhauled:
  - 8 distinct player colors (cyan, magenta, green, orange, red, blue, yellow, pink)
  - Other players' cursors shown as colored tile overlays with border on same Z-level
  - Player name label rendered above (or below if at top edge)
  - Proper buffer restore cycle — other cursors cleaned before own crosshair restore
  - Players on different Z-levels are hidden (no visual clutter)
  - Cursor position falls back to viewport center when no active cursor

### Remaining Known Issues (not yet addressed)
1. **Space key always pauses**: Should context-switch to STRING_A032 in text entry fields (naming, searching). Requires server-side tracking of whether current viewscreen is text-input mode.
2. **Cursor message affects global DF cursor**: `Gui::setCursorCoords()` moves the shared DF cursor. True per-player independence requires tracking cursors server-side only and not calling setCursorCoords from non-active players.
3. **UI state sent unconditionally every tick**: `ui_dirty` flag exists but isn't checked before encoding/sending. Should skip encoding when nothing changed.
4. **Sidebar empty for many modes**: Only modes 3,6,7,9,14,16 have extraction logic. Designations, stockpiles, burrows, zones, etc. need per-mode sidebar extraction.
5. **menu_options never populated from server**: The menu_options/menu_cursor fields are declared/rendered/sent but no server code populates them.
6. **Reconnect loses identity**: New client_id on reconnect means host status/viewport are lost.
7. **Dead API handlers**: ~15 server-side command handlers (designate, build, modify_item, job_cancel, etc.) exist but no client code sends them.
8. **Canvas not responsive**: Fixed 800×400px. Should resize with window.
9. **Performance**: `Buildings::findAtTile()` per-tile linear scan (should pre-index) and per-block item iteration (should pre-build position set).

### Build
- All Phase 6 changes compile successfully: `coopserver.plug.dll` (Release, x64, VS 2022).
