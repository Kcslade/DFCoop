// menus.js - Screen mode display, sidebar content, announcements panel, and player list
class MenuDisplay {
    constructor() {
        this.menuEl = document.getElementById('menus');
        this.screenNameEl = document.getElementById('screen-name');
        this.menuListEl = document.getElementById('menu-list');
        this.announcementListEl = document.getElementById('announcement-list');
        this.announcementPanel = document.getElementById('announcements-panel');
        this.playerListEl = document.getElementById('player-list');
    }

    update(state) {
        if (!this.menuEl) return;

        // Update screen name with mode from server
        if (this.screenNameEl) {
            let label = state.screen || 'Unknown';
            if (state.inGame && state.modeName) {
                label = state.modeName;
            } else if (state.inGame && state.mode >= 0) {
                label = `Mode ${state.mode}`;
            }
            this.screenNameEl.textContent = label;
        }

        // Phase 5: Render sidebar content from server
        if (this.menuListEl) {
            const sidebar = state.sidebar;
            const opts = state.menuOptions;
            
            if (sidebar && Object.keys(sidebar).length > 0) {
                this.menuEl.style.display = 'block';
                this.menuListEl.innerHTML = '';
                this._renderSidebar(sidebar, state.modeName);
            } else if (opts && opts.length > 0) {
                this.menuEl.style.display = 'block';
                this.menuListEl.innerHTML = '';
                opts.forEach((opt, i) => {
                    const li = document.createElement('li');
                    li.textContent = opt;
                    if (i === state.menuCursor) {
                        li.style.color = '#ffff00';
                        li.style.fontWeight = 'bold';
                    }
                    this.menuListEl.appendChild(li);
                });
            } else {
                if (this.menuEl) this.menuEl.style.display = 'none';
            }
        }
    }

    // Phase 5: Render mode-specific sidebar content
    _renderSidebar(sidebar, modeName) {
        // Building info (QueryBuilding, ViewBuilding)
        if (sidebar.building_name !== undefined) {
            this._addItem(`Building: ${sidebar.building_name}`, '#ff0');
            if (sidebar.constructed === false) {
                this._addItem('(Under Construction)', '#888');
            }
        }

        // Jobs list (QueryBuilding jobs, JobList)
        if (sidebar.jobs && sidebar.jobs.length > 0) {
            this._addItem(`Jobs (${sidebar.jobs.length}):`, '#aaa');
            for (const j of sidebar.jobs) {
                let text = `  Job #${j.id} [type ${j.type}]`;
                if (j.suspended) text += ' (SUSPENDED)';
                if (j.repeat) text += ' (R)';
                this._addItem(text, j.suspended ? '#a00' : '#ccc');
            }
        }

        // Units list (Look, UnitList, ViewUnits)
        if (sidebar.units && sidebar.units.length > 0) {
            this._addItem(`Units (${sidebar.units.length}):`, '#aaa');
            for (const u of sidebar.units) {
                const name = u.name || `Unit #${u.id}`;
                this._addItem(`  ${name}`, '#ccc');
            }
        }

        // Single unit info (ViewUnits)
        if (sidebar.unit_name !== undefined) {
            this._addItem(`Unit: ${sidebar.unit_name}`, '#ff0');
        }
    }

    _addItem(text, color) {
        const li = document.createElement('li');
        li.textContent = text;
        li.style.color = color || '#ccc';
        this.menuListEl.appendChild(li);
    }

    // Phase 4: Update connected players display
    updatePlayerList(state) {
        if (!this.playerListEl) return;
        this.playerListEl.innerHTML = '';
        if (!state.players || state.players.length === 0) return;

        for (const p of state.players) {
            const li = document.createElement('li');
            let text = p.name || `Player ${p.id}`;
            if (p.is_host) text += ' [Host]';
            if (p.id === state.playerId) text += ' (You)';
            li.textContent = text;
            li.style.color = p.is_host ? '#ff0' : '#ccc';
            this.playerListEl.appendChild(li);
        }
    }

    addAnnouncement(text) {
        if (!this.announcementListEl) return;
        const li = document.createElement('li');
        li.textContent = text;
        this.announcementListEl.prepend(li);
        // Show panel when there's content
        if (this.announcementPanel) this.announcementPanel.style.display = 'block';
        // Keep max 50 announcements
        while (this.announcementListEl.children.length > 50) {
            this.announcementListEl.removeChild(this.announcementListEl.lastChild);
        }
    }

    addReport(text) {
        this.addAnnouncement('[Combat] ' + text);
    }
}