// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
var socket;
var tConnect = null;
var sockIsOpen = false;
var connecting = false;
var connects = 0;
var connectFailed = 0;
var sockLastRx = 0, sockPingAt = 0, sockPongOk = false, sockWatch = null;
function checkSocket() {
    if (!socket || socket.readyState !== WebSocket.OPEN) return;
    const now = Date.now();
    if (sockPingAt) {
        if (now - sockPingAt < 10000) return;
        sockPingAt = 0;
        if (sockPongOk) dropSocket();
        return;
    }
    if (now - sockLastRx >= 20000) { sockPingAt = now; socket.send('ping'); }
}
function dropSocket() {
    const s = socket, onclose = s.onclose;
    s.onclose = null;
    s.onmessage = null;
    try { s.close(); } catch (e) { }
    if (onclose) onclose({ wasClean: false, code: 1006, reason: 'timeout' });
}
async function initSockets() {
    if (!sockWatch) sockWatch = setInterval(checkSocket, 5000);
    if (connecting) return;
    if (socket && (socket.readyState === WebSocket.OPEN || socket.readyState === WebSocket.CONNECTING)) return;
    logger.debug('Connecting to socket...');
    connecting = true;
    if (tConnect) clearTimeout(tConnect);
    tConnect = null;
    // A wait already shown (restart, end of update) keeps its text and steps until the device is
    // back; a connection lost after load only gets the banner.
    if (!document.querySelector('.socket-wait') && !document.body.classList.contains('is-offline'))
        ui.waitMessage(get('divContainer'), 'WAIT_MSG_CONNECTING').classList.add('socket-wait');
    let host = isDevHost ? hst : window.location.hostname;
    try {
        const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
        const port = window.location.protocol === 'https:' ? '' : ':8080';
        // The browser WebSocket API cannot set headers: the session key goes in the handshake URL,
        // checked by sockHandshakeAuthorized() (Sockets.cpp). Empty when no login is required.
        const key = (typeof security !== 'undefined' && security.apiKey) ? security.apiKey : '';
        const query = key ? `?apikey=${encodeURIComponent(key)}` : '';
        const ws = socket = new WebSocket(`${protocol}//${host}${port}/${query}`);
        socket.onmessage = (evt) => {
            sockLastRx = Date.now();
            sockPingAt = 0;
            if (evt.data === 'pong') { sockPongOk = true; return; }
            if (evt.data.startsWith('42')) {
                let ndx = evt.data.indexOf(',');
                let eventName = evt.data.substring(3, ndx);
                let data = evt.data.substring(ndx + 1, evt.data.length - 1);
                try {
                    var msg = JSON.parse(data);
                    switch (eventName) {
                        case 'memStatus':
                            firmware.procMemoryStatus(msg);
                            break;
                        case 'fwStatus':
                            firmware.procFwStatus(msg);
                            break;
                        case 'langDownloadProgress':
                            general.procLangDownloadProgress(msg);
                            break;
                        case 'langDownloadComplete':
                            general.procLangDownloadComplete(msg);
                            break;
                        case 'remoteFrame':
                            somfy.procRemoteFrame(msg);
                            break;
                        case 'groupState':
                            somfy.procGroupState(msg);
                            break;
                        case 'shadeState':
                            somfy.procShadeState(msg);
                            break;
                        case 'shadeCommand':
                            logger.debug('Shade command received:', msg);
                            if (typeof shadeSetup !== 'undefined') shadeSetup.onShadeCommand(msg);
                            somfy.onCardShadeCommand(msg);
                            break;
                        case 'roomRemoved':
                            somfy.procRoomRemoved(msg);
                            break;
                        case 'roomAdded':
                            somfy.procRoomAdded(msg);
                            break;
                        case 'shadeRemoved':
                            break;
                        case 'shadeAdded':
                            break;
                        case 'ethernet':
                            wifi.procEthernet(msg);
                            break;
                        case 'wifiStrength':
                            wifi.procWifiStrength(msg);
                            break;
                        case 'packetPulses':
                            logger.debug('RF packet pulses:', msg);
                            break;
                        case 'frequencyScan':
                            somfy.procFrequencyScan(msg);
                            break;
                        case 'radioActivity':
                            somfy.pulseRadioActivity();
                            break;
                        case 'listenerEvent':
                            somfy.procListenerEvent(msg);
                            break;
                    }
                } catch (err) {
                    logger.error('Error processing socket event', eventName, err);
                }
            }
        };
        socket.onopen = (evt) => {
            // Socket replaced meanwhile: close it, or each reconnection leaves one more open.
            if (ws !== socket) { ws.close(); return; }
            if (tConnect) clearTimeout(tConnect);
            tConnect = null;
            logger.debug('Socket connected');

            if (evt.target && evt.target.url && evt.target.url.includes('192.168.4.1')) {
                logger.debug("Hotspot mode detected (192.168.4.1)");
                wifi.isHotspot = true;
                document.body.classList.add('mode-hotspot');
            } else {
                wifi.isHotspot = false;
                document.body.classList.remove('mode-hotspot');
            }
            sockIsOpen = true;
            connecting = false;
            connects++;
            connectFailed = 0;
            if (connects > 1) getJSONSync('/loginContext', (err, ctx) => { if (!err) security.applyUptime(ctx); });
            sockLastRx = Date.now();
            sockPingAt = 0;
            sockPongOk = false;
            socket.send('ping');
            let wms = document.getElementsByClassName('socket-wait');
            for (let i = 0; i < wms.length; i++) {
                wms[i].remove();
            }
            hideSocketLost();
            ui.closeBanner('socketTooMany');
            if (general.reloadApp) {
                general.reload();
            }
            else {
                (async () => {
                    ui.clearErrors();
                    // Only preload what the security policy allows right now, to avoid visible 401s
                    // before login.
                    const configOnly = (security.permissions & 0x01) === 0x01;
                    const dashboardAccessible = security.type === 0 || security.authenticated || configOnly;
                    const configAccessible = security.type === 0 || security.authenticated;

                    if (dashboardAccessible) {
                        await general.loadGeneral();
                        await somfy.loadSomfy();
                    }
                    if (configAccessible) {
                        await wifi.loadNetwork();
                        await mqtt.loadMQTT();
                    }
                    if (ui.isConfigOpen()) socket.send('join:0');
                })();
            }
        };
        socket.onclose = (evt) => {
            if (ws !== socket) return;
            wifi.procWifiStrength({ ssid: '', channel: -1, strength: -100 });
            wifi.procEthernet({ connected: false, speed: 0, fullduplex: false });
            // Page already loaded and unwanted drop (3000 = requested restart): banner.
            const lost = connects > 0 && evt.code !== 3000;
            if (!lost && document.getElementsByClassName('socket-wait').length === 0)
                ui.waitMessage(get('divContainer'), 'WAIT_MSG_CONNECTING').classList.add('socket-wait');
            if (evt.wasClean) {
                logger.debug('Socket closed cleanly');
                connectFailed = 0;
                tConnect = setTimeout(async () => { await reopenSocket(); }, 7000);
                if (lost) showSocketLost(7000);
                logger.debug('Reconnecting socket in 7 seconds');
            }
            else {
                logger.warn('Socket closed unexpectedly, reconnecting...', evt.reason);
                if (connects > 0) {
                    logger.debug('Reconnecting socket in 3 seconds');
                    tConnect = setTimeout(async () => { await reopenSocket(); }, 3000);
                    if (lost) showSocketLost(3000);
                }
                else {
                    if (connecting) {
                        connectFailed++;
                        let timeout = Math.min(connectFailed * 500, 10000);
                        logger.debug(`Initial socket did not connect try again (server was busy and timed out ${connectFailed} times)`);
                        tConnect = setTimeout(async () => { await reopenSocket(); }, timeout);
                        if (connectFailed === 5) {
                            // Shown only if the pool is full NOW (fresh /loginContext): a wrong
                            // diagnosis would send the user closing tabs that do not exist.
                            fetch(`${baseUrl}/loginContext`)
                                .then(r => r.ok ? r.json() : null)
                                .then(ctx => {
                                    if (!ctx) return;
                                    const max = ctx.maxClients || window.__maxClients || 0;
                                    if (!max || (ctx.wsClients || 0) < max) return;
                                    ui.banner({ id: 'socketTooMany', closable: false, title: trOr('ERR_SOCKET_TOO_MANY',
                                        'Too many clients connected. A maximum of {MAX} clients may be connected at any one time. Close some connections to the ESP Somfy RTS device to proceed.')
                                        .replace('{MAX}', max) });
                                })
                                .catch(() => { /* device unreachable: claim nothing */ });
                        }
                    }
                    else {
                        logger.debug('Connecting socket in .5 seconds');
                        tConnect = setTimeout(async () => { await reopenSocket(); }, 500);
                    }
                }
            }
            connecting = false;
        };
        socket.onerror = (evt) => {
            logger.warn('Socket error', evt);
        };
    } catch (err) {
        logger.error('Failed to open WebSocket connection', err);
        tConnect = setTimeout(async () => { await reopenSocket(); }, 5000);
    }
}

function shOverlay(div, onClose) {
    if (!div) return;

    const btn = div.querySelector('[close]');
    if (btn) btn.onclick = () => requestCloseOverlay(div, onClose);

    if (div.classList.contains('modal-overlay')) {
        document.body.classList.add('modal-open');
    } else {
        window.scrollTo(0, 0);
    }

    get('divContainer').appendChild(div);
    // Forced reflow so the start style is computed before .overlay-entered, otherwise the browser
    // may merge both states and skip the transition (a single requestAnimationFrame is not enough).
    void div.offsetWidth;
    div.classList.add('overlay-entered');
}

const closeOverlay = (div, callback) => {
    if (!div) return;

    div.classList.add('overlay-exit');

    setTimeout(() => {
        div.remove();

        const remainingModal = document.querySelector('.modal-overlay:not(.overlay-exit)');

        if (!remainingModal) {
            document.body.classList.remove('modal-open');
        }

        if (typeof div._onClosed === 'function') div._onClosed();
        if (typeof callback === 'function') callback();
    }, 300);
};
// A click on the backdrop closes the overlay through requestCloseOverlay(). Dialogs from
// ui.dialog() (.msg-alert) never close this way.
document.addEventListener('click', (e) => {
    const overlay = e.target.closest('.modal-overlay, .inst-overlay');
    if (!overlay) return;
    if (e.target.closest('.message-content, .instructions-content')) return;
    if (overlay.querySelector('.msg-alert')) return;
    requestCloseOverlay(overlay);
});

function clearOverlays() {
    const selectors = ['.inst-overlay', '.modal-overlay', '.instructions', '#divGitInstall'];
    selectors.forEach(s => document.querySelectorAll(s).forEach(el => {
        // A hard-locked overlay (OTA, restore) survives navigation: removing it would leave the
        // action running with no feedback.
        if (el.dataset.lockMode === 'hard') return;
        el.remove();
    }));
    document.body.classList.remove('modal-open');
}

const FIELD_PEN_TYPES = ['text', 'number', 'email', 'url', 'search', 'int'];
function decorateFieldPens(root) {
    if (!root || !root.querySelectorAll) return;
    root.querySelectorAll('.uniRow > .unifield-content > input').forEach(inp => {
        const field = inp.parentElement, row = field.parentElement;
        if (row.querySelector(':scope > .field-pen') || inp.readOnly) return;
        if (!FIELD_PEN_TYPES.includes((inp.getAttribute('type') || 'text').toLowerCase())) return;
        const pen = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
        pen.setAttribute('class', 'field-pen');
        pen.innerHTML = '<use href="#svg-edit"></use>';
        pen.addEventListener('click', () => inp.focus());
        row.insertBefore(pen, field.nextSibling);
    });
}
function watchFieldPens() {
    decorateFieldPens(document);
    new MutationObserver(list => list.forEach(m => m.addedNodes.forEach(n => { if (n.nodeType === 1) decorateFieldPens(n); })))
        .observe(document.body, { childList: true, subtree: true });
}
if (document.body) watchFieldPens(); else document.addEventListener('DOMContentLoaded', watchFieldPens);

// The native range input is invisible (opacity:0): .slider-progress draws the fill. Call on every
// 'input' AND after any programmatic value change.
function syncSliderProgress(el) {
    const progress = el.previousElementSibling;
    if (!progress || !progress.classList.contains('slider-progress')) return;

    const min = parseFloat(el.min) || 0;
    const max = parseFloat(el.max) || 100;
    const pct = max > min ? ((parseFloat(el.value) - min) / (max - min)) * 100 : 0;
    const clampedPct = Math.min(100, Math.max(0, pct));

    progress.style.width = `${clampedPct}%`;
    progress.style.setProperty('--pct', clampedPct);

    updateSliderBubble(el);
}

// dataset.dragging keeps pushed state updates from moving the thumb mid-gesture. Do not derive it
// from document.activeElement: a range input stays focused long after release.
function sliderDragStart(el, fromKeyboard) {
    el.dataset.dragging = 'true';
    showSliderBubble(el, fromKeyboard);
}
function sliderDragEnd(el) {
    el.dataset.dragging = 'false';
    if (_sliderBubbleOwner !== el) return;
    // Each arrow key is a full keydown/keyup: hiding at once would make the bubble flicker.
    if (_sliderBubbleKeyboard) {
        if (_sliderBubbleHideTimer) clearTimeout(_sliderBubbleHideTimer);
        _sliderBubbleHideTimer = setTimeout(hideSliderBubble, 600);
        return;
    }
    hideSliderBubble();
}

// A range input gets no pointerup when released outside its bounds (the usual case when aiming at
// 100 %): only window sees it.
['pointerup', 'pointercancel'].forEach(evt => {
    window.addEventListener(evt, () => {
        document.querySelectorAll('[data-dragging="true"]').forEach(el => sliderDragEnd(el));
    }, true);
});

// =========================================================================
// SECTION: SLIDER VALUE BUBBLE
// =========================================================================
// Shows the target percentage above the thumb during the gesture, on sliders with
// data-bubble="true" only. One shared position:fixed element on <body>, like
// .app-tooltip-portal: the slider's ancestors clip their overflow.
let _sliderBubbleOwner = null;
let _sliderBubbleKeyboard = false;
let _sliderBubbleHideTimer = null;
let _sliderBubbleW = 0;
let _sliderBubbleH = 0;
let _sliderBubbleLen = 0;

function getSliderBubbleEl() {
    let el = get('sliderValueBubble');
    if (!el) {
        el = document.createElement('div');
        el.id = 'sliderValueBubble';
        el.className = 'slider-bubble';
        document.body.appendChild(el);
    }
    return el;
}

// Computed from the value, not from .slider-progress, whose width transition (base.css) would make
// the bubble lag. Mirrors the CSS geometry: standard thumb centre 8px before the fill edge;
// .tilt-slider 14px pill centred on the edge, clamped 7px from each end.
function sliderThumbCenterX(el, rect, isTilt) {
    const min = parseFloat(el.min) || 0;
    const max = parseFloat(el.max) || 100;
    const ratio = max > min ? (parseFloat(el.value) - min) / (max - min) : 0;
    const fill = Math.min(1, Math.max(0, ratio)) * rect.width;
    if (isTilt) return rect.left + Math.min(Math.max(fill, 7), rect.width - 7);
    return rect.left + Math.min(Math.max(fill - 8, 2), rect.width - 2);
}

function positionSliderBubble(el) {
    const wrapper = el.closest('.slider-wrapper');
    if (!wrapper) return;
    const bubble = getSliderBubbleEl();
    const rect = wrapper.getBoundingClientRect();
    const margin = 8;
    const x = sliderThumbCenterX(el, rect, wrapper.classList.contains('tilt-slider'));

    // Centred with translateX(-50%): clamp to the window.
    const half = _sliderBubbleW / 2;
    const left = Math.min(Math.max(x, margin + half), Math.max(margin + half, window.innerWidth - margin - half));
    bubble.style.left = `${Math.round(left)}px`;

    let top = rect.top - _sliderBubbleH - 8;
    if (top < margin) top = rect.bottom + 8;
    bubble.style.top = `${Math.round(top)}px`;
}

function showSliderBubble(el, fromKeyboard) {
    if (!el || el.dataset.bubble !== 'true') return;
    if (_sliderBubbleHideTimer) { clearTimeout(_sliderBubbleHideTimer); _sliderBubbleHideTimer = null; }
    const bubble = getSliderBubbleEl();
    _sliderBubbleOwner = el;
    _sliderBubbleKeyboard = !!fromKeyboard;
    bubble.textContent = `${el.value} %`;
    bubble.classList.add('open');
    // Measured here only: reading offsetWidth on every 'input' would force a layout per frame. The
    // width is measured again only when the digit count changes.
    _sliderBubbleW = bubble.offsetWidth;
    _sliderBubbleH = bubble.offsetHeight;
    _sliderBubbleLen = bubble.textContent.length;
    positionSliderBubble(el);
}

// Also reached by programmatic value changes: only follow an ongoing gesture, or the bubble would
// jump back to the old value when the thumb is reset on release.
function updateSliderBubble(el) {
    if (_sliderBubbleOwner !== el || el.dataset.dragging !== 'true') return;
    const bubble = getSliderBubbleEl();
    const txt = `${el.value} %`;
    if (bubble.textContent !== txt) {
        bubble.textContent = txt;
        if (txt.length !== _sliderBubbleLen) {
            _sliderBubbleLen = txt.length;
            _sliderBubbleW = bubble.offsetWidth;
        }
    }
    positionSliderBubble(el);
}

function hideSliderBubble() {
    if (_sliderBubbleHideTimer) { clearTimeout(_sliderBubbleHideTimer); _sliderBubbleHideTimer = null; }
    const bubble = get('sliderValueBubble');
    if (bubble) bubble.classList.remove('open');
    _sliderBubbleOwner = null;
}

// On touch, a mostly vertical gesture started on a slider scrolls the page. Capture catches nested
// scrolling containers too.
['scroll', 'resize'].forEach(evt => {
    window.addEventListener(evt, () => {
        if (_sliderBubbleOwner) positionSliderBubble(_sliderBubbleOwner);
    }, { passive: true, capture: true });
});

// =========================================================================
// SECTION: UNSAVED CHANGES GUARD
// =========================================================================
// Several containers are watched at once: pages fill in at about the same time on load, so a
// single "active" container would be overwritten. isDirty stays one global flag.
let isDirty = false;
const _dirtyWatchContainers = new Set();

// Only the edited field gets .is-dirty; enclosing blocks are highlighted by CSS
// (.dirty-target:has(.is-dirty), base.css).
function _markDirty(evt) {
    const el = evt.target;
    if (!el || !el.classList) return;
    el.classList.add('is-dirty');
    isDirty = true;
}
function _recomputeIsDirty() {
    isDirty = !!document.querySelector('.is-dirty');
}

// Call AFTER the form is filled, so programmatic filling is not marked dirty. Calling it again on
// the same container resets its state without adding listeners.
function watchDirty(container) {
    if (!container) return;
    if (!_dirtyWatchContainers.has(container)) {
        _dirtyWatchContainers.add(container);
        container.addEventListener('input', _markDirty);
        container.addEventListener('change', _markDirty);
    }
    container.querySelectorAll('.is-dirty').forEach(el => el.classList.remove('is-dirty'));
    _recomputeIsDirty();
    _notifyDirtyCount();
}
// Page counters read .is-dirty: they must follow every clean-up, including "leave without saving"
// from another page.
function _notifyDirtyCount() {
    if (typeof general !== 'undefined' && general.initialized) general.updateDirtyCount();
    if (typeof wifi !== 'undefined' && wifi.initialized) wifi.updateDirtyCount();
    if (typeof mqtt !== 'undefined' && mqtt.initialized) mqtt.updateDirtyCount();
    if (typeof somfy !== 'undefined' && somfy._radioSaveBar) somfy.updateRadioDirty();
}
// With a `container`, only that one is cleared: a form opened on top of another (a room created
// from an equipment sheet) must not discard the pending changes of the form behind it.
function clearDirty(container) {
    if (container) {
        container.querySelectorAll('.is-dirty').forEach(el => el.classList.remove('is-dirty'));
        _recomputeIsDirty();
        if (!isDirty) document.body.classList.remove('dirty-alerted');
        _notifyDirtyCount();
        return;
    }
    _dirtyWatchContainers.forEach(c => c.querySelectorAll('.is-dirty').forEach(el => el.classList.remove('is-dirty')));
    document.body.classList.remove('dirty-alerted');
    isDirty = false;
    _notifyDirtyCount();
}

// options.force: warn even with nothing dirty (action locks, see overlayLockGuard).
// options.scope: only fields inside this element count. On "stay", the dirty-alerted highlight is
// kept until the changes are saved or dropped.
function confirmDiscardChanges(onLeave, onStay, options) {
    const opts = options || {};
    const scope = opts.scope || null;
    const scopeDirty = scope ? !!scope.querySelector('.is-dirty') : isDirty;
    if (!scopeDirty && !opts.force) { onLeave(); return; }
    // Any attempt to leave escalates the highlight, even if the user then stays.
    if (scopeDirty) document.body.classList.add('dirty-alerted');
    const titleKey = opts.titleKey || 'PROMPT_UNSAVED_TITLE';
    const msgKey = opts.msgKey || 'PROMPT_UNSAVED_MSG';
    // Staying is the safe choice, hence the primary button.
    ui.dialog({
        level: opts.force ? 'danger' : 'warn',
        icon: opts.icon,
        title: tr(titleKey),
        desc: `<p>${tr(msgKey)}</p>`,
        buttons: [
            { id: 'leave', label: tr('BT_LEAVE_WITHOUT_SAVING'), short: tr('BT_LEAVE'), kind: opts.force ? 'danger' : '' },
            { id: 'cancel', label: tr('BT_STAY_PAGE'), short: tr('BT_STAY'), kind: 'primary' }
        ]
    }).then(({ button }) => {
        if (button !== 'leave') { if (typeof onStay === 'function') onStay(); return; }
        if (typeof general !== 'undefined' && general.initialized) general.discardChanges(scope);
        clearDirty(scope || undefined);
        onLeave();
    });
}

