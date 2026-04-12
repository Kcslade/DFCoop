// viewport.js - Viewport state display
class ViewportInfo {
    constructor() {
        this.el = document.getElementById('viewport-info');
    }

    update(state) {
        if (!this.el) return;
        const parts = [];
        // Phase 3 fix: correct Z-level display (was adding viewZ + cursorZ)
        parts.push(`Z:${state.cursorZ >= 0 ? state.cursorZ : state.viewZ}`);
        if (state.cursorX >= 0) {
            parts.push(`Cursor:(${state.cursorX},${state.cursorY},${state.cursorZ})`);
        }
        parts.push(`View:(${state.viewX},${state.viewY})`);
        // Phase 3/4: Show mode and role
        if (state.modeName) {
            parts.push(state.modeName);
        }
        if (state.isHost) {
            parts.push('[HOST]');
        }
        if (state.playerId >= 0) {
            parts.push(`P${state.playerId}`);
        }
        this.el.textContent = parts.join(' | ');
    }
}