// ws_client.js - WebSocket client with full message dispatch
class DFCoopClient {
    constructor(url) {
        this.url = url;
        this.ws = null;
        this.isConnected = false;
        // Phase 5: Reconnect state
        this._reconnectAttempts = 0;
        this._maxReconnectDelay = 30000; // 30s max
        this._pendingName = null; // Name to re-send on reconnect

        // Callbacks for all server message types
        this.onMapUpdate = null;      // Full tile update
        this.onMapDiff = null;        // Differential tile update
        this.onUiState = null;        // UI state (screen, mode, menu)
        this.onEvents = null;         // Global events (units, items, announcements)
        this.onCombatReports = null;  // Combat reports
        this.onAnnouncements = null;  // Game announcements
        this.onPauseStatus = null;    // Pause state change
        this.onLookResult = null;     // Tile inspection result
        this.onSkills = null;         // Unit skills response
        this.onStatusChange = null;   // Connection status
        // Phase 3/4 callbacks
        this.onWelcome = null;        // Welcome message with player ID
        this.onPlayerList = null;     // Connected players list
        // Phase 5 callbacks
        this.onError = null;          // Server error messages
        this.onChat = null;           // Chat messages
    }

    connect() {
        if (this.ws && (this.ws.readyState === WebSocket.CONNECTING || this.ws.readyState === WebSocket.OPEN)) {
            return;
        }

        console.log(`Connecting to ${this.url}...`);
        this.ws = new WebSocket(this.url);

        this.ws.onopen = () => {
            console.log('Connected to DF Co-Op Server');
            this.isConnected = true;
            this._reconnectAttempts = 0;
            if (this.onStatusChange) this.onStatusChange('Connected');
            // Phase 7: Send reconnect identity if we have one
            const prevId = sessionStorage.getItem('dfcoop_player_id');
            const prevName = sessionStorage.getItem('dfcoop_player_name');
            if (prevId !== null) {
                this.send({ type: 'reconnect', prev_player_id: parseInt(prevId, 10), name: prevName || '' });
            }
            // Phase 5: Re-send player name on reconnect
            else if (this._pendingName) {
                this.sendSetName(this._pendingName);
            }
        };

        this.ws.onclose = () => {
            console.log('Disconnected from server');
            this.isConnected = false;
            if (this.onStatusChange) this.onStatusChange('Disconnected');
            // Phase 5: Exponential backoff reconnect
            const delay = Math.min(1000 * Math.pow(2, this._reconnectAttempts), this._maxReconnectDelay);
            this._reconnectAttempts++;
            console.log(`Reconnecting in ${delay}ms (attempt ${this._reconnectAttempts})...`);
            setTimeout(() => this.connect(), delay);
        };

        this.ws.onerror = (err) => {
            console.error('WebSocket error:', err);
            if (this.onStatusChange) this.onStatusChange('Error');
        };

        this.ws.onmessage = (event) => {
            try {
                const msg = JSON.parse(event.data);
                this.dispatch(msg);
            } catch (e) {
                console.error('Failed to parse message:', e);
            }
        };
    }

    dispatch(msg) {
        switch (msg.type) {
            case 'map_update':
                if (this.onMapUpdate) this.onMapUpdate(msg);
                break;
            case 'map_diff':
                if (this.onMapDiff) this.onMapDiff(msg);
                break;
            case 'ui_state':
                if (this.onUiState) this.onUiState(msg);
                break;
            case 'events':
                if (this.onEvents) this.onEvents(msg);
                break;
            case 'combat_reports':
                if (this.onCombatReports) this.onCombatReports(msg);
                break;
            case 'announcements':
                if (this.onAnnouncements) this.onAnnouncements(msg);
                break;
            case 'pause_status':
                if (this.onPauseStatus) this.onPauseStatus(msg);
                break;
            case 'look_result':
                if (this.onLookResult) this.onLookResult(msg);
                break;
            case 'skills':
                if (this.onSkills) this.onSkills(msg);
                break;
            // Phase 3/4 message types
            case 'welcome':
                if (this.onWelcome) this.onWelcome(msg);
                break;
            case 'player_list':
                if (this.onPlayerList) this.onPlayerList(msg);
                break;
            case 'error':
                if (this.onError) this.onError(msg);
                break;
            case 'chat':
                if (this.onChat) this.onChat(msg);
                break;
            default:
                console.warn('Unknown message type:', msg.type);
        }
    }

    send(obj) {
        if (this.isConnected && this.ws) {
            this.ws.send(JSON.stringify(obj));
        }
    }

    sendKeys(keys) {
        this.send({ type: 'input', keys: keys });
    }

    sendPauseToggle() {
        this.send({ type: 'pause_toggle' });
    }

    // Phase 3: Send viewport scroll (independent of DF cursor)
    sendViewMove(dx, dy, dz) {
        this.send({ type: 'view_move', dx: dx, dy: dy, dz: dz });
    }

    // Phase 4: Set player display name
    sendSetName(name) {
        this._pendingName = name; // Remember for reconnect
        this.send({ type: 'set_name', name: name });
    }
}