// =========================================================================
// SECTION: SAVE BAR
// =========================================================================
// The page passes the list of differences { label, from, to, secret }: only it can read and
// compare its fields.
class SaveBar {
    constructor(host, { onSave, onRevert }) {
        this.diffs = [];
        this.onSave = onSave;
        this.onRevert = onRevert;
        const el = this.el = document.createElement('div');
        el.className = 'save-bar';
        el.inert = true;
        el.innerHTML = `
    <button type="button" class="save-bar-list-btn"><svg><use href="#svg-list"></use></svg><i class="save-bar-badge"></i></button>
    <span class="save-bar-text"></span>
    <span class="save-bar-short"></span>
    <button type="button" class="save-bar-revert-btn"></button>
    <button type="button" class="save-bar-save-btn"><svg><use href="#svg-save"></use></svg><span></span></button>`;
        host.appendChild(el);
        el.querySelector('.save-bar-list-btn').onclick = () => this.showList();
        el.querySelector('.save-bar-revert-btn').onclick = () => this.onRevert();
        el.querySelector('.save-bar-save-btn').onclick = () => this.onSave();
    }
    static _value(d, v) {
        if (d.secret) return '••••';
        return v === '' || v == null ? tr('SAVEBAR_EMPTY') : String(v);
    }
    static detail(d) {
        return tr('SAVEBAR_DETAIL').replace('{LABEL}', d.label).replace('{FROM}', SaveBar._value(d, d.from)).replace('{TO}', SaveBar._value(d, d.to));
    }
    static count(n) {
        return n === 1 ? tr('SAVEBAR_DIRTY_ONE') : tr('SAVEBAR_DIRTY_MANY').replace('{N}', n);
    }
    update(diffs) {
        this.diffs = diffs;
        const el = this.el, n = diffs.length;
        if (el.classList.contains('shown') !== n > 0) setTimeout(() => ui.placeToasts(), 350);
        el.classList.toggle('shown', n > 0);
        el.inert = n === 0;
        // Emptied, the bar keeps its last text while it slides out.
        if (n === 0) return;
        el.classList.toggle('many', n > 2);
        el.querySelector('.save-bar-badge').textContent = n;
        el.querySelector('.save-bar-list-btn').setAttribute('aria-label', tr('SAVEBAR_SHOW_LIST'));
        el.querySelector('.save-bar-text').textContent = n === 1 ? SaveBar.detail(diffs[0])
            : n === 2 ? tr('SAVEBAR_DIRTY_LIST').replace('{N}', n).replace('{LIST}', diffs.map(d => d.label).join(', '))
            : SaveBar.count(n);
        el.querySelector('.save-bar-short').textContent = n === 1 ? tr('SAVEBAR_SHORT_ONE') : tr('SAVEBAR_SHORT_MANY').replace('{N}', n);
        el.querySelector('.save-bar-revert-btn').textContent = tr('BT_CANCEL');
        el.querySelector('.save-bar-save-btn span').textContent = tr('BT_SAVE');
    }
    showList() {
        // Labels and values come from user input: escaped.
        ui.dialog({
            level: 'warn',
            icon: 'svg-save',
            title: SaveBar.count(this.diffs.length),
            desc: `<p>${tr('SAVEBAR_PENDING_DESC')}</p>`,
            cons: this.diffs.map(d => escHtml(SaveBar.detail(d))),
            buttons: [
                { id: 'cancel', label: tr('BT_STAY_PAGE'), short: tr('BT_STAY') },
                { id: 'revert', label: tr('BT_REVERT'), short: tr('BT_CANCEL') },
                { id: 'save', label: tr('BT_SAVE'), kind: 'primary' }
            ]
        }).then(({ button }) => {
            if (button === 'revert') this.onRevert();
            else if (button === 'save') this.onSave();
        });
    }
}

// =========================================================================
// SECTION: OVERLAY LOCK DURING A RUNNING ACTION
// =========================================================================
// The feature sets and clears the lock itself; every user close path goes through
// requestCloseOverlay().
//  - 'confirm': closing asks first, then stops the action through opts.onConfirm.
//  - 'hard': closing is refused, for actions that go on device-side anyway (OTA flash, restore):
//    letting the user believe they cancelled would be misleading.
function setOverlayLock(div, mode, opts = {}) {
    if (!div) return;
    genModalBusy(div, true);
    div.dataset.lockMode = mode;
    div.dataset.lockTitleKey = opts.titleKey || 'PROMPT_ACTION_IN_PROGRESS_TITLE';
    div.dataset.lockMsgKey = opts.msgKey || 'PROMPT_ACTION_IN_PROGRESS_MSG';
    div._onLockedLeave = typeof opts.onConfirm === 'function' ? opts.onConfirm : null;
}
function clearOverlayLock(div) {
    if (!div) return;
    genModalBusy(div, false);
    delete div.dataset.lockMode;
    delete div.dataset.lockTitleKey;
    delete div.dataset.lockMsgKey;
    div._onLockedLeave = null;
}
function overlayLockGuard(overlay) {
    if (!overlay || !overlay.dataset.lockMode) return null;
    return {
        hard: overlay.dataset.lockMode === 'hard',
        force: true,
        titleKey: overlay.dataset.lockTitleKey,
        msgKey: overlay.dataset.lockMsgKey,
    };
}
// A silently ignored close would look like a frozen UI; the shake alone does not say why, hence
// the message.
function flashOverlayLocked(overlay) {
    const target = overlay.querySelector('.message-content, .instructions-content') || overlay;
    target.classList.remove('overlay-locked-shake');
    void target.offsetWidth;
    target.classList.add('overlay-locked-shake');
    showLockedInfo(overlay);
}
// ui.infoMessage() rather than a toast: lock messages are too long for one, and it does not stack
// on repeated clicks.
function showLockedInfo(overlay) {
    if (typeof ui === 'undefined' || typeof ui.infoMessage !== 'function') return;
    const titleKey = overlay.dataset.lockTitleKey || 'PROMPT_ACTION_IN_PROGRESS_TITLE';
    const msgKey = overlay.dataset.lockMsgKey || 'PROMPT_ACTION_IN_PROGRESS_MSG';
    ui.infoMessage(titleKey, msgKey);
}
function anyHardLockPending() {
    return !!document.querySelector('[data-lock-mode="hard"]');
}

// Single entry point for every user-triggered close (backdrop, [close], Cancel/Close buttons).
function requestCloseOverlay(overlay, onClose) {
    if (!overlay) return;
    const lock = overlayLockGuard(overlay);
    if (lock && lock.hard) { flashOverlayLocked(overlay); return; }
    confirmDiscardChanges(() => {
        if (typeof overlay._onLockedLeave === 'function') overlay._onLockedLeave();
        closeOverlay(overlay, onClose);
    }, null, Object.assign({}, lock || {}, { scope: overlay }));
}

// beforeunload covers what confirmDiscardChanges() cannot see (F5, tab close, URL change) for
// dirty forms and 'hard' locks. A reload started by the app itself must bypass it, or the browser
// would block window.location.reload() behind its own prompt.
window.appInitiatedReload = function() {
    window.__appReloading = true;
    window.location.reload(true);
};
window.addEventListener('beforeunload', (e) => {
    if (window.__appReloading) return;
    if (!isDirty && !anyHardLockPending()) return;
    e.preventDefault();
    e.returnValue = '';
});

