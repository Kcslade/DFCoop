# Run Instructions for DF Co-Op

## 1. Install the Plugin
Copy `coopserver.plug.dll` to your `Dwarf Fortress/hack/plugins/` folder.

## 2. Start Dwarf Fortress
Launch Dwarf Fortress with DFHack enabled.

## 3. Enable the Plugin
Open the DFHack console and run:
```
enable coopserver
```
The WebSocket server starts on **port 5000**. You should see a log message confirming this.

> **Port conflict**: If another application is using port 5000, the plugin will fail to start. Close the conflicting application or change the port in the source.

## 4. Connect Clients
1. Serve the `webclient/` folder with any HTTP server, e.g.:
   ```
   cd dfcoop/webclient
   python -m http.server 8080
   ```
2. Open `http://localhost:8080` in a modern browser (Chrome, Firefox, Edge).
3. The client auto-connects to `ws://localhost:5000`.
4. The status bar shows "Connected" when successful.
5. Multiple clients can connect simultaneously — the first player is the host.

### Set Your Name
When connecting for the first time, enter a name when prompted. This name is shown to other players in the player list. If you disconnect and reconnect, your name is automatically re-sent.

## 5. Controls

### Navigation
- **Arrow keys**: Move cursor
- **Shift + Arrow**: Fast cursor movement (10 tiles)
- **Ctrl + Scroll wheel**: Change Z-level (up/down)
- **< / >**: Z-level up / down
- **Home / End**: Scroll viewport left / right
- **Scroll wheel**: Menu scroll (up/down)
- **Shift + Scroll wheel**: Context scroll

### General
- **Enter**: Select / confirm
- **Escape**: Back / cancel
- **Right-click**: Back / cancel (same as Escape)
- **Tab**: Change tab (Shift+Tab for reverse)
- **Space**: Toggle pause
- **Backspace / Delete**: Text editing in DF prompts

### Hotkeys
- **Letter keys**: DF hotkeys (d=designations, b=build, k=look, q=query, etc.)
- **Ctrl + Letter**: CUSTOM_CTRL_X keys (for DF menus that use Ctrl combos)
- **Alt + Letter**: CUSTOM_ALT_X keys
- **Shift + Letter**: CUSTOM_SHIFT_X keys (uppercase input / DF shift-hotkeys)
- **F1–F12**: DF hotkeys 1–12 (military, bookmarks, etc.)

### Multiplayer
- Each client gets its own independent viewport
- The first connected client is designated as the **host** (shown in player list)
- All clients share the same game state — input from any client affects the game
- Sidebar content (building queries, unit lists, job lists) is sent to all clients

## 6. Architecture Notes
- The server is DF-authoritative: all keyboard input is fed to the real DF viewscreen.
- All connected clients share the same game state and cursor.
- The browser receives rendered tile data (character + color), not raw DF structs.
- Map updates are sent at ~10Hz with delta compression.
- Units, buildings, and items are overlaid on tiles server-side.
- Events (unit/item snapshots) are spatially filtered per player's viewport.
- Announcements are broadcast globally to all players.
- The client uses exponential backoff for reconnection (1s → 2s → 4s → … → 30s max).

## 7. Troubleshooting
- **"Disconnected" in status bar**: The plugin may have crashed or been disabled. Check the DFHack console for errors.
- **No tiles rendering**: Make sure you're in fortress mode (not the title screen). The tile encoder only works in `viewscreen_dwarfmodest`.
- **Keys not working**: Click on the game canvas first to ensure it has keyboard focus.
- **Port 5000 in use**: Another application (e.g., AirPlay on macOS) may be using the port.

## 8. Disable the Plugin
```
disable coopserver
```
