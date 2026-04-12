// cursor.js - Cursor overlay rendering with multi-player presence
class CursorOverlay {
    constructor() {
        this.blinkOn = true;
        this.blinkInterval = setInterval(() => { this.blinkOn = !this.blinkOn; }, 500);
        // Track last drawn crosshair position to restore tiles
        this._lastSx = -1;
        this._lastSy = -1;
        // Track last drawn other-player positions
        this._lastOtherPositions = [];

        // Distinct cursor colors for other players (up to 8, then cycles)
        this.playerColors = [
            '#00ffff', // cyan
            '#ff00ff', // magenta
            '#00ff00', // green
            '#ff8800', // orange
            '#ff4444', // red
            '#8888ff', // blue
            '#ffff00', // yellow (used for self, but fallback)
            '#ff88ff'  // pink
        ];
    }

    draw(renderer, state) {
        // Restore previously drawn other-player cursors
        this._restoreOtherCursors(renderer, state);

        // Restore previously drawn own crosshair tiles from buffer
        if (this._lastSx >= 0 || this._lastSy >= 0) {
            this._restoreCrosshair(renderer, this._lastSx, this._lastSy, state);
            this._lastSx = -1;
            this._lastSy = -1;
        }

        // Draw other players' cursors FIRST (under own cursor)
        this._drawOtherPlayers(renderer, state);

        if (state.cursorX < 0 || state.cursorY < 0) return;

        // Screen-space cursor position
        const sx = state.cursorX - state.viewX;
        const sy = state.cursorY - state.viewY;

        if (sx < 0 || sx >= state.width || sy < 0 || sy >= state.height) return;

        const px = sx * renderer.tileWidth;
        const py = sy * renderer.tileHeight;
        const ctx = renderer.ctx;

        // Draw subtle crosshair
        ctx.fillStyle = 'rgba(255, 255, 0, 0.15)';
        ctx.fillRect(px, 0, renderer.tileWidth, renderer.canvas.height); // vertical
        ctx.fillRect(0, py, renderer.canvas.width, renderer.tileHeight); // horizontal

        if (this.blinkOn) {
            // Draw a highlight box around the cursor tile
            ctx.strokeStyle = '#ffff00';
            ctx.lineWidth = 2;
            ctx.strokeRect(px + 1, py + 1, renderer.tileWidth - 2, renderer.tileHeight - 2);
        }

        this._lastSx = sx;
        this._lastSy = sy;
    }

    // Draw other connected players' cursors on the same Z-level
    _drawOtherPlayers(renderer, state) {
        this._lastOtherPositions = [];
        if (!state.players || state.players.length === 0) return;

        const ctx = renderer.ctx;
        let colorIdx = 0;

        for (const p of state.players) {
            // Skip self
            if (p.id === state.playerId) continue;

            // Only show cursors on the same Z-level
            const pCursorZ = p.cursor_z !== undefined ? p.cursor_z : -1;
            const pViewZ = p.view_z !== undefined ? p.view_z : -1;
            const pz = pCursorZ >= 0 ? pCursorZ : pViewZ;
            if (pz !== state.viewZ) { colorIdx++; continue; }

            // Determine screen position from cursor or viewport center
            let worldX, worldY;
            if (p.cursor_x !== undefined && p.cursor_x >= 0) {
                worldX = p.cursor_x;
                worldY = p.cursor_y;
            } else {
                // No active cursor — show at viewport center
                worldX = (p.view_x || 0) + Math.floor(state.width / 2);
                worldY = (p.view_y || 0) + Math.floor(state.height / 2);
            }

            const sx = worldX - state.viewX;
            const sy = worldY - state.viewY;

            if (sx < 0 || sx >= state.width || sy < 0 || sy >= state.height) {
                colorIdx++;
                continue;
            }

            const color = this.playerColors[colorIdx % this.playerColors.length];
            const px = sx * renderer.tileWidth;
            const py = sy * renderer.tileHeight;

            // Draw a colored diamond/marker at the player's position
            ctx.fillStyle = color.replace(')', ', 0.35)').replace('rgb', 'rgba').replace('#', '');
            // Use a simple colored rect overlay
            const rgba = this._hexToRgba(color, 0.3);
            ctx.fillStyle = rgba;
            ctx.fillRect(px, py, renderer.tileWidth, renderer.tileHeight);

            // Draw border
            ctx.strokeStyle = color;
            ctx.lineWidth = 1;
            ctx.strokeRect(px + 0.5, py + 0.5, renderer.tileWidth - 1, renderer.tileHeight - 1);

            // Draw name label above cursor
            const name = p.name || `P${p.id}`;
            ctx.font = '9px monospace';
            ctx.fillStyle = color;
            const labelY = py - 3;
            if (labelY > 0) {
                ctx.fillText(name, px, labelY);
            } else {
                ctx.fillText(name, px, py + renderer.tileHeight + 9);
            }

            this._lastOtherPositions.push({ sx, sy });
            colorIdx++;
        }
    }

    _hexToRgba(hex, alpha) {
        const r = parseInt(hex.slice(1, 3), 16);
        const g = parseInt(hex.slice(3, 5), 16);
        const b = parseInt(hex.slice(5, 7), 16);
        return `rgba(${r},${g},${b},${alpha})`;
    }

    // Restore tiles under other players' previous positions
    _restoreOtherCursors(renderer, state) {
        const buf = renderer.tileBuffer;
        if (!buf || buf.length === 0) return;
        const cols = renderer.cols;

        for (const pos of this._lastOtherPositions) {
            const { sx, sy } = pos;
            if (sx >= 0 && sx < cols && sy >= 0 && sy < renderer.rows) {
                const idx = sy * cols + sx;
                renderer.drawTile(sx, sy, buf[idx * 3], buf[idx * 3 + 1], buf[idx * 3 + 2]);
            }
        }
        this._lastOtherPositions = [];
    }

    // Redraw tiles along old crosshair from tileBuffer
    _restoreCrosshair(renderer, sx, sy, state) {
        const cols = renderer.cols;
        const rows = renderer.rows;
        const buf = renderer.tileBuffer;
        if (!buf || buf.length === 0) return;

        // Restore vertical column
        if (sx >= 0 && sx < cols) {
            for (let row = 0; row < rows; row++) {
                const idx = row * cols + sx;
                renderer.drawTile(sx, row, buf[idx * 3], buf[idx * 3 + 1], buf[idx * 3 + 2]);
            }
        }
        // Restore horizontal row
        if (sy >= 0 && sy < rows) {
            for (let col = 0; col < cols; col++) {
                const idx = sy * cols + col;
                renderer.drawTile(col, sy, buf[idx * 3], buf[idx * 3 + 1], buf[idx * 3 + 2]);
            }
        }
    }

    destroy() {
        clearInterval(this.blinkInterval);
    }
}