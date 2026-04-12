// main.js - DFCoop client bootstrap
// All classes are defined in prior scripts; this file instantiates and wires them.

(function () {
    'use strict';

    // ---------------------
    // Application State
    // ---------------------
    const state = {
        connected: false,
        paused: true,
        viewX: 0, viewY: 0, viewZ: 0,
        cursorX: -1, cursorY: -1, cursorZ: -1,
        width: 80, height: 25,
        screen: 'unknown',
        mode: -1,
        modeName: '',
        cursorActive: false,
        inGame: false,
        inMenu: false,
        menuOptions: [],
        menuCursor: 0,
        tiles: null,
        sidebar: null,
        // Phase 3/4: Player and multiplayer state
        playerId: -1,
        isHost: false,
        players: [],
        // Phase 6: Chat focus tracking
        chatFocused: false,
        // Phase 7: Text entry mode detection
        textEntry: false
    };
    window.appState = state; // Expose for input.js mouse handler

    // ---------------------
    // Instantiate Components
    // ---------------------
    const renderer = new TileRenderer('df-canvas');
    const cursorOverlay = new CursorOverlay();
    const viewportInfo = new ViewportInfo();
    const menuDisplay = new MenuDisplay();

    // ---------------------
    // Name Entry Modal
    // ---------------------
    const nameModal = document.getElementById('name-modal');
    const nameInput = document.getElementById('name-input');
    const nameOk = document.getElementById('name-ok');
    let playerName = '';

    function submitName() {
        const name = (nameInput.value || '').trim();
        if (name.length === 0) return;
        playerName = name.substring(0, 32);
        nameModal.style.display = 'none';
        client.sendSetName(playerName);
        // Phase 7: Store name for reconnect
        sessionStorage.setItem('dfcoop_player_name', playerName);
        // Focus the canvas so keyboard input works
        document.getElementById('df-canvas').focus();
    }
    nameOk.addEventListener('click', submitName);
    nameInput.addEventListener('keydown', (e) => {
        if (e.key === 'Enter') submitName();
        e.stopPropagation(); // Don't let game keys fire
    });

    // ---------------------
    // Chat Bar
    // ---------------------
    const chatInput = document.getElementById('chat-input');
    const chatSend = document.getElementById('chat-send');

    function sendChat() {
        const text = (chatInput.value || '').trim();
        if (text.length === 0) return;
        client.send({ type: 'chat', text: text });
        chatInput.value = '';
        chatInput.blur();
    }
    chatSend.addEventListener('click', sendChat);
    chatInput.addEventListener('keydown', (e) => {
        if (e.key === 'Enter') sendChat();
        if (e.key === 'Escape') { chatInput.blur(); }
        e.stopPropagation(); // Don't let game keys fire while typing
    });
    chatInput.addEventListener('focus', () => { state.chatFocused = true; });
    chatInput.addEventListener('blur', () => { state.chatFocused = false; });

    // ---------------------
    // WebSocket Client
    // ---------------------
    const client = new DFCoopClient(`ws://${window.location.hostname}:5000`);

    const statusBar = document.getElementById('status-bar');
    const connectionEl = document.getElementById('connection-status');
    const pauseEl = document.getElementById('pause-indicator');
    const lookInfoEl = document.getElementById('look-info');

    client.onStatusChange = (status) => {
        state.connected = (status === 'Connected');
        if (connectionEl) connectionEl.textContent = status;
        if (statusBar) statusBar.style.borderTopColor = state.connected ? '#0a0' : '#a00';
    };

    // Phase 3: Welcome message with player ID and role
    client.onWelcome = (msg) => {
        state.playerId = msg.player_id;
        state.isHost = msg.is_host;
        state.viewX = msg.view_x || 0;
        state.viewY = msg.view_y || 0;
        state.viewZ = msg.view_z || 0;
        // Phase 7: Store identity for reconnect
        sessionStorage.setItem('dfcoop_player_id', msg.player_id);
        console.log(`Joined as Player ${msg.player_id}${msg.is_host ? ' (Host)' : ''}`);
        // Show name modal if name not yet set
        if (!playerName) {
            nameModal.style.display = 'flex';
            nameInput.focus();
        }
    };

    // Phase 4: Player list update
    client.onPlayerList = (msg) => {
        state.players = msg.players || [];
        menuDisplay.updatePlayerList(state);
    };

    // Full map update
    client.onMapUpdate = (msg) => {
        state.viewX = msg.view_x;
        state.viewY = msg.view_y;
        state.viewZ = msg.view_z;
        state.cursorX = msg.cursor_x;
        state.cursorY = msg.cursor_y;
        state.cursorZ = msg.cursor_z;
        state.width = msg.width || 80;
        state.height = msg.height || 25;
        if (msg.paused !== undefined) state.paused = msg.paused;
        state.tiles = msg.tiles;
        renderer.drawFullFrame(msg.tiles, state.width, state.height);
    };

    // Differential map update
    client.onMapDiff = (msg) => {
        state.viewX = msg.view_x;
        state.viewY = msg.view_y;
        state.viewZ = msg.view_z;
        state.cursorX = msg.cursor_x;
        state.cursorY = msg.cursor_y;
        state.cursorZ = msg.cursor_z;
        if (msg.paused !== undefined) state.paused = msg.paused;
        renderer.applyDiff(msg.changes);
    };

    // UI state update
    client.onUiState = (msg) => {
        state.screen = msg.screen || 'unknown';
        state.mode = msg.mode !== undefined ? msg.mode : -1;
        state.modeName = msg.mode_name || '';
        state.cursorActive = !!msg.cursor_active;
        state.inGame = !!msg.in_game;
        state.inMenu = !!msg.in_menu;
        state.menuOptions = msg.options || [];
        state.menuCursor = msg.cursor || 0;
        state.sidebar = msg.sidebar || null;
        state.textEntry = !!msg.text_entry;
    };

    // Global events (units, items, announcements)
    client.onEvents = (msg) => {
        if (!msg.data) return;
        for (const evt of msg.data) {
            if (evt.type === 'announcement') {
                menuDisplay.addAnnouncement(evt.text);
            }
            // Units and items are rendered on tiles server-side; ignore here
        }
    };

    // Combat reports
    client.onCombatReports = (msg) => {
        if (!msg.reports) return;
        for (const r of msg.reports) {
            menuDisplay.addReport(r.text);
        }
    };

    // Announcements
    client.onAnnouncements = (msg) => {
        if (!msg.announcements) return;
        for (const a of msg.announcements) {
            menuDisplay.addAnnouncement(a.text);
        }
    };

    // Pause status
    client.onPauseStatus = (msg) => {
        if (msg.paused !== undefined) state.paused = msg.paused;
    };

    // Look result (tile inspection) — shown in dedicated element
    client.onLookResult = (msg) => {
        let info = `Tile (${msg.x}, ${msg.y}, ${msg.z})`;
        if (msg.building) info += ` | Building: ${msg.building.name || 'unknown'}`;
        if (msg.units && msg.units.length > 0) {
            info += ` | Units: ${msg.units.map(u => u.name).join(', ')}`;
        }
        if (msg.items && msg.items.length > 0) {
            info += ` | Items: ${msg.items.map(i => i.name).join(', ')}`;
        }
        console.log(info);
        if (lookInfoEl) {
            lookInfoEl.textContent = info;
            lookInfoEl.style.display = 'block';
            clearTimeout(lookInfoEl._timer);
            lookInfoEl._timer = setTimeout(() => { lookInfoEl.style.display = 'none'; }, 5000);
        }
    };

    // Phase 5: Error messages from server
    client.onError = (msg) => {
        const text = msg.message || 'Unknown error';
        console.error('Server error:', text);
        menuDisplay.addAnnouncement(`[Error] ${text}`);
    };

    // Phase 5: Chat messages
    client.onChat = (msg) => {
        const text = msg.text || '';
        const sender = msg.name || 'Anonymous';
        menuDisplay.addAnnouncement(`[Chat] ${sender}: ${text}`);
    };

    // ---------------------
    // Input Handler
    // ---------------------
    const inputHandler = new InputHandler(client, renderer);

    // ---------------------
    // Render / UI Loop
    // ---------------------
    function uiLoop() {
        // Update overlays that need per-frame refresh
        cursorOverlay.draw(renderer, state);
        viewportInfo.update(state);
        menuDisplay.update(state);

        // Pause indicator
        if (pauseEl) {
            pauseEl.textContent = state.paused ? '|| PAUSED' : '> RUNNING';
            pauseEl.style.color = state.paused ? '#ff0' : '#0f0';
        }

        requestAnimationFrame(uiLoop);
    }

    // ---------------------
    // Start
    // ---------------------
    client.connect();
    requestAnimationFrame(uiLoop);
})();