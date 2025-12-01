# Run Instructions for DF Co-Op

## 1. Install the Plugin
Ensure `coopserver.plug.dll` is in your `Dwarf Fortress/hack/plugins/` folder.

## 2. Start Dwarf Fortress
Launch Dwarf Fortress with DFHack enabled.

## 3. Start the Server
Open the DFHack console (usually runs in a separate window or can be accessed via `gui/launcher`).
Run the following command:
```
coopserver-start
```
You should see a message indicating the server has started on port 8080.

## 4. Connect Clients
1.  Navigate to the `webclient` folder in this repository.
2.  Open `index.html` in a modern web browser (Chrome, Firefox, Edge).
3.  The client will automatically attempt to connect to `ws://localhost:8080`.
4.  Once connected, you will see the game view.

## 5. Gameplay
*   **Mouse**: Click to designate mining/building (depending on active mode).
*   **Keyboard**: Use standard DF hotkeys (e.g., arrow keys to move cursor).
*   **Pause**: Press Space to request a pause/resume.

## 6. Stop the Server
To stop the server, run:
```
coopserver-stop
```
in the DFHack console.
