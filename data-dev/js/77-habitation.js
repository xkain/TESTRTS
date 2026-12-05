// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
// =====================================================================
// SECTION : HABITATION (pièces, groupes et équipements sur une seule page)
// =====================================================================
// Occupe #divRoomListContainer. Les fiches restent dans les pages Équipements et Groupes, qui ne
// sont plus dans la navigation : #shades et #groups sans fiche ramènent ici (cf. _activateGrpid).
const habitation = {
    q: '', todo: false, empty: false, kind: 'all', open: {}, keepKind: false, arrived: false,

    init() {
        const root = get('divRoomListContainer');
        if (!root || root._habInit) return;
        root._habInit = true;
        root.querySelector('.gen-search-input').addEventListener('input', (e) => { this.q = e.target.value; this.render(); });
        root.addEventListener('click', (e) => this.onClick(e));
        root.addEventListener('keydown', (e) => {
            if ((e.key === 'Enter' || e.key === ' ') && e.target.matches('[role="button"]')) { e.preventDefault(); e.target.click(); }
        });
    },
    // Arrivée par #shades / #groups : la liste à plat de cette nature, sauf au retour d'une fiche
    // ouverte d'ici, où l'on retrouve le filtre qu'on avait.
    arrive(grpid) {
        if (!this.keepKind) this.kind = grpid === 'divSomfyGroups' ? 'group' : 'shade';
        this.keepKind = false;
        this.arrived = true;
    },
    // Filtre lu dans l'adresse (#home/devices), sauf juste après arrive(), qui l'a déjà posé.
    select(slug) {
        if (this.arrived) this.arrived = false;
        else this.kind = { rooms: 'room', groups: 'group', devices: 'shade' }[slug] || 'all';
        this.render();
    },

    model() {
        const shades = somfy.shades || [], groups = somfy.groups || [];
        const rooms = _rooms.filter(r => r.roomId !== 0).slice().sort((a, b) => a.sortOrder - b.sortOrder);
        const known = (id) => rooms.some(r => r.roomId === id);
        const ord = (a, b) => a.sortOrder - b.sortOrder;
        const todo = (s) => typeof shadeSetup !== 'undefined' && shadeSetup.missingSteps(s) > 0;
        const buckets = rooms.map(r => ({ kind: 'room', id: r.roomId, name: r.name, groups: groups.filter(g => g.roomId === r.roomId).sort(ord), shades: shades.filter(s => s.roomId === r.roomId).sort(ord) }));
        const og = groups.filter(g => !known(g.roomId)).sort(ord), os = shades.filter(s => !known(s.roomId)).sort(ord);
        // Groupes sans pièce : souvent des commandes de toute la maison, en tête. Équipements sans
        // pièce : à ranger, en fin.
        if (og.length) buckets.unshift({ kind: 'house', id: 'house', name: tr('DASH_HOUSE_ALL'), groups: og, shades: [] });
        if (os.length) buckets.push({ kind: 'loose', id: 'loose', name: tr('HAB_LOOSE'), groups: [], shades: os });
        const free = { shade: Math.max(0, somfy.maxShades - 2 - shades.length), group: Math.max(0, somfy.maxGroups - 2 - groups.length), room: Math.max(0, somfy.maxRooms - 2 - rooms.length) };
        return { shades, groups, rooms, buckets, todo, free };
    },
    icon(s) { return (somfy.shadeTypes.find(t => t.type === s.shadeType) || { indic: 'svg-indicRoller' }).indic; },
    roomName(id) { const r = _rooms.find(x => x.roomId === id && id !== 0); return r ? r.name : ''; },
    members(g) { return (g.linkedShades || []).map(l => (somfy.shades || []).find(s => s.shadeId === l.shadeId)).filter(Boolean); },
    freeText(m, k) { return m.free[k] ? tr('HAB_FREE').replace('{N}', m.free[k]) : tr('HAB_FULL'); },

    render() {
        const root = get('divRoomListContainer');
        if (!root || !somfy.shades) return;
        this.init();
        routeSyncTab('divSomfyRooms', false);
        const m = this.model(), q = this.q.trim().toLowerCase();
        const sub = [m.rooms.length ? tr('N_ROOMS').replace('{n}', m.rooms.length) : '', tr('N_GROUPS').replace('{n}', m.groups.length), tr('N_DEVICES').replace('{n}', m.shades.length)].filter(Boolean).join(' · ');
        const subIcons = [['svg-navRoom', m.rooms.length, 'SUBTAB_ROOMS'], ['svg-group', m.groups.length, 'SUBTAB_GROUPS'], ['svg-indicShutter', m.shades.length, 'SUBTAB_DEVICES']]
            .filter(([, n], i) => n || i).map(([ic, n, key]) => `<span title="${escAttr(tr(key))}"><svg><use href="#${ic}"></use></svg>${n}</span>`).join('');
        document.querySelectorAll('[data-hab-sub]').forEach(el => { el.innerHTML = subIcons; el.setAttribute('aria-label', sub); });
        root.querySelector('.hab-full').innerHTML = [['shade', 'svg-indicShutter', 'SUBTAB_DEVICES'], ['group', 'svg-group', 'SUBTAB_GROUPS'], ['room', 'svg-navRoom', 'SUBTAB_ROOMS']]
            .filter(([k]) => !m.free[k]).map(([, ic, key]) => `<span><svg><use href="#${ic}"></use></svg>${tr(key)} · ${tr('HAB_COMPLETE')}</span>`).join('');
        const blank = !m.shades.length && !m.groups.length && !m.rooms.length;
        root.classList.toggle('is-blank', blank);
        if (blank) {
            root.querySelector('.hab-list').innerHTML = `<div class="hab-blank"><span class="hab-blank-icon"><svg><use href="#svg-indicShutter"></use></svg></span>
                <b>${tr('EMPTY_DEVICE_TITLE')}</b><span>${tr('EMPTY_DEVICE_DESC')}</span>
                <button type="button" class="gen-btn gen-btn-primary" data-new="shade"><svg><use href="#svg-add"></use></svg><span>${tr('BT_ADD_DEVICE')}</span></button>
                <span role="button" tabindex="0" class="hab-link" data-new="room">${tr('HAB_BLANK_ROOMS')}</span></div>`;
            return;
        }
        this.renderFilters(root, m);
        const match = (t) => !q || (t || '').toLowerCase().includes(q);
        const hitShade = (s) => match(s.name) || match(tr(somfy.shadeTypeKey(s.shadeType) || '')) || match(String(s.remoteAddress)) || match(this.roomName(s.roomId));
        const hitGroup = (g) => match(g.name) || somfy.groupMemberNames(g).some(match) || match(String(g.remoteAddress));
        const list = root.querySelector('.hab-list');
        const nomatch = `<div class="cfg-nomatch"><b>${tr('LIST_NOMATCH_TITLE')}</b><span>${tr('LIST_NOMATCH_DESC')}</span></div>`;
        const plain = !q && !this.todo && !this.empty;
        const add = (kind) => {
            const [cat, icon, key] = { room: ['piece', 'svg-navRoom', 'BT_ADD_ROOM'], group: ['groupe', 'svg-group', 'BT_ADD_GROUP'], shade: ['equipement', 'svg-indicShutter', 'BT_ADD_DEVICE'] }[kind];
            return `<div class="hab-adds-btn" role="button" tabindex="0" data-new="${kind}" style="--c: var(--cat-${cat})"${m.free[kind] ? '' : ' aria-disabled="true"'}><svg><use href="#${icon}"></use></svg><span>${tr(key)}</span></div>`;
        };
        // Filtre de nature : l'équivalent des anciennes pages dédiées, à plat et de A à Z.
        if (this.kind !== 'all') {
            const az = (a, b) => (a.name || '').localeCompare(b.name || '', undefined, { sensitivity: 'base', numeric: true });
            let rows = '';
            if (this.kind === 'room') rows = m.rooms.filter(r => match(r.name)).sort(az).map(r => this.roomRow(r, m)).join('');
            else if (this.kind === 'group') rows = m.groups.filter(hitGroup).sort(az).map(g => this.groupRow(g, -1)).join('');
            else rows = m.shades.filter(s => hitShade(s) && (!this.todo || m.todo(s))).sort(az).map(s => this.shadeRow(s, -1, m)).join('');
            list.innerHTML = `${plain ? `<div class="hab-adds">${add(this.kind)}</div>` : ''}<div class="hab-rows">${rows || nomatch}</div>`;
            return;
        }
        const sections = m.buckets.map(b => {
            const hit = q && match(b.name);
            let shades = b.shades, groups = b.groups;
            if (this.todo) { shades = shades.filter(m.todo); groups = []; if (!shades.length) return ''; }
            if (this.empty && (b.kind !== 'room' || shades.length || groups.length)) return '';
            if (q && !hit) { shades = shades.filter(hitShade); groups = groups.filter(hitGroup); if (!shades.length && !groups.length) return ''; }
            return this.section(b, shades, groups, m, !plain);
        }).join('');
        const adds = !plain ? '' : `<div class="hab-adds"><div class="hab-adds-row">${add('room')}${add('group')}${add('shade')}</div></div>`;
        list.innerHTML = adds + (sections || nomatch);
    },
    renderFilters(root, m) {
        const nTodo = m.shades.filter(m.todo).length, nEmpty = m.rooms.filter(r => !m.shades.some(s => s.roomId === r.roomId) && !m.groups.some(g => g.roomId === r.roomId)).length;
        if (!nTodo) this.todo = false;
        if (!nEmpty) this.empty = false;
        const chip = (attr, on, label, n, cls = '') => `<button type="button" class="gen-filter${cls}${on ? ' on' : ''}" ${attr}><i class="gen-filter-dot"></i>${label}${n == null ? '' : `<span class="gen-filter-n">${n}</span>`}</button>`;
        const kinds = [['room', 'svg-navRoom', 'piece', 'SUBTAB_ROOMS', m.rooms.length], ['group', 'svg-group', 'groupe', 'SUBTAB_GROUPS', m.groups.length], ['shade', 'svg-indicShutter', 'equipement', 'SUBTAB_DEVICES', m.shades.length]]
            .map(([k, ic, cat, key, n]) => `<button type="button" class="hab-kind${this.kind === k ? ' on' : ''}" style="--c: var(--cat-${cat})" data-kind="${k}" aria-pressed="${this.kind === k}" aria-label="${escAttr(tr(key))} (${n})" title="${escAttr(tr(key))}"><svg><use href="#${ic}"></use></svg><b>${n}</b></button>`).join('');
        const anyOpen = m.buckets.some(b => this.open[b.id] === true);
        root.querySelector('.hab-filters').innerHTML = chip('data-filter="all"', this.kind === 'all' && !this.todo && !this.empty, tr('DASH_ALL'))
            + `<span class="hab-kinds" role="group">${kinds}</span>`
            + (nTodo && this.kind !== 'room' && this.kind !== 'group' ? chip('data-filter="todo"', this.todo, tr('LIST_FILTER_TODO'), nTodo, ' is-warn') : '')
            + (nEmpty && this.kind === 'all' ? chip('data-filter="empty"', this.empty, tr('LIST_FILTER_EMPTY'), nEmpty) : '')
            + (this.kind === 'all' && m.rooms.length ? `<span role="button" tabindex="0" class="hab-link" data-unfold="${anyOpen ? 0 : 1}">${tr(anyOpen ? 'HAB_FOLD_ALL' : 'HAB_UNFOLD_ALL')}</span>` : '');
    },

    // ---------- Lignes ----------
    node(kind, id, name, icon, meta, opts = {}) {
        return `<div class="hab-node${meta ? '' : ' is-single'}" role="button" tabindex="0" data-kind="${kind}" data-open="${kind}:${id}"${opts.attr || ''}>
            <span class="hab-node-icon"${opts.cat ? ` style="--c: var(--cat-${opts.cat})"` : ''}><svg><use href="#${icon}"></use></svg>${opts.dot ? '<i class="hab-dot"></i>' : ''}</span>
            <span class="hab-node-text"><b>${escHtml(name)}</b>${meta ? `<small${opts.pills ? ' class="is-pills"' : ''}>${meta}</small>` : ''}</span>
            <svg class="hab-node-go"><use href="#svg-arrowRight"></use></svg></div>`;
    },
    // La pièce n'est dite que là où aucune section ne la dit (sec = -1 : liste à plat).
    shadeRow(s, sec, m) {
        const todo = m.todo(s);
        const where = sec === s.roomId ? '' : this.roomName(s.roomId) ? escHtml(this.roomName(s.roomId)) : sec === -1 ? tr('HAB_LOOSE_ONE') : '';
        return this.node('shade', s.shadeId, s.name, this.icon(s), [where, todo ? `<em class="hab-todo">${tr('LIST_FILTER_TODO')}</em>` : ''].filter(Boolean).join(' · '), { dot: todo });
    },
    // Un groupe nomme ce qu'il commande, en pastilles : toucher l'une montre l'équipement.
    groupRow(g, sec) {
        const ms = this.members(g);
        const where = sec === -1 ? `<span class="hab-gp-text">${escHtml(this.roomName(g.roomId) || tr('DASH_HOUSE_ALL'))} ·</span>` : '';
        const pills = !ms.length
            ? `<span class="hab-gp-text">${tr('HAB_COMMANDS_NONE')}</span><span class="dord-badge hab-gpill is-more" role="button" tabindex="0" data-members="${g.groupId}"><svg><use href="#svg-add"></use></svg><span>${tr('HAB_CHOOSE_MEMBERS')}</span></span>`
            : `<span class="hab-gp-text">${tr('HAB_COMMANDS')}</span>${ms.slice(0, 6).map(s => `<span class="dord-badge hab-gpill" role="button" tabindex="0" data-find="${s.shadeId}" data-from="${g.groupId}"><svg><use href="#${this.icon(s)}"></use></svg><span>${escHtml(s.name)}</span></span>`).join('')}${ms.length > 6 ? `<span class="dord-badge hab-gpill is-more" role="button" tabindex="0" data-open="group:${g.groupId}"><span>+${ms.length - 6}</span></span>` : ''}`;
        return this.node('group', g.groupId, g.name, 'svg-group', where + pills, { pills: true, cat: 'groupe' });
    },
    roomRow(r, m) {
        const meta = tr('LIST_ROOM_STATS').replace('{S}', m.shades.filter(s => s.roomId === r.roomId).length).replace('{G}', m.groups.filter(g => g.roomId === r.roomId).length);
        return this.node('room', r.roomId, r.name, 'svg-navRoom', meta, { cat: 'piece', attr: ` data-arrange="${r.roomId}"` }).replace(` data-open="room:${r.roomId}"`, '');
    },
    slot({ kinds, label = tr('HAB_ADD_HERE'), room = 0, arrange = 0, m }) {
        const off = (k) => m.free[k] ? '' : ' aria-disabled="true"';
        const head = `<span class="hab-node-icon"><svg><use href="#svg-add"></use></svg></span><span class="hab-node-text"><b>${label}</b>${kinds.length === 1 ? `<small>${this.freeText(m, kinds[0])}</small>` : ''}</span>`;
        if (kinds.length === 1) return `<div class="hab-node hab-slot" role="button" tabindex="0" data-new="${kinds[0]}" data-room="${room}"${off(kinds[0])}>${head}</div>`;
        return `<div class="overlayHeader-dropdown-container hab-slot-wrap"><div class="hab-node hab-slot" role="button" tabindex="0" data-menu="1">${head}</div>
            <div class="overlayHeader-dropdown-menu">
                <div class="dropdown-item" data-new="shade" data-room="${room}"${off('shade')}><svg><use href="#svg-indicShutter"></use></svg>${tr('BT_ADD_DEVICE')}<small>${this.freeText(m, 'shade')}</small></div>
                <div class="dropdown-item" data-new="group" data-room="${room}"${off('group')}><svg><use href="#svg-group"></use></svg>${tr('BT_ADD_GROUP')}<small>${this.freeText(m, 'group')}</small></div>
                ${arrange ? `<div class="dropdown-item" data-arrange="${arrange}"><svg><use href="#svg-list"></use></svg>${tr('HAB_ARRANGE_HERE')}</div>` : ''}
            </div></div>`;
    },
    section(b, shades, groups, m, forceOpen) {
        const open = forceOpen || this.open[b.id] === true;
        const isRoom = b.kind === 'room';
        const count = (b.kind === 'house' ? tr('N_GROUPS').replace('{n}', b.groups.length) + ' · ' + tr('HAB_HOUSE_SUB')
            : b.kind === 'loose' ? tr('N_DEVICES').replace('{n}', b.shades.length) + ' · ' + tr('HAB_LOOSE_SUB')
            : [b.groups.length ? tr('N_GROUPS').replace('{n}', b.groups.length) : '', b.shades.length ? tr('N_DEVICES').replace('{n}', b.shades.length) : ''].filter(Boolean).join(' · ') || tr('HAB_ROOM_EMPTY'));
        const nTodo = b.shades.filter(m.todo).length;
        const menu = isRoom ? `<div class="overlayHeader-dropdown-container hab-more"><button type="button" class="hab-icon-btn" data-menu="1" title="${escAttr(tr('OPTION'))}"><svg><use href="#svg-menuVertical"></use></svg></button>
            <div class="overlayHeader-dropdown-menu"><div class="dropdown-item" data-arrange="${b.id}"><svg><use href="#svg-list"></use></svg>${tr('HAB_ARRANGE')}</div>
            <div class="dropdown-item is-danger" data-delroom="${b.id}"><svg><use href="#svg-trash"></use></svg>${tr('BT_DELETE_ROOM')}</div></div></div>` : '';
        const items = [...b.groups.map(() => ['groupe', 'svg-group']), ...b.shades.map(s => ['equipement', this.icon(s)])];
        const peek = open ? '' : `<span class="hab-peek">${items.slice(0, 3).map(([cat, ic]) => `<span style="--c: var(--cat-${cat})"><svg><use href="#${ic}"></use></svg></span>`).join('')}${items.length > 3 ? `<i class="cfg-tile-count">+${items.length - 3}</i>` : ''}</span>`;
        const head = `<header class="hab-room-head" data-fold="${b.id}">
            <svg class="hab-chev"><use href="#svg-arrowDown"></use></svg>
            <span class="hab-room-icon" style="--c: var(--cat-${b.kind === 'loose' ? 'equipement' : 'piece'})"><svg><use href="#${b.kind === 'loose' ? 'svg-indicShutter' : 'svg-navRoom'}"></use></svg></span>
            <span class="hab-room-title"><span class="hab-room-name">${escHtml(b.name)}</span>${isRoom ? `<button type="button" class="hab-icon-btn hab-pen" data-arrange="${b.id}" title="${escAttr(tr('ROOM_TITLE_EDIT'))}"><svg><use href="#svg-edit"></use></svg></button>` : ''}
            <small>${count}${nTodo ? ` · <em class="hab-todo">${tr('HAB_TODO_SHORT').replace('{N}', nTodo)}</em>` : ''}</small></span>
            ${peek}${menu}</header>`;
        if (!open) return `<section class="hab-room is-closed">${head}</section>`;
        const slot = forceOpen ? '' : b.kind === 'house' ? this.slot({ kinds: ['group'], label: tr('BT_ADD_GROUP'), m })
            : b.kind === 'loose' ? this.slot({ kinds: ['shade'], label: tr('BT_ADD_DEVICE'), m })
            : this.slot({ kinds: ['shade', 'group'], room: b.id, arrange: b.id, m });
        const sec = isRoom ? b.id : 0;
        return `<section class="hab-room">${head}<div class="hab-rows is-tree">${groups.map(g => this.groupRow(g, sec)).join('')}${shades.map(s => this.shadeRow(s, sec, m)).join('')}${slot}</div></section>`;
    },

    // ---------- Actions ----------
    onClick(e) {
        const t = e.target, closeMenu = (el) => el.closest('.overlayHeader-dropdown-menu')?.classList.remove('show');
        const menu = t.closest('[data-menu]');
        if (menu) { e.stopPropagation(); return somfy.toggleTileMenu(menu); }
        const find = t.closest('[data-find]');
        if (find) return this.findShade(+find.dataset.find, +find.dataset.from);
        const nw = t.closest('[data-new]');
        if (nw) {
            if (nw.getAttribute('aria-disabled') === 'true') return;
            closeMenu(nw);
            const room = parseInt(nw.dataset.room || '0', 10);
            return ({ shade: () => shadeSetup.open({ roomId: room }), group: () => groupSetup.open({ roomId: room }), room: () => somfy.openEditRoom() })[nw.dataset.new]();
        }
        const arr = t.closest('[data-arrange]');
        if (arr) { closeMenu(arr); return somfy.openEditRoom(parseInt(arr.dataset.arrange, 10)); }
        const del = t.closest('[data-delroom]');
        if (del) { closeMenu(del); return somfy.deleteRoom(parseInt(del.dataset.delroom, 10)); }
        const mem = t.closest('[data-members]');
        if (mem) { this.keepKind = true; return activateGrpid('divSomfyGroups', { editor: parseInt(mem.dataset.members, 10), tab: 'devices' }); }
        const op = t.closest('[data-open]');
        if (op) {
            const [k, id] = op.dataset.open.split(':');
            this.keepKind = true;
            return activateGrpid(k === 'shade' ? 'divSomfyMotors' : 'divSomfyGroups', { editor: parseInt(id, 10) });
        }
        if (t.closest('.hab-more')) return;
        const kd = t.closest('[data-kind].hab-kind');
        if (kd) { this.kind = this.kind === kd.dataset.kind ? 'all' : kd.dataset.kind; this.todo = this.todo && this.kind !== 'room' && this.kind !== 'group'; this.empty = false; return this.render(); }
        const f = t.closest('[data-filter]');
        if (f) {
            const k = f.dataset.filter;
            if (k === 'all') { this.kind = 'all'; this.todo = false; this.empty = false; }
            else this[k] = !this[k];
            return this.render();
        }
        const un = t.closest('[data-unfold]');
        if (un) { this.model().buckets.forEach(b => { this.open[b.id] = un.dataset.unfold === '1'; }); return this.render(); }
        const fold = t.closest('[data-fold]');
        if (fold) { const id = fold.dataset.fold; this.open[id] = !(this.open[id] === true); return this.render(); }
    },
    // Montrer un équipement depuis la pastille d'un groupe : déplier sa pièce, l'amener à l'écran et le
    // faire clignoter ; s'il a fallu défiler, une pastille flottante ramène au groupe.
    findShade(sid, gid) {
        const s = (somfy.shades || []).find(x => x.shadeId === sid);
        if (!s) return;
        const sel = `#divRoomListContainer .hab-list .hab-node[data-open="shade:${sid}"]`;
        let row = document.querySelector(sel);
        if (!row) {
            this.open[_rooms.some(r => r.roomId === s.roomId && r.roomId !== 0) ? s.roomId : 'loose'] = true;
            this.q = ''; this.todo = false; this.empty = false; this.kind = 'all';
            const inp = document.querySelector('#divRoomListContainer .gen-search-input');
            if (inp) inp.value = '';
            this.render();
            row = document.querySelector(sel);
        }
        if (!row) return;
        document.querySelectorAll(`#divRoomListContainer .hab-gpill[data-find="${sid}"][data-from="${gid}"]`).forEach(p => this.flash(p));
        if (!this.visible(row)) {
            this.bringIn(row);
            this.backChip(gid);
        }
        this.flash(row);
    },
    visible(el) { const b = el.getBoundingClientRect(); return b.top >= 70 && b.bottom <= innerHeight - 20; },
    bringIn(el) {
        el.scrollIntoView({ block: 'center', behavior: 'smooth' });
        setTimeout(() => { if (!this.visible(el)) el.scrollIntoView({ block: 'center' }); }, 700);
    },
    flash(el) {
        el.classList.remove('is-flash');
        void el.offsetWidth;
        el.classList.add('is-flash');
        setTimeout(() => el.classList.remove('is-flash'), 2200);
    },
    backChip(gid) {
        document.querySelector('.hab-back')?.remove();
        const g = (somfy.groups || []).find(x => x.groupId === gid);
        const c = document.createElement('button');
        c.type = 'button';
        c.className = 'hab-back';
        c.innerHTML = `<svg><use href="#svg-arrowDown"></use></svg><span>${escHtml(tr('HAB_BACK_TO').replace('{NAME}', g ? g.name : ''))}</span>`;
        c.onclick = () => {
            c.remove();
            const row = document.querySelector(`#divRoomListContainer .hab-node[data-open="group:${gid}"]`);
            if (row) { this.bringIn(row); this.flash(row); }
        };
        get('divContainer').appendChild(c);
        setTimeout(() => c.remove(), 8000);
    }
};
ROUTE_TABS.divSomfyRooms = {
    editor: false,
    select: (slug) => habitation.select(slug),
    slug: () => ({ room: 'rooms', group: 'groups', shade: 'devices' })[habitation.kind] || ''
};
