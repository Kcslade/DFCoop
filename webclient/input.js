// input.js - Keyboard/mouse input mapped to DF interface keys
class InputHandler {
    constructor(client, renderer) {
        this.client = client;
        this.renderer = renderer;
        this.setupKeyboard();
        this.setupMouse();
    }

    // Map browser keyboard events to DF interface key name arrays
    // Phase 3: Ctrl+arrows → per-player viewport scroll (view_move)
    browserKeyToDF(e) {
        const keys = [];
        const shift = e.shiftKey;
        const ctrl = e.ctrlKey;
        const alt = e.altKey;

        // Phase 3: Ctrl+arrows for independent viewport scrolling
        if (ctrl && !alt) {
            const step = shift ? 10 : 1;
            switch (e.key) {
                case 'ArrowUp':    this.client.sendViewMove(0, -step, 0); return [];
                case 'ArrowDown':  this.client.sendViewMove(0, step, 0);  return [];
                case 'ArrowLeft':  this.client.sendViewMove(-step, 0, 0); return [];
                case 'ArrowRight': this.client.sendViewMove(step, 0, 0);  return [];
                case '<': this.client.sendViewMove(0, 0, 1);  return [];
                case '>': this.client.sendViewMove(0, 0, -1); return [];
            }
        }

        // Ctrl+letter → CUSTOM_CTRL_X
        if (ctrl && !alt && !shift && e.key.length === 1) {
            const c = e.key.toUpperCase();
            if (c >= 'A' && c <= 'Z') {
                keys.push(`CUSTOM_CTRL_${c}`);
                return keys;
            }
        }

        // Alt+letter → CUSTOM_ALT_X
        if (alt && !ctrl && !shift && e.key.length === 1) {
            const c = e.key.toUpperCase();
            if (c >= 'A' && c <= 'Z') {
                keys.push(`CUSTOM_ALT_${c}`);
                return keys;
            }
        }

        // Shift+letter → CUSTOM_SHIFT_X (uppercase single letter when Shift is held)
        if (shift && !ctrl && !alt && e.key.length === 1 && e.key >= 'A' && e.key <= 'Z') {
            keys.push(`CUSTOM_SHIFT_${e.key}`);
            return keys;
        }

        switch (e.key) {
            // Cursor movement (shared: feeds to DF for all players)
            case 'ArrowUp':    keys.push(shift ? 'CURSOR_UP_FAST' : 'CURSOR_UP'); break;
            case 'ArrowDown':  keys.push(shift ? 'CURSOR_DOWN_FAST' : 'CURSOR_DOWN'); break;
            case 'ArrowLeft':  keys.push(shift ? 'CURSOR_LEFT_FAST' : 'CURSOR_LEFT'); break;
            case 'ArrowRight': keys.push(shift ? 'CURSOR_RIGHT_FAST' : 'CURSOR_RIGHT'); break;

            // Numpad diagonal movement
            case 'Home':       keys.push(shift ? 'CURSOR_UPLEFT_FAST' : 'CURSOR_UPLEFT'); break;
            case 'End':        keys.push(shift ? 'CURSOR_DOWNLEFT_FAST' : 'CURSOR_DOWNLEFT'); break;
            case 'PageUp':     keys.push(shift ? 'CURSOR_UPRIGHT_FAST' : 'CURSOR_UPRIGHT'); break;
            case 'PageDown':   keys.push(shift ? 'CURSOR_DOWNRIGHT_FAST' : 'CURSOR_DOWNRIGHT'); break;

            // Z-level movement
            case '<': keys.push(shift ? 'CURSOR_UP_Z_FAST' : 'CURSOR_UP_Z'); break;
            case '>': keys.push(shift ? 'CURSOR_DOWN_Z_FAST' : 'CURSOR_DOWN_Z'); break;

            // Selection / Navigation
            case 'Enter':     keys.push('SELECT'); break;
            case 'Escape':    keys.push('LEAVESCREEN'); break;
            case 'Tab':       keys.push(shift ? 'SEC_CHANGETAB' : 'CHANGETAB'); break;
            case 'Backspace': keys.push('BACKSPACE'); break;
            case 'Delete':    keys.push('DELETE'); break;

            // Function keys → DF hotkeys
            case 'F1':  keys.push('D_HOTKEY1'); break;
            case 'F2':  keys.push('D_HOTKEY2'); break;
            case 'F3':  keys.push('D_HOTKEY3'); break;
            case 'F4':  keys.push('D_HOTKEY4'); break;
            case 'F5':  keys.push('D_HOTKEY5'); break;
            case 'F6':  keys.push('D_HOTKEY6'); break;
            case 'F7':  keys.push('D_HOTKEY7'); break;
            case 'F8':  keys.push('D_HOTKEY8'); break;
            case 'F9':  keys.push('D_HOTKEY9'); break;
            case 'F10': keys.push('D_HOTKEY10'); break;
            case 'F11': keys.push('D_HOTKEY11'); break;
            case 'F12': keys.push('D_HOTKEY12'); break;

            // Pause/Space — context-aware: text entry sends space char, otherwise toggles pause
            case ' ':
                if (window.appState && window.appState.textEntry) {
                    keys.push('STRING_A032'); // Space character for text input
                } else {
                    this.client.sendPauseToggle();
                    return []; // Handled separately
                }
                break;

            default:
                // Single printable character: sent as-is for STRING_A mapping on server.
                if (e.key.length === 1 && !e.ctrlKey && !e.altKey) {
                    keys.push(e.key);
                }
                break;
        }
        return keys;
    }

    setupKeyboard() {
        document.addEventListener('keydown', (e) => {
            // Don't process game keys while typing in chat or name
            if (window.appState && window.appState.chatFocused) return;
            if (document.activeElement && document.activeElement.id === 'name-input') return;

            // Prevent default browser behavior for game keys
            const suppress = ['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight',
                              'Tab', 'Enter', 'Escape', ' ', 'PageUp', 'PageDown',
                              'Home', 'End', 'Backspace', 'Delete',
                              'F1', 'F2', 'F3', 'F4', 'F5', 'F6',
                              'F7', 'F8', 'F9', 'F10', 'F11', 'F12'];
            if (suppress.includes(e.key) || e.ctrlKey || e.altKey) {
                e.preventDefault();
            }

            const keys = this.browserKeyToDF(e);
            if (keys.length > 0) {
                this.client.sendKeys(keys);
            }
        });
    }

    setupMouse() {
        const canvas = this.renderer ? this.renderer.canvas : document.getElementById('df-canvas');
        if (!canvas) return;

        // Left-click → inspect tile
        canvas.addEventListener('click', (e) => {
            if (!this.renderer) return;
            const rect = canvas.getBoundingClientRect();
            const screenX = Math.floor((e.clientX - rect.left) / this.renderer.tileWidth);
            const screenY = Math.floor((e.clientY - rect.top) / this.renderer.tileHeight);

            if (window.appState) {
                const worldX = window.appState.viewX + screenX;
                const worldY = window.appState.viewY + screenY;
                const worldZ = window.appState.viewZ;

                this.client.send({
                    type: 'look',
                    x: worldX,
                    y: worldY,
                    z: worldZ
                });
            }
        });

        // Right-click → LEAVESCREEN (back/cancel)
        canvas.addEventListener('contextmenu', (e) => {
            e.preventDefault();
            this.client.sendKeys(['LEAVESCREEN']);
        });

        // Scroll wheel → Z-level or menu scroll
        canvas.addEventListener('wheel', (e) => {
            e.preventDefault();
            if (e.ctrlKey) {
                // Ctrl+scroll → viewport Z-level
                const dz = e.deltaY < 0 ? 1 : -1;
                this.client.sendViewMove(0, 0, dz);
            } else if (e.shiftKey) {
                // Shift+scroll → context scroll (secondary menus)
                const key = e.deltaY < 0 ? 'CONTEXT_SCROLL_UP' : 'CONTEXT_SCROLL_DOWN';
                this.client.sendKeys([key]);
            } else {
                // Normal scroll → standard scroll (menu navigation)
                const key = e.deltaY < 0 ? 'STANDARDSCROLL_UP' : 'STANDARDSCROLL_DOWN';
                this.client.sendKeys([key]);
            }
        }, { passive: false });
    }
}
