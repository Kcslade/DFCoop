class DFCoopClient {
    constructor(url) {
        this.url = url;
        this.ws = null;
        this.isConnected = false;
        
        // Callbacks
        this.onMapUpdate = null;
        this.onUiState = null;
        this.onEvent = null;
        this.onStatusChange = null;
    }

    connect() {
        console.log(`Connecting to ${this.url}...`);
        this.ws = new WebSocket(this.url);

        this.ws.onopen = () => {
            console.log("Connected to DF Co-Op Server");
            this.isConnected = true;
            if (this.onStatusChange) this.onStatusChange("Connected");
        };

        this.ws.onclose = () => {
            console.log("Disconnected from server");
            this.isConnected = false;
            if (this.onStatusChange) this.onStatusChange("Disconnected");
            
            // Auto-reconnect after 3 seconds
            setTimeout(() => this.connect(), 3000);
        };

        this.ws.onerror = (err) => {
            console.error("WebSocket error:", err);
            if (this.onStatusChange) this.onStatusChange("Error");
        };

        this.ws.onmessage = (event) => {
            try {
                const msg = JSON.parse(event.data);
                this.handleMessage(msg);
            } catch (e) {
                console.error("Failed to parse message:", event.data, e);
            }
        };
    }

    handleMessage(msg) {
        switch (msg.type) {
            case "map_update":
                if (this.onMapUpdate) this.onMapUpdate(msg.tiles);
                break;
            case "ui_state":
                if (this.onUiState) this.onUiState(msg);
                break;
            case "event":
                if (this.onEvent) this.onEvent(msg);
                break;
            default:
                console.warn("Unknown message type:", msg.type);
        }
    }

    sendInput(inputObj) {
        if (this.isConnected && this.ws) {
            this.ws.send(JSON.stringify(inputObj));
        }
    }
}

// Global instance
const client = new DFCoopClient(`ws://${window.location.hostname}:5000/coop`);
