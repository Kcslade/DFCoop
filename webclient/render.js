class TileRenderer {
    constructor(canvasId) {
        this.canvas = document.getElementById(canvasId);
        this.ctx = this.canvas.getContext('2d');
        
        // Configuration
        this.tileWidth = 10;
        this.tileHeight = 16;
        this.cols = 80;
        this.rows = 25;
        
        // Resize canvas
        this.canvas.width = this.cols * this.tileWidth;
        this.canvas.height = this.rows * this.tileHeight;
        
        // Font setup
        this.ctx.font = `${this.tileHeight}px monospace`;
        this.ctx.textBaseline = 'top';
        
        // Color palette (Standard DF colors 0-15)
        this.colors = [
            '#000000', '#000080', '#008000', '#008080', '#800000', '#800080', '#808000', '#c0c0c0',
            '#808080', '#0000ff', '#00ff00', '#00ffff', '#ff0000', '#ff00ff', '#ffff00', '#ffffff'
        ];
    }

    drawTiles(tiles) {
        // Batch operations could be optimized here, but for now we draw directly
        tiles.forEach(tile => {
            this.drawTile(tile.x, tile.y, tile.type, tile.fg, tile.bg);
        });
    }

    drawTile(x, y, charCode, fg, bg) {
        const px = x * this.tileWidth;
        const py = y * this.tileHeight;

        // Draw background
        this.ctx.fillStyle = this.colors[bg & 15] || '#000';
        this.ctx.fillRect(px, py, this.tileWidth, this.tileHeight);

        // Draw foreground character
        if (charCode > 0 && charCode !== 32) { // 32 is space
            this.ctx.fillStyle = this.colors[fg & 15] || '#ccc';
            const char = String.fromCharCode(charCode);
            this.ctx.fillText(char, px, py);
        }
    }

    clear() {
        this.ctx.fillStyle = '#000';
        this.ctx.fillRect(0, 0, this.canvas.width, this.canvas.height);
    }
}

const renderer = new TileRenderer('df-canvas');