// =========================================================================
// SECTION: NAVIGATION ROUTER (URL hash deep links)
// =========================================================================
// Only a leaf panel has a slug; a top-level section resolves to the first span[data-grpid] of its
// .subtab-container, so the default follows the HTML order.
const ROUTE_TOP_LEVEL_IDS = new Set(['divSystemSettings', 'divNetworkSettings', 'divIntegrationSettings', 'divSomfySettings', 'divRadioSettings']);
function _resolveDefaultChild(grpid) {
    if (!ROUTE_TOP_LEVEL_IDS.has(grpid)) return grpid;
    // .subtab-container is never shown: it only provides the order and labels of sub-tabs.
    const subtabContainer = get('subtabContainer-' + grpid);
    const firstSpan = subtabContainer ? subtabContainer.querySelector('span[data-grpid]') : null;
    return firstSpan ? firstSpan.getAttribute('data-grpid') : grpid;
}
const ROUTE_LEAF_PARENT = {
    divSystemOptions: 'divSystemSettings',
    divSecurity: 'divSystemSettings',
    divFirmware: 'divSystemSettings',
    divNetAdapter: 'divNetworkSettings',
    divHomeAssistant: 'divIntegrationSettings',
    divMQTT: 'divIntegrationSettings',
    divSomfyRooms: 'divSomfySettings',
    divSomfyMotors: 'divSomfySettings',
    divSomfyGroups: 'divSomfySettings',
    divSomfySchedules: 'divSomfySettings',
    divTransceiverSettings: 'divRadioSettings',
    divListener: 'divIntegrationSettings',
    divScanFrequency: 'divRadioSettings',
};
const ROUTE_SLUGS = {
    divHomePnl: 'dashboard',
    divSystemOptions: 'preferences',
    divSecurity: 'security',
    divFirmware: 'firmware',
    divNetAdapter: 'network',
    divHomeAssistant: 'home-assistant',
    divMQTT: 'mqtt',
    divSomfyRooms: 'home',
    divSomfyMotors: 'shades',
    divSomfyGroups: 'groups',
    divListener: 'listeners',
    divSomfySchedules: 'schedules',
    divTransceiverSettings: 'radio',
    divScanFrequency: 'radio-scan',
    divSettingsPnl: 'settings',
};
const ROUTE_SLUG_TO_GRPID = Object.fromEntries(Object.entries(ROUTE_SLUGS).map(([id, slug]) => [slug, id]));
const ROUTE_EDITORS = {
    divSomfyMotors: {
        open: (editorId, opts) => somfy._openEditShade(editorId === 'new' ? undefined : editorId, opts),
        label: (editorId) => {
            if (editorId === 'new') return tr('DEVICE_CREATE_TITLE');
            const shade = (somfy.shades || []).find(x => x.shadeId === editorId);
            return shade ? shade.name : '';
        },
    },
    divSomfyGroups: {
        open: (editorId, opts) => somfy._openEditGroup(editorId === 'new' ? undefined : editorId, opts),
        label: (editorId) => {
            if (editorId === 'new') return tr('GROUP_CREATE_TITLE');
            const group = (somfy.groups || []).find(x => x.groupId === editorId);
            return group ? group.name : '';
        },
    },
    divSomfySchedules: {
        open: (editorId, opts) => somfy._openEditScheduleGroup(editorId === 'new' ? undefined : editorId, undefined, false, opts),
        label: (editorId) => {
            if (editorId === 'new') return tr('SCHEDULE_CREATE_TITLE');
            return somfy.scheduleGroupLabel(somfy.getScheduleGroup(editorId));
        },
    },
};
function _routeSlug(leafId, editorId, tab) {
    const base = ROUTE_SLUGS[leafId] || 'dashboard';
    const slug = (editorId == null || !ROUTE_EDITORS[leafId]) ? base : `${base}/${editorId}`;
    return tab ? `${slug}/${tab}` : slug;
}
function _parseRoute(hash) {
    const raw = (hash || '').replace(/^#/, '');
    const sep = raw.indexOf('/');
    const slug = sep === -1 ? raw : raw.slice(0, sep);
    const parts = sep === -1 ? [] : raw.slice(sep + 1).split('/');
    const grpid = ROUTE_SLUG_TO_GRPID[slug];
    if (!grpid) return { grpid: 'divHomePnl', editor: null, tab: '' };
    const tabOf = (s) => /^[a-z-]+$/.test(s || '') ? s : '';
    if (!ROUTE_EDITORS[grpid]) return { grpid: grpid, editor: null, tab: tabOf(parts[0]) };
    const param = parts[0] || '', tab = tabOf(parts[1]);
    if (!param) return { grpid: grpid, editor: null, tab: '' };
    if (param === 'new') return { grpid: grpid, editor: 'new', tab: tab };
    // Schedules are addressed by group key (target + days, somfy.groupKeyOf), e.g. s3-127, g2-62;
    // other editors take numeric ids only.
    if (grpid === 'divSomfySchedules' && /^[sg]\d+-\d+$/.test(param)) return { grpid: grpid, editor: param, tab: '' };
    const editor = /^\d+$/.test(param) ? parseInt(param, 10) : null;
    return { grpid: grpid, editor: editor, tab: editor == null ? '' : tab };
}
// Set before the app changes location.hash, so its own hashchange does not navigate twice.
let isApplyingHash = false;
// Slug actually shown: restored when a Back/Forward navigation is held by unsaved changes.
let currentSlug = 'dashboard';
let currentLeafId = null;
let currentEditor = null;
let isRouting = false;
const ROUTE_TABS = {};
let routeEditorTab = '';
let routePageTab = '';
function _routeTabSlug(leafId, editor) {
    const tabs = ROUTE_TABS[leafId];
    return tabs && tabs.editor === (editor != null) ? tabs.slug() : '';
}
function routeSyncTab(leafId, isEditor) {
    if (isRouting || leafId !== currentLeafId || (currentEditor != null) !== isEditor) return;
    const slug = _routeSlug(leafId, currentEditor, _routeTabSlug(leafId, currentEditor));
    if (slug === currentSlug) return;
    currentSlug = slug;
    history.replaceState(null, '', location.pathname + location.search + '#' + slug);
}

// Desktop breadcrumb: labels are read from the already translated sidebar and .subtab-container.
function _setBreadcrumbLink(el, targetGrpid) {
    if (!el) return;
    if (targetGrpid) {
        el.classList.add('section-breadcrumb-link');
        el.setAttribute('data-grpid', targetGrpid);
        el.setAttribute('role', 'link');
        el.setAttribute('tabindex', '0');
    }
    else {
        el.classList.remove('section-breadcrumb-link');
        el.removeAttribute('data-grpid');
        el.removeAttribute('role');
        el.removeAttribute('tabindex');
    }
}
function _updateBreadcrumb(topId, leafId, detailLabel = null) {
    mobileNav.sync(topId, leafId, detailLabel);
    const bc = get('divSectionBreadcrumb');
    if (!bc) return;
    const parentEl = bc.querySelector('.section-breadcrumb-parent');
    const activeEl = bc.querySelector('.section-breadcrumb-active');
    const detailEl = bc.querySelector('.section-breadcrumb-detail');
    bc.closest('.top-bar')?.classList.toggle('is-dashboard', topId === 'divHomePnl');
    if (topId === 'divHomePnl') {
        parentEl.textContent = '';
        activeEl.textContent = '';
        if (detailEl) detailEl.textContent = '';
        bc.removeAttribute('data-depth');
        _setBreadcrumbLink(parentEl, null);
        _setBreadcrumbLink(activeEl, null);
        return;
    }
    // Parent = the sidebar section, or for Radio sub-pages the page that holds them.
    const parentId = BREADCRUMB_PARENT[leafId] || null;
    const isSection = !!parentId && parentId.startsWith('sec-');
    const navLabel = (id) => document.querySelector(`.sidebar-nav :is(.sub-nav-item[data-grpid="${id}"] > span, .nav-dash[data-grpid="${id}"] > b)`)?.textContent.trim() || '';
    const leafLabel = navLabel(leafId) || document.querySelector(`.subtab-container > span[data-grpid="${leafId}"]`)?.textContent.trim() || '';
    const topLabel = isSection ? (document.querySelector(`.nav-section[data-section="${parentId}"] .nav-section-label`)?.textContent.trim() || '')
        : (parentId ? navLabel(parentId) : leafLabel);
    parentEl.textContent = topLabel;
    activeEl.textContent = parentId ? leafLabel : '';
    const inEditor = detailLabel !== null;
    if (detailEl) detailEl.textContent = inEditor ? (detailLabel || '') : '';
    bc.setAttribute('data-depth', inEditor ? '3' : (activeEl.textContent ? '2' : '1'));
    _setBreadcrumbLink(parentEl, parentId && !isSection ? parentId : (!parentId && inEditor ? leafId : null));
    _setBreadcrumbLink(activeEl, (inEditor && activeEl.textContent) ? leafId : null);
}
// Mobile navigation. The stack only holds steps made inside the app; when empty (direct link, F5),
// Back goes to the logical parent instead of leaving the page with history.back().
const mobileNav = {
    stack: [],
    pushing: false,
    tab: 'divHomePnl',
    state: { topId: 'divHomePnl', leafId: 'divHomePnl', editor: false },
    tabOf(topId) { return topId === 'divHomePnl' ? 'divHomePnl' : 'divSettingsPnl'; },
    // Called before each location.hash set by the app.
    willPush(fromSlug) { if (!this.pushing && fromSlug) this.stack.push(fromSlug); },
    // hashchange from the browser: a one-step Back pops the stack.
    onBrowserNav(slug) { if (this.stack[this.stack.length - 1] === slug) this.stack.pop(); },
    parentOf() {
        const { leafId, editor } = this.state;
        return editor ? leafId : 'divSettingsPnl';
    },
    isRoot() {
        const { topId, leafId, editor } = this.state;
        if (editor) return false;
        return topId === 'divHomePnl' || leafId === 'divSettingsPnl';
    },
    back() {
        confirmDiscardChanges(() => {
            if (this.stack.length) { this.stack.pop(); history.back(); return; }
            activateGrpid(this.parentOf());
        });
    },
    goTab(root) {
        if (this.isRoot() && this.tab === root) { window.scrollTo({ top: 0, behavior: 'smooth' }); return; }
        confirmDiscardChanges(() => { activateGrpid(root); this.stack = []; });
    },
    sync(topId, leafId, detailLabel) {
        this.state = { topId, leafId, editor: detailLabel !== null && detailLabel !== undefined };
        this.tab = this.tabOf(topId);
        document.querySelectorAll('#mobileNav [data-tab-root]').forEach(b => {
            const on = b.getAttribute('data-tab-root') === this.tab;
            b.classList.toggle('is-active', on);
            if (on) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current');
        });
        document.querySelectorAll('.gen-tabs').forEach(genTabsSync);
        const root = this.isRoot();
        const header = get('appHeader');
        if (header) {
            header.classList.toggle('is-root', root);
            header.classList.toggle('is-home', topId === 'divHomePnl');
        }
        const title = get('mobileTitle');
        if (title) {
            const leafLabel = document.querySelector(`.subtab-container > span[data-grpid="${leafId}"]`)?.textContent.trim()
                || document.querySelector(`.set-tile[data-grpid="${leafId}"] b`)?.textContent.trim() || '';
            const ROOT_TITLES = { divHomePnl: 'TAB_DASHBOARD', divSettingsPnl: 'MENU_TITLE' };
            title.textContent = root ? tr(ROOT_TITLES[this.tab]) : (detailLabel || leafLabel);
            document.title = (title.textContent ? title.textContent + ' · ' : '') + 'ESPSomfy-RTS';
        }
    },
    bind() {
        document.querySelectorAll('#mobileNav [data-tab-root]').forEach(b =>
            b.addEventListener('click', () => this.goTab(b.getAttribute('data-tab-root'))));
    },
    syncMenu() {
        if (typeof somfy === 'undefined') return;
        document.querySelectorAll('#divSettingsPnl [data-cap]').forEach(el => {
            const kind = el.getAttribute('data-cap'), n = somfy._cfgUsed(kind), max = somfy._cfgConf(kind).max;
            el.textContent = max ? `${n}/${max}` : `${n}`;
        });
    },
    addMenu() {
        // Tile adds, pen opens the list: sibling buttons, not nested.
        const KINDS = [
            ['shade', 'svg-indicShutter', 'SUBTAB_DEVICES', 'BT_ADD_DEVICE', 'divSomfyMotors'],
            ['group', 'svg-group', 'SUBTAB_GROUPS', 'BT_ADD_GROUP', 'divSomfyGroups'],
            ['room', 'svg-navRoom', 'SUBTAB_ROOMS', 'BT_ADD_ROOM', 'divSomfyRooms'],
            ['schedule', 'svg-navSchedule', 'SUBTAB_SCHEDULES', 'SCHEDULE_ADD', 'divSomfySchedules'],
        ];
        const tile = ([kind, icon, title, addKey, page]) => {
            const n = somfy._cfgUsed(kind), max = somfy._cfgConf(kind).max;
            const full = max && n >= max;
            const cap = (max ? `${n} ${tr('LIST_CAP_OF').replace('{MAX}', max)}` : `${n}`) + (full ? ` · ${tr('HAB_FULL')}` : '');
            return `<div class="add-tile add-tile-${kind}"><button type="button" class="set-tile" data-add="${kind}" title="${tr(addKey)}"${full ? ' disabled' : ''}><span class="set-tile-icon"><svg><use href="#${icon}"></use></svg><i><svg><use href="#svg-add"></use></svg></i></span><b>${tr(title)}</b><span class="set-tile-val">${cap}</span></button>`
                + `<button type="button" class="add-tile-edit" data-page="${page}" aria-label="${tr(title)}" title="${tr(title)}"><svg><use href="#svg-edit"></use></svg></button></div>`;
        };
        const div = document.createElement('div');
        div.className = 'modal-overlay is-panel';
        div.innerHTML = `<div class="message-content">${panelHead({ icon: 'svg-add', obj: 'creer', title: tr('DASH_ADD_MENU_TITLE'), desc: tr('DASH_ADD_MENU_DESC'), close: true, center: true })}
            <div class="side-panel-body"><div class="set-grid add-grid">${KINDS.map(tile).join('')}</div></div></div>`;
        div.addEventListener('click', (e) => {
            const add = e.target.closest('[data-add]');
            const page = e.target.closest('[data-page]');
            if (!add && !page) return;
            requestCloseOverlay(div);
            if (page) return activateGrpid(page.getAttribute('data-page'));
            ({ shade: () => shadeSetup.open(), group: () => groupSetup.open(), room: () => somfy.openEditRoom(), schedule: () => somfy.openEditScheduleGroup() })[add.getAttribute('data-add')]();
        });
        shOverlay(div);
    },
};
const BREADCRUMB_PARENT = {
    divSomfyMotors: 'divSomfyRooms', divSomfyGroups: 'divSomfyRooms',
    divHomeAssistant: 'sec-domotique', divMQTT: 'sec-domotique', divListener: 'sec-domotique',
    divNetAdapter: 'sec-systeme', divTransceiverSettings: 'sec-systeme', divSecurity: 'sec-systeme', divSystemOptions: 'sec-systeme', divFirmware: 'sec-systeme',
    divScanFrequency: 'divTransceiverSettings',
};
const SIDEBAR_OWNER = { divScanFrequency: 'divTransceiverSettings', divSomfyMotors: 'divSomfyRooms', divSomfyGroups: 'divSomfyRooms' };
const DOC_PAGES = {
    divHomePnl: 'tableau-de-bord/',
    divSomfyMotors: 'habitation/equipements/fiche-equipement/',
    divSomfyGroups: 'habitation/groupes/fiche-du-groupe/',
    divSomfyRooms: 'habitation/',
    divSomfySchedules: 'habitation/plannings/',
    divHomeAssistant: 'domotique/home-assistant/',
    divMQTT: 'domotique/mqtt/',
    divListener: 'domotique/declencheurs/',
    divNetAdapter: 'appareil/reseau/',
    divTransceiverSettings: 'appareil/radio/',
    divScanFrequency: 'appareil/radio/balayage-frequence/',
    divSecurity: 'appareil/securite/',
    divSystemOptions: 'appareil/preferences/',
    divFirmware: 'appareil/systeme/',
    divSettingsPnl: '',
};
function openPageHelp(page) {
    const url = DOC_BASE_URL + (page || DOC_PAGES[currentLeafId] || '');
    const open = () => window.open(url, '_blank', 'noopener');
    let skip = false;
    try { skip = localStorage.getItem('docPromptOff') === '1'; } catch (e) {}
    if (skip) return open();
    ui.dialog({
        icon: 'svg-linkOut',
        title: tr('PROMPT_DOC_TITLE'),
        desc: `<p>${tr('PROMPT_DOC_SUB')}</p>`,
        check: { label: tr('BT_DONT_ASK_AGAIN') },
        buttons: [{ id: 'cancel', label: tr('BT_CANCEL') }, { id: 'open', label: tr('BT_SEE_GUIDE'), kind: 'primary' }]
    }).then(({ button, checked }) => {
        if (button !== 'open') return;
        if (checked) try { localStorage.setItem('docPromptOff', '1'); } catch (e) {}
        open();
    });
}
function whenSomfyDataReady(cb, onGiveUp) {
    let waited = 0;
    const tick = () => {
        if (typeof somfy !== 'undefined' && somfy.dataLoaded) return cb();
        waited += 100;
        if (waited >= 10000) {
            if (typeof onGiveUp === 'function') onGiveUp();
            return;
        }
        setTimeout(tick, 100);
    };
    setTimeout(tick, 0);
}
function routeSetEditor(leafId, editorId, opts) {
    const o = opts || {};
    if (isRouting || leafId !== currentLeafId || !ROUTE_EDITORS[leafId]) return;
    currentEditor = editorId == null ? null : editorId;
    const slug = _routeSlug(leafId, editorId, editorId == null ? '' : _routeTabSlug(leafId, editorId));
    const wasNew = currentSlug === _routeSlug(leafId, 'new');
    if (slug !== currentSlug) {
        currentSlug = slug;
        if (location.hash.slice(1) !== slug) {
            if (o.replace || (wasNew && editorId != null)) history.replaceState(null, '', location.pathname + location.search + '#' + slug);
            else {
                mobileNav.willPush(location.hash.slice(1));
                isApplyingHash = true;
                location.hash = slug;
            }
        }
    }
    const label = (editorId == null) ? null : (o.label || ROUTE_EDITORS[leafId].label(editorId));
    _updateBreadcrumb(ROUTE_LEAF_PARENT[leafId] || leafId, leafId, label);
}

// Single navigation entry point. opts.updateHash=false when the call already comes from the hash
// (hashchange, restore on load). Returns the resolved slug.
function activateGrpid(grpid, opts) {
    isRouting = true;
    try { return _activateGrpid(grpid, opts || {}); }
    finally { isRouting = false; }
}
function _activateGrpid(grpid, { updateHash = true, editor = null, tab = '', replace = false } = {}) {
    // In AP mode the setup wizard owns the screen until done or skipped: no navigation (route
    // restore in init(), hashchange, stray link) may hide it.
    if (isApMode && !window.__onboardingDone) return 'dashboard';
    if (!grpid || !get(grpid)) grpid = 'divHomePnl';
    let leafId = _resolveDefaultChild(grpid);
    // Equipment and Groups pages only hold sheets: without one, Habitation filtered on that kind.
    // The URL is replaced, or Back would bounce straight here.
    if ((leafId === 'divSomfyMotors' || leafId === 'divSomfyGroups') && editor == null && typeof habitation !== 'undefined') {
        habitation.arrive(leafId);
        grpid = leafId = 'divSomfyRooms';
        replace = true;
    }
    const topId = (leafId === 'divHomePnl') ? 'divHomePnl' : (ROUTE_LEAF_PARENT[leafId] || leafId);
    const isDashboard = (topId === 'divHomePnl');
    let activeEditor = null;

    // Before any DOM switch: a deep link must ask for login, not expose the page.
    if (!isDashboard && typeof security !== 'undefined' && !security.authenticated && security.type !== 0) {
        get('divContainer').addEventListener('afterlogin', () => {
            if (security.authenticated) activateGrpid(grpid, { updateHash, editor, tab });
        }, { once: true });
        security.authUser();
        return _routeSlug(leafId, editor, tab);
    }

    clearOverlays();

    if (isDashboard) {
        if (typeof security !== 'undefined' && security.type !== 0 && !security.authenticated) {
            const configOnly = (security.permissions & 0x01) === 0x01;
            if (!configOnly) {
                security.authUser();
                return 'dashboard';
            }
            // "Config only" security: the dashboard stays public.
            get('divUnauthenticated').style.display = 'none';
            get('divAuthenticated').style.display = '';
        }
        const divCfg = get('divConfigPnl'), header = get('appHeader');
        // divHomePnl is not shown here: only checkEmptyState() decides between it and divGetStarted,
        // once somfy.dataLoaded is known.
        if (header) header.style.display = '';
        if (divCfg) divCfg.style.display = 'none';
        somfy.checkEmptyState();
        if (sockIsOpen) socket.send('leave:0');
        general.setSecurityConfig({ type: 0, username: '', password: '', pin: '', permissions: 0 });
        somfy.showEditShade(false);
        somfy.showEditGroup(false);

        document.querySelectorAll('.nav-item[data-grpid], .nav-dash[data-grpid]').forEach(i => i.classList.toggle('active', i.getAttribute('data-grpid') === 'divHomePnl'));
        document.querySelectorAll('.nav-section[data-section]').forEach(s => s.classList.remove('active'));
        document.querySelectorAll('.sub-nav-item[data-grpid]').forEach(i => i.classList.remove('active'));
        document.querySelectorAll('.nav-section[data-section]').forEach(s => s.classList.remove('active'));

        currentLeafId = 'divHomePnl';
        _updateBreadcrumb('divHomePnl', null);
    } else {
        const wasClosed = window.getComputedStyle(get('divConfigPnl')).display === 'none';
        const divCfg = get('divConfigPnl'), divHome = get('divHomePnl'), header = get('appHeader');
        if (divHome) divHome.style.display = 'none';
        if (header) header.style.display = '';
        if (divCfg) divCfg.style.display = '';
        somfy.checkEmptyState();

        if (wasClosed) {
            if (sockIsOpen) socket.send('join:0');
            let overlay = ui.waitMessage(get('divSystemOptions'));
            if (overlay) {
                overlay.style.borderRadius = '5px';
                getJSON('/getSecurity', (err, sec) => {
                    overlay.remove();
                    if (err) ui.serviceError(err);
                    else general.setSecurityConfig(sec);
                });
            }
        }

        if (typeof somfy !== 'undefined') {
            somfy.showEditShade(false);
            somfy.showEditGroup(false);
        }
        if (topId === 'divNetworkSettings' && typeof wifi !== 'undefined') wifi.loadNetwork();

        document.querySelectorAll('.nav-item[data-grpid], .nav-dash[data-grpid]').forEach(i => i.classList.toggle('active', i.getAttribute('data-grpid') === (SIDEBAR_OWNER[leafId] || leafId)));
        const section = BREADCRUMB_PARENT[SIDEBAR_OWNER[leafId] || leafId] || '';
        document.querySelectorAll('.nav-section[data-section]').forEach(s => s.classList.toggle('active', s.getAttribute('data-section') === section));
        ['divHomePnl', ...ROUTE_TOP_LEVEL_IDS].forEach(id => {
            const panel = get(id);
            if (panel) panel.style.display = (id === topId) ? '' : 'none';
        });
        get('divSettingsPnl').style.display = (topId === 'divSettingsPnl') ? '' : 'none';
        if (topId === 'divSettingsPnl') mobileNav.syncMenu();

        document.querySelectorAll('.sub-nav-item[data-grpid]').forEach(i => i.classList.toggle('active', i.getAttribute('data-grpid') === (SIDEBAR_OWNER[leafId] || leafId)));
        document.querySelectorAll('.subtab-container > span[data-grpid]').forEach(t => {
            const id = t.getAttribute('data-grpid');
            t.classList.toggle('selected', id === leafId);
            const panel = get(id);
            if (panel) panel.style.display = (id === leafId) ? '' : 'none';
        });

        currentLeafId = leafId;
        if (ROUTE_EDITORS[leafId] && editor != null) activeEditor = editor;
        const tabs = ROUTE_TABS[leafId];
        if (tabs && !tabs.editor && activeEditor == null) tabs.select(tab);
        routeEditorTab = activeEditor == null ? '' : tab;
        routePageTab = activeEditor == null && !tabs ? tab : '';
        _updateBreadcrumb(topId, leafId, activeEditor == null ? null : ROUTE_EDITORS[leafId].label(activeEditor));
    }

    if (typeof somfy !== 'undefined') {
        // Reloaded from the device on each visit: an abandoned edit would otherwise survive and
        // show a value the board does not run.
        if (leafId === 'divTransceiverSettings') somfy.refreshRadio();
        somfy.syncFrameLogVisible();
        if (leafId === 'divScanFrequency') somfy.scanEnter();
        else somfy.scanLeave();
    }
    currentEditor = activeEditor;
    const slug = _routeSlug(leafId, activeEditor, activeEditor != null ? routeEditorTab : ROUTE_TABS[leafId] ? _routeTabSlug(leafId, null) : routePageTab);
    currentSlug = slug;
    if (updateHash && !replace && location.hash.slice(1) !== slug) {
        mobileNav.willPush(location.hash.slice(1) || 'dashboard');
        isApplyingHash = true;
        location.hash = slug;
    }
    else if ((!updateHash || replace) && location.hash.slice(1) !== slug) history.replaceState(null, '', location.pathname + location.search + '#' + slug);
    if (activeEditor != null) {
        const cfg = ROUTE_EDITORS[leafId];
        whenSomfyDataReady(() => { if (currentLeafId === leafId) cfg.open(activeEditor, { silentError: true }); }, () => routeSetEditor(leafId, null, { replace: true }));
    }
    return slug;
}

function bindNavigation() {
    mobileNav.bind();
    // Hero with a Details block: on mobile a menu (Details, Help) replaces the help button and block.
    const more = `<div class="hero-more overlayHeader-dropdown-container" onclick="event.stopPropagation();"><button type="button" class="gen-hero-help" aria-haspopup="menu" tr="OPTION" title="" onclick="somfy.toggleTileMenu(this);"><svg><use href="#svg-menuVertical"></use></svg></button>
        <div class="overlayHeader-dropdown-menu" role="menu"><div class="dropdown-item" role="menuitem" onclick="openHeroDetails(this);"><svg><use href="#svg-info"></use></svg><span tr="DETAILS"></span></div>
        <div class="dropdown-item" role="menuitem" onclick="this.parentElement.classList.remove('show'); openPageHelp();"><svg><use href="#svg-navHelp"></use></svg><span tr="HELP_THIS_PAGE"></span></div></div></div>`;
    document.querySelectorAll('.hero').forEach(h => h.insertAdjacentHTML('beforeend', h.querySelector('.hero-fold') ? more
        : `<button type="button" class="gen-hero-help" onclick="openPageHelp();" tr="HELP_THIS_PAGE" title=""><svg><use href="#svg-navHelp"></use></svg></button>`));
    document.querySelectorAll('.nav-item, .nav-dash, .sub-nav-item, .settings-row[data-grpid], .set-tile[data-grpid]').forEach(item => {
        item.addEventListener('click', (e) => {
            e.preventDefault();
            const grpid = item.getAttribute('data-grpid');
            if (grpid) confirmDiscardChanges(() => activateGrpid(grpid));
        });
    });
    const breadcrumb = get('divSectionBreadcrumb');
    if (breadcrumb) {
        const followBreadcrumb = (target) => {
            const el = target && target.closest ? target.closest('.section-breadcrumb-link') : null;
            const grpid = el ? el.getAttribute('data-grpid') : null;
            if (!grpid) return false;
            confirmDiscardChanges(() => activateGrpid(grpid));
            return true;
        };
        breadcrumb.addEventListener('click', (e) => { followBreadcrumb(e.target); });
        breadcrumb.addEventListener('keydown', (e) => {
            if (e.key !== 'Enter' && e.key !== ' ') return;
            if (followBreadcrumb(e.target)) e.preventDefault();
        });
    }
    window.addEventListener('hashchange', () => {
        if (isApplyingHash) { isApplyingHash = false; return; }
        const target = _parseRoute(location.hash);
        mobileNav.onBrowserNav(location.hash.slice(1));
        if (isDirty) {
            // A hashchange cannot be cancelled: restore the URL first, then ask.
            isApplyingHash = true;
            location.hash = currentSlug;
            confirmDiscardChanges(() => activateGrpid(target.grpid, { editor: target.editor, tab: target.tab }));
            return;
        }
        activateGrpid(target.grpid, { updateHash: false, editor: target.editor, tab: target.tab });
    });
}
function stepDeviceGpio(pinKey, direction, prefix, boardSelectId, isManualCallback, pinMaps) {
    const selBoard = get(boardSelectId);
    if (!selBoard) return;

    const isM = isManualCallback(parseInt(selBoard.value, 10));
    const el = get((isM ? 'input' : 'sel') + prefix + pinKey);
    if (!el) return;

    let newValue;

    if (isM) {
        let current = parseInt(el.value, 10);
        if (isNaN(current)) current = 0;

        let next = current + direction;
        const cm = (get('divContainer').getAttribute('data-chipmodel') || "").toLowerCase();
        const pm = pinMaps.find(x => x.name === cm) || { maxPins: 39 };

        if (next < 0 || next > pm.maxPins) return;

        el.value = next;
        newValue = next;

        const selPin = get(`sel${prefix}${pinKey}`);
        if (selPin) selPin.value = next;
    } else {
        const nextIndex = el.selectedIndex + direction;
        if (nextIndex < 0 || nextIndex >= el.options.length) return;

        el.selectedIndex = nextIndex;
        newValue = el.value;

        const inpP = get(`input${prefix}${pinKey}`);
        if (inpP) inpP.value = newValue;
    }
    el.dispatchEvent(new Event('change', { bubbles: true }));

    return newValue;
}

// --- Secret fields (password/PIN): the server only says whether a secret is set. A dummy mask is
// shown then, cleared on interaction; a field still masked means "unchanged" and sends ''.
const SECRET_DUMMY_CHAR = '•';
const SECRET_DUMMY_TEXT = SECRET_DUMMY_CHAR.repeat(10);

function initSecretField(input, hasValue) {
    if (!input) return;
    const eye = input.parentElement ? input.parentElement.querySelector('.password-eye') : null;
    const showDummy = () => {
        input.value = SECRET_DUMMY_TEXT;
        input.dataset.secretDummy = 'true';
        if (eye) eye.style.display = 'none';
    };
    const reveal = () => {
        if (input.dataset.secretDummy === 'true') {
            input.value = '';
            input.dataset.secretDummy = 'false';
            if (eye) eye.style.display = '';
        }
    };
    input.dataset.hadValue = hasValue ? 'true' : 'false';
    if (hasValue) showDummy();
    else clearSecretField(input);
    input.addEventListener('focus', reveal);
    input.addEventListener('input', reveal);
    input.addEventListener('blur', () => {
        // Left empty after clearing the mask: put the mask back rather than a misleading blank.
        if (input.dataset.hadValue === 'true' && input.dataset.secretDummy === 'false' && input.value === '') {
            showDummy();
        }
    });
}
// hadValue=false too, so the mask does not come back on blur.
function clearSecretField(input) {
    if (!input) return;
    const eye = input.parentElement ? input.parentElement.querySelector('.password-eye') : null;
    input.value = '';
    input.dataset.secretDummy = 'false';
    input.dataset.hadValue = 'false';
    if (eye) eye.style.display = '';
}
// initSecretField() adds listeners: once per field only.
function resetSecretField(input, hasValue) {
    if (!input) return;
    if (input.dataset.secretInit !== 'true') {
        input.dataset.secretInit = 'true';
        initSecretField(input, hasValue);
        return;
    }
    clearSecretField(input);
    if (hasValue) {
        input.value = SECRET_DUMMY_TEXT;
        input.dataset.secretDummy = 'true';
        input.dataset.hadValue = 'true';
        const eye = input.parentElement && input.parentElement.querySelector('.password-eye');
        if (eye) eye.style.display = 'none';
    }
}
function secretValue(input) {
    if (!input) return '';
    return input.dataset.secretDummy === 'true' ? '' : input.value;
}
function initSecretPinGroup(inputs, hasValue) {
    const list = Array.from(inputs || []);
    if (list.length === 0) return;
    const showDummy = () => {
        list.forEach(inp => { inp.value = SECRET_DUMMY_CHAR; inp.dataset.secretDummy = 'true'; });
    };
    const reveal = () => {
        if (list[0].dataset.secretDummy === 'true') {
            // All boxes cleared together (a PIN is typed again in full), focus left where it is.
            list.forEach(inp => { inp.value = ''; inp.dataset.secretDummy = 'false'; });
        }
    };
    list.forEach(inp => {
        inp.value = hasValue ? SECRET_DUMMY_CHAR : '';
        inp.dataset.secretDummy = hasValue ? 'true' : 'false';
        inp.dataset.hadValue = hasValue ? 'true' : 'false';
        inp.addEventListener('focus', reveal);
        inp.addEventListener('blur', () => {
            // Let focus land on the next box of the group before deciding the PIN was left.
            setTimeout(() => {
                const stillInGroup = list.includes(document.activeElement);
                const allEmpty = list.every(i => i.value === '');
                if (!stillInGroup && list[0].dataset.hadValue === 'true' && list[0].dataset.secretDummy === 'false' && allEmpty) {
                    showDummy();
                }
            }, 0);
        });
    });
}
function secretPinValue(inputs) {
    const list = Array.from(inputs || []);
    if (list.length === 0 || list[0].dataset.secretDummy === 'true') return '';
    return list.map(inp => inp.value || '').join('');
}

// --- gen- page sections (main.css) ----------------------------------------------------------
// Below 768 px section titles stick under the header: the rule line goes only on the one actually
// stuck, hence the scroll computation.
function bindGenSections(page) {
    const mq = window.matchMedia('(max-width: 767px)');
    let raf = 0;
    const stick = () => {
        raf = 0;
        const heads = page.querySelectorAll('.gen-sec-head');
        if (!mq.matches || !page.offsetParent) return heads.forEach(h => h.classList.remove('is-stuck'));
        const top = Math.max(0, ...['appHeader'].map(id => get(id)).filter(Boolean)
            .map(e => e.getBoundingClientRect().bottom));
        page.style.setProperty('--gen-stick-top', top + 'px');
        heads.forEach(h => {
            const r = h.getBoundingClientRect(), p = h.parentElement.getBoundingClientRect();
            h.classList.toggle('is-stuck', r.top <= top + 1 && r.bottom > top && p.top + 9 < r.top);
        });
    };
    const sections = () => { if (!raf) raf = requestAnimationFrame(stick); };
    window.addEventListener('scroll', sections, { passive: true });
    window.addEventListener('resize', sections);
    return sections;
}

// --- gen- page tabs ---------------------------------------------------------------------------
// Mobile: previous/next tab in the footer only when the tab is taller than the screen. Tabs sit on
// one scrolling line above a segmented bar, which alone stays stuck while scrolling (.is-min).
function genTabsVisible(strip) {
    // Computed display: a tab can be hidden by its attribute or by a class.
    return [...strip.querySelectorAll('.gen-tab')].filter(t => !t.hidden && getComputedStyle(t).display !== 'none');
}
function genTabsEdges(strip, names) {
    strip.classList.toggle('can-l', names.scrollLeft > 1);
    strip.classList.toggle('can-r', names.scrollLeft + names.clientWidth < names.scrollWidth - 1);
}
function genTabsSync(strip) {
    if (!strip) return;
    let names = strip.querySelector('.gen-tabs-names');
    if (!names) {
        names = document.createElement('div');
        names.className = 'gen-tabs-names';
        strip.querySelectorAll(':scope > .gen-tab').forEach(t => names.appendChild(t));
        strip.prepend(names);
        ['Left', 'Right'].forEach((dir, i) => {
            const b = document.createElement('button');
            b.type = 'button';
            b.className = 'gen-tabs-more ' + (i ? 'is-next' : 'is-prev');
            b.tabIndex = -1;
            b.setAttribute('aria-hidden', 'true');
            b.innerHTML = `<svg><use href="#svg-arrow${dir}"></use></svg>`;
            b.addEventListener('click', () => names.scrollBy({ left: (i ? 1 : -1) * names.clientWidth * 0.6, behavior: 'smooth' }));
            strip.appendChild(b);
        });
        names.addEventListener('scroll', () => genTabsEdges(strip, names), { passive: true });
    }
    const tabs = genTabsVisible(strip), cur = tabs.findIndex(t => t.classList.contains('selected'));
    const sel = tabs[cur], over = names.scrollWidth > names.clientWidth + 1;
    names.classList.toggle('is-overflow', over);
    const x = sel ? sel.getBoundingClientRect().left - names.getBoundingClientRect().left + names.scrollLeft : 0;
    if (sel && over) names.scrollLeft = x - (names.clientWidth - sel.offsetWidth) / 2;
    names.style.setProperty('--ink-x', x + 'px');
    names.style.setProperty('--ink-w', (sel ? sel.offsetWidth : 0) + 'px');
    genTabsEdges(strip, names);
    let bar = strip.querySelector('.gen-tabs-bar');
    if (!bar) {
        bar = document.createElement('span');
        bar.className = 'gen-tabs-bar';
        bar.setAttribute('aria-hidden', 'true');
        strip.appendChild(bar);
        bar.addEventListener('click', (e) => {
            const i = e.target.closest('i');
            if (i) genTabsVisible(strip)[+i.dataset.i]?.click();
        });
    }
    bar.innerHTML = tabs.map((t, i) => `<i data-i="${i}" class="${i === cur ? 'on' : ''}"></i>`).join('');
}
// Computed on each event, not in requestAnimationFrame, which is paused in a background tab.
window.addEventListener('scroll', () => {
    document.querySelectorAll('.gen-tabs').forEach(st => {
        if (!st.offsetParent) return;
        const top = parseFloat(getComputedStyle(st).top) || 0;
        st.classList.toggle('is-min', window.scrollY > 0 && st.getBoundingClientRect().top <= top + 0.5);
    });
}, { passive: true });
function bindGenTabs(ids) {
    const strip = get(ids.tabs), panels = get(ids.panels), pager = get(ids.pager);
    const tabs = () => Array.from(strip.querySelectorAll('.gen-tab')).filter(t => !t.hidden);
    let current = 0;
    const update = () => {
        if (!panels.offsetParent) return;
        genTabsSync(strip);
        const list = tabs(), pos = list.findIndex(t => parseInt(t.dataset.tab, 10) === current);
        [[ids.prev, pos - 1], [ids.next, pos + 1]].forEach(([id, n]) => {
            const btn = get(id);
            btn.hidden = n < 0 || n >= list.length;
            if (btn.hidden) return;
            btn.dataset.tab = list[n].dataset.tab;
            btn.querySelector('span').textContent = list[n].textContent;
        });
        pager.hidden = panels.getBoundingClientRect().bottom + window.scrollY <= window.innerHeight;
    };
    const show = (i) => {
        if (!tabs().some(t => parseInt(t.dataset.tab, 10) === i)) return false;
        current = i;
        // Hidden tabs included: one left "selected" would show up selected next to the real one.
        strip.querySelectorAll('.gen-tab').forEach(t => {
            const on = parseInt(t.dataset.tab, 10) === i;
            t.classList.toggle('selected', on);
            t.setAttribute('aria-selected', on ? 'true' : 'false');
            // Scroll the strip only, never the page.
            if (on && strip.scrollWidth > strip.clientWidth) strip.scrollLeft = t.offsetLeft - strip.offsetLeft - (strip.clientWidth - t.offsetWidth) / 2;
        });
        panels.querySelectorAll(':scope > [data-tab]').forEach(p => { p.hidden = parseInt(p.dataset.tab, 10) !== i; });
        genTabsSync(strip);
        update();
        if (ids.route) routeSyncTab(ids.route, !!ids.editor);
        if (ids.onShow) ids.onShow(i);
        return true;
    };
    strip.addEventListener('click', (e) => {
        const tab = e.target.closest('.gen-tab');
        if (tab) show(parseInt(tab.dataset.tab, 10));
    });
    [ids.prev, ids.next].forEach(id => get(id).addEventListener('click', (e) => {
        show(parseInt(e.currentTarget.dataset.tab, 10));
        const reduce = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
        window.scrollTo({ top: 0, behavior: reduce ? 'auto' : 'smooth' });
    }));
    if (window.ResizeObserver) new ResizeObserver(update).observe(panels);
    window.addEventListener('resize', update);
    const select = (slug) => {
        const t = slug && tabs().find(x => x.dataset.slug === slug);
        show(parseInt((t || tabs()[0]).dataset.tab, 10));
    };
    const slug = () => {
        const list = tabs(), t = list.find(x => parseInt(x.dataset.tab, 10) === current);
        return t && t !== list[0] ? t.dataset.slug || '' : '';
    };
    const api = { show, update, select, slug, editor: !!ids.editor, current: () => current };
    if (ids.route) ROUTE_TABS[ids.route] = api;
    const pending = !ids.editor && ids.route && ids.route === currentLeafId ? routePageTab : '';
    if (pending) routePageTab = '';
    select(pending);
    return api;
}
function genTabSlug(stripId, i) {
    return get(stripId)?.querySelector(`.gen-tab[data-tab="${i}"]`)?.dataset.slug || '';
}

// nth-of-type (main.css) also counts tiles hidden by JS: .gen-span replaces that rule here.
function genGridSpan(grid) {
    grid.classList.add('js-span');
    const tiles = [...grid.children].filter(e => e.tagName === 'DIV');
    tiles.forEach(t => t.classList.remove('gen-span'));
    const vis = tiles.filter(t => getComputedStyle(t).display !== 'none');
    if (vis.length % 2) vis[vis.length - 1].classList.add('gen-span');
}

function pinSafetyBlock(id) {
    return `<div class="pin-safety">
    <div class="genmod-note is-danger"><svg><use href="#svg-warning"></use></svg><div><b>${tr('PIN_SAFETY_TITLE')}</b><span>${tr('PIN_SAFETY_DESC')}</span></div></div>
    <label class="gen-row" for="${id}">
    <span class="gen-row-text"><b>${tr('PIN_SAFETY_CHECK')}</b><span>${tr('PIN_SAFETY_CHECK_DESC')}</span></span>
    <span class="gen-seg gen-seg-bool"><input id="${id}" type="checkbox"><span class="gen-seg-yes">${tr('BT_YES')}</span><span class="gen-seg-no">${tr('BT_NO')}</span></span>
    </label></div>`;
}
function genModalState(keyLabel, value, note = '') {
    return `<span class="genmod-state-key">${keyLabel}</span>
    <span class="genmod-state-val">${value}${note ? `<small>${note}</small>` : ''}</span>`;
}
// genmod- window shell (overlays.css). `o.id` prefixes the parts rewritten later: <id>State, <id>Hint.
function genModalShell(o) {
    const close = () => `<button type="button" class="genmod-close" data-genmod-close
    aria-label="${tr('BT_CLOSE')}"><svg><use href="#svg-closeOverlay"></use></svg></button>`;
    return `
    <section class="genmod-side${o.skin ? ' hero-skin" data-obj="' + o.skin : o.obj ? '" data-obj="' + o.obj : ''}"${o.sys ? ' data-sys' : ''}>
    <svg class="genmod-side-icon"><use href="#${o.icon}"></use></svg>
    <div>
    <h2 class="genmod-side-title">${tr(o.titleKey)}</h2>
    <p class="genmod-side-desc">${tr(o.descKey)}</p>
    </div>
    ${/* Here and not at the end of the section: on tablet the grid expects it in column 3 of
         row 1, and the state below spans the full width. */ ''}
    ${close()}
    <div class="genmod-state" id="${o.id}State">${genModalState(o.stateKey, o.stateValue, o.stateNote)}</div>
    ${o.sideExtra || ''}
    </section>
    <div class="genmod-main">
    <div class="genmod-head"><span class="genmod-head-title">${tr(o.sectionKey)}</span>${close()}</div>
    <div class="genmod-body">${o.bodyHtml}</div>
    <div class="genmod-foot">
    <span class="genmod-foot-hint" id="${o.id}Hint">${tr(o.hintKey)}</span>
    <div class="genmod-foot-btns" id="${o.footId}"></div>
    </div>
    </div>`;
}
// Panel header (overlays.css). title/desc are HTML: escape user values.
// o: icon | media, obj, tone ('bad'...), title, desc, id (of the title), close, center (mobile),
// lead (before the badge).
function panelHead(o) {
    const media = o.media === false ? '' : `<span class="hero-media${o.tone ? ' is-' + o.tone : ''}"${o.obj ? ` data-obj="${o.obj}"` : ''}>${o.media || `<svg><use href="#${o.icon}"></use></svg>`}</span>`;
    return `<div class="side-panel-head${o.center ? ' is-center' : o.media === false || o.tools || o.lead ? '' : ' is-row'}">${o.lead || ''}${media}
    <div class="side-panel-texts"><h2${o.id ? ` id="${o.id}"` : ''}>${o.title}</h2>${o.desc ? `<p class="side-panel-desc">${o.desc}</p>` : ''}</div>
    ${o.tools || ''}${o.close ? `<button type="button" class="genmod-close" close data-close aria-label="${escAttr(tr('BT_CLOSE'))}"><svg><use href="#svg-closeOverlay"></use></svg></button>` : ''}</div>`;
}
// Copy of the hero's folded block, ids removed (the page keeps its live ones); any button in the
// panel closes it before acting.
function openHeroDetails(item) {
    const h = item.closest('.hero'), body = h.querySelector('.hero-fold-body').cloneNode(true);
    item.parentElement.classList.remove('show');
    body.querySelectorAll('[id]').forEach(e => e.removeAttribute('id'));
    body.querySelectorAll('button, a').forEach(e => e.setAttribute('data-close', ''));
    const div = document.createElement('div');
    div.className = 'side-panel-overlay';
    div.innerHTML = `<aside class="side-panel" role="dialog" aria-modal="true">${panelHead({
        icon: (h.querySelector('.hero-media use')?.getAttribute('href') || '#svg-info').slice(1), obj: h.dataset.obj,
        title: escHtml((h.querySelector('.hero-title') || {}).textContent || ''), desc: tr('DETAILS'), close: true })}
        <div class="side-panel-body"></div></aside>`;
    div.querySelector('.side-panel-body').appendChild(body);
    openSidePanel(div);
}
function openSidePanel(div) {
    const close = () => {
        if (div.dataset.closing) return;
        div.dataset.closing = 'true';
        document.removeEventListener('keydown', onKey);
        div.classList.remove('open');
        setTimeout(() => div.remove(), 250);
    };
    const onKey = (e) => { if (e.key === 'Escape') close(); };
    document.addEventListener('keydown', onKey);
    div.addEventListener('click', (e) => { if (e.target === div || e.target.closest('[data-close]')) close(); });
    get('divContainer').appendChild(div);
    void div.offsetWidth;
    div.classList.add('open');
    return close;
}
// Called by setOverlayLock/clearOverlayLock: close and import controls stop responding.
function genModalBusy(div, busy) {
    if (!div || !div.querySelector('.genmod-window')) return;
    div.querySelectorAll('.genmod-close').forEach(b => { b.disabled = !!busy; });
    div.querySelectorAll('.icon-pack-import, .file-drop').forEach(e => { e.style.display = busy ? 'none' : ''; });
}

function fileDropZone(inputId, titleKey, titleId = '') {
    return `<label for="${inputId}" class="file-drop">
    <svg><use href="#svg-upload"></use></svg>
    <b class="file-drop-title"${titleId ? ` id="${titleId}"` : ''}>${tr(titleKey)}</b>
    <span class="file-drop-hint">${tr('FILE_DROP_HINT')}</span>
    </label>`;
}

(() => {
    const zoneOf = e => e.target instanceof Element ? e.target.closest('.file-drop') : null;
    document.addEventListener('dragover', e => {
        const z = zoneOf(e);
        if (!z) return;
        e.preventDefault();
        e.dataTransfer.dropEffect = 'copy';
        z.classList.add('is-over');
    });
    document.addEventListener('dragleave', e => {
        const z = zoneOf(e);
        if (z && !z.contains(e.relatedTarget)) z.classList.remove('is-over');
    });
    document.addEventListener('drop', e => {
        const z = zoneOf(e);
        if (!z) return;
        e.preventDefault();
        z.classList.remove('is-over');
        const input = document.getElementById(z.htmlFor);
        if (!input || !e.dataTransfer.files.length) return;
        const dt = new DataTransfer();
        dt.items.add(e.dataTransfer.files[0]);
        input.files = dt.files;
        input.dispatchEvent(new Event('change', { bubbles: true }));
    });
})();

document.addEventListener('click', () => {
    document.querySelectorAll('.overlayHeader-dropdown-menu.show').forEach(menu => menu.classList.remove('show'));
});

// Help tooltip: one shared position:fixed element on <body>, since the containers of the icons
// clip their overflow. Triggers:
//   - data-tooltip-text="<html>"      already resolved content
//   - data-tooltip-tr="KEY1,KEY2"     tr() keys, joined by a blank line
//   - data-tooltip-title / data-tooltip-title-tr   optional title
//   - data-tooltip-href / data-tooltip-href-tr / data-tooltip-href-label   optional link
let appTooltipHideTimer = null;
let appTooltipTrigger = null;
function getAppTooltipEl() {
    let pop = get('appTooltipPortal');
    if (!pop) {
        pop = document.createElement('div');
        pop.id = 'appTooltipPortal';
        pop.className = 'app-tooltip app-tooltip-portal';
        pop.innerHTML = '<div class="app-tooltip-title"></div><div class="app-tooltip-body"></div>';
        // Moving from the trigger to the bubble must not close it.
        pop.addEventListener('mouseenter', () => {
            if (appTooltipHideTimer) { clearTimeout(appTooltipHideTimer); appTooltipHideTimer = null; }
        });
        pop.addEventListener('mouseleave', () => hideAppTooltip());
        document.body.appendChild(pop);
    }
    return pop;
}
function hideAppTooltip() {
    const pop = get('appTooltipPortal');
    if (pop) pop.classList.remove('open');
    appTooltipTrigger = null;
}
function showAppTooltip(triggerEl) {
    const titleTr = triggerEl.getAttribute('data-tooltip-title-tr');
    const title = titleTr ? tr(titleTr) : (triggerEl.getAttribute('data-tooltip-title') || '');
    const textTr = triggerEl.getAttribute('data-tooltip-tr');
    const text = textTr
        ? textTr.split(',').map(k => tr(k.trim())).join('<br><br>')
        : (triggerEl.getAttribute('data-tooltip-text') || '');
    if (!text) return;
    const href = triggerEl.getAttribute('data-tooltip-href');
    const hrefTr = triggerEl.getAttribute('data-tooltip-href-tr');
    const hrefLabel = hrefTr ? tr(hrefTr) : (triggerEl.getAttribute('data-tooltip-href-label') || href);
    const link = href
        ? `<a class="app-tooltip-link" href="${href}" target="_blank" rel="noopener noreferrer">${hrefLabel}<svg class="app-tooltip-link-icon"><use href="#svg-linkOut"></use></svg></a>`
        : '';
    const pop = getAppTooltipEl();
    pop.querySelector('.app-tooltip-title').innerHTML = title;
    pop.querySelector('.app-tooltip-body').innerHTML = text + link;
    pop.classList.remove('open');
    pop.style.left = '-9999px';
    pop.style.top = '-9999px';
    pop.classList.add('open');
    appTooltipTrigger = triggerEl;

    const rect = triggerEl.getBoundingClientRect();
    const popRect = pop.getBoundingClientRect();
    const margin = 8;
    let left = rect.left;
    const maxLeft = window.innerWidth - popRect.width - margin;
    if (left > maxLeft) left = Math.max(margin, maxLeft);
    let top = rect.bottom + 10, arrow = 'up';
    if (top + popRect.height > window.innerHeight - margin) {
        top = rect.top - popRect.height - 10;
        arrow = 'down';
    }
    pop.style.setProperty('--arrow-x', `${Math.max(8, rect.left - left + rect.width / 2 - 6)}px`);
    pop.setAttribute('data-arrow', arrow);
    pop.style.left = `${left}px`;
    pop.style.top = `${top}px`;
}
function bindAppTooltips() {
    document.addEventListener('mouseover', (e) => {
        const el = e.target.closest('[data-tooltip-text], [data-tooltip-tr]');
        if (!el || el.contains(e.relatedTarget)) return;
        if (appTooltipHideTimer) { clearTimeout(appTooltipHideTimer); appTooltipHideTimer = null; }
        showAppTooltip(el);
    });
    document.addEventListener('mouseout', (e) => {
        const el = e.target.closest('[data-tooltip-text], [data-tooltip-tr]');
        if (!el || el.contains(e.relatedTarget)) return;
        appTooltipHideTimer = setTimeout(hideAppTooltip, 150);
    });
    // Bubble phase on purpose: in capture phase, a stopPropagation here would swallow the
    // backdrop clicks that close overlays. A trigger nested in a clickable element stops
    // propagation on itself (index.html).
    document.addEventListener('click', (e) => {
        const el = e.target.closest('[data-tooltip-text], [data-tooltip-tr]');
        if (!el) {
            if (!e.target.closest('#appTooltipPortal')) hideAppTooltip();
            return;
        }
        if (appTooltipTrigger === el) hideAppTooltip();
        else showAppTooltip(el);
    });
}
// trOr: this banner can show during git.lockFS, when /lang does not answer.
let tLostCount = null;
function showSocketLost(ms) {
    clearInterval(tLostCount);
    document.body.classList.add('is-offline');
    let left = Math.ceil(ms / 1000);
    const el = ui.banner({
        id: 'socketLost',
        first: true,
        closable: false,
        title: trOr('ERR_SOCKET_LOST', 'The device is not responding.'),
        text: trOr('ERR_SOCKET_RETRY_IN', 'Retrying in {N} s.').replace('{N}', `<span class="banner-count">${left}</span>`),
        actions: [{ label: trOr('BT_RETRY', 'Retry'), onClick: () => { clearInterval(tLostCount); reopenSocket(); } }]
    });
    tLostCount = setInterval(() => {
        left = Math.max(0, left - 1);
        const c = el.querySelector('.banner-count');
        if (c) c.textContent = left;
        if (!left) clearInterval(tLostCount);
    }, 1000);
}
function hideSocketLost() {
    clearInterval(tLostCount);
    ui.closeBanner('socketLost');
    document.body.classList.remove('is-offline');
}
async function reopenSocket() {
    if (tConnect) clearTimeout(tConnect);
    tConnect = null;
    await initSockets();
}
async function init() {
    remotePacks.loadInstalled();
    await security.init();
    general.init();
    wifi.init();
    somfy.init();
    mqtt.init();
    firmware.init();


    bindNavigation();
    bindAppTooltips();
    // replaceState: no extra history entry on first load.
    const initialRoute = _parseRoute(location.hash);
    const resolvedSlug = activateGrpid(initialRoute.grpid, { updateHash: false, editor: initialRoute.editor, tab: initialRoute.tab });
    if (location.hash.slice(1) !== resolvedSlug) {
        history.replaceState(null, '', location.pathname + location.search + '#' + resolvedSlug);
    }

    // socket.onopen skips protected data before login: load it once a login succeeds.
    get('divContainer').addEventListener('afterlogin', (evt) => {
        if (!evt.detail || !evt.detail.authenticated || !sockIsOpen) return;
        (async () => {
            await general.loadGeneral();
            await wifi.loadNetwork();
            await somfy.loadSomfy();
            await mqtt.loadMQTT();
        })();
    });
}
