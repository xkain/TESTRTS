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
    // Une attente déjà posée (redémarrage, fin de mise à jour) garde son texte et ses étapes
    // jusqu'au retour de l'appareil ; connexion perdue après chargement : le bandeau suffit.
    if (!document.querySelector('.socket-wait') && !document.body.classList.contains('is-offline'))
        ui.waitMessage(get('divContainer'), 'WAIT_MSG_CONNECTING').classList.add('socket-wait');
    let host = isDevHost ? hst : window.location.hostname;
    try {
        const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
        const port = window.location.protocol === 'https:' ? '' : ':8080';
        // Clé de session passée dans l'URL de la poignée de main : le serveur l'exige désormais
        // (cf. socketHandshakeAuthorized() dans Sockets.cpp) parce que la socket diffuse l'état
        // complet des équipements, adresse de télécommande comprise. L'API WebSocket du navigateur
        // n'accepte aucun en-tête personnalisé, l'URL est donc le seul véhicule possible.
        // Chaîne vide tant qu'aucune connexion n'est requise (sécurité None ou "config seule") :
        // le serveur laisse alors passer, exactement comme /shades.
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
            // Socket remplacée entre-temps : la fermer, sinon chaque reconnexion en garde une de plus.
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
                    // Le serveur protège désormais les réglages réseau/MQTT/config par une authentification :
                    // on ne précharge que ce que la politique de sécurité autorise à cet instant, pour éviter
                    // des erreurs 401 visibles avant une éventuelle connexion.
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
            // Page déjà chargée et coupure non voulue (3000 = redémarrage demandé) : bandeau.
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
                            // Ce message n'est affiché que si le pool est RÉELLEMENT plein (relu à
                            // CET instant, pas repris du /loginContext du démarrage qui n'aurait
                            // plus de sens ici) : un diagnostic faux enverrait fermer des onglets
                            // qui n'existent pas.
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
                                .catch(() => { /* appareil injoignable : surtout ne rien affirmer */ });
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
    // Déclenche la transition d'entrée (.overlay-entered, cf. overlays.css) -- PAS dans le même
    // tick que l'insertion, sinon le navigateur peut fusionner l'état initial (opacity:0...) et
    // l'état final dans le même recalcul de style et sauter la transition (l'élément ne serait
    // jamais peint dans son état de départ). Un seul requestAnimationFrame ne suffit pas à
    // garantir cette peinture intermédiaire (le callback peut s'exécuter avant que le navigateur
    // n'ait effectivement appliqué le style de départ). La lecture de offsetWidth force un reflow
    // synchrone qui garantit que le style de départ est bien calculé/peint AVANT l'ajout de la
    // classe, de façon déterministe.
    void div.offsetWidth;
    div.classList.add('overlay-entered');
}

const closeOverlay = (div, callback) => {
    if (!div) return;

    div.classList.add('overlay-exit');

    setTimeout(() => {
        div.remove();

        // Modale encore active, en excluant celle qui finit de s'animer.
        const remainingModal = document.querySelector('.modal-overlay:not(.overlay-exit)');

        if (!remainingModal) {
            document.body.classList.remove('modal-open');
        }

        if (typeof div._onClosed === 'function') div._onClosed();
        if (typeof callback === 'function') callback();
    }, 300);
};
function handleMobileDismiss(handleElement) {
    const topOverlay = handleElement.closest('.modal-overlay, .inst-overlay');
    if (topOverlay) {
        requestCloseOverlay(topOverlay);
    }
}

// Fermeture au clic sur le fond (façon Facebook) : un clic qui n'atterrit PAS dans la vraie zone
// de contenu (.message-content pour .modal-overlay, .instructions-content pour .inst-overlay)
// ferme l'overlay -- même logique de sortie que le bouton Annuler/[close]/glisser-pour-fermer
// ci-dessus, donc même passage par requestCloseOverlay() (confirmation si modifications en cours
// OU action bloquante en vol -- cf. section VERROUILLAGE plus bas) si nécessaire.
// Exclusions volontaires : les alertes critiques (confirmation/erreur/info -- ui.dialog() et
// ses appelants) ne doivent jamais se fermer par accident au clic extérieur ; elles se reconnaissent à la classe .msg-alert, posée par ces
// fonctions dans 30-ui-binder.js.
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
        // Un overlay verrouillé en dur (MAJ OTA, restauration de fichier...) survit à un
        // nettoyage global de navigation (changement d'onglet/panneau, cf. activateGrpid) -- le
        // supprimer silencieusement ici serait exactement le problème qu'on cherche à éviter par
        // ailleurs (l'action continue en arrière-plan sans plus aucun retour visuel).
        if (el.dataset.lockMode === 'hard') return;
        el.remove();
    }));
    document.body.classList.remove('modal-open');
}

// Pilote le remplissage visuel (.slider-progress) des sliders ".md3-range-input" -- le
// <input type="range"> natif est invisible (opacity:0 en CSS) et ne sert plus qu'à
// l'interaction, tout le rendu passe par ce div normal (aucune dépendance à un
// pseudo-élément spécifique à un moteur, donc rendu garanti identique partout).
// À appeler sur chaque 'input' (glisser) ET après toute affectation programmatique de
// la valeur (cf. ui.setValue() case 'range').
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

function syncSliderProgress(el) {
    const progress = el.previousElementSibling;
    if (!progress || !progress.classList.contains('slider-progress')) return;

    const min = parseFloat(el.min) || 0;
    const max = parseFloat(el.max) || 100;
    const pct = max > min ? ((parseFloat(el.value) - min) / (max - min)) * 100 : 0;
    const clampedPct = Math.min(100, Math.max(0, pct));

    // Met à jour le width et la variable CSS pour la compensation exacte
    progress.style.width = `${clampedPct}%`;
    progress.style.setProperty('--pct', clampedPct);

    // Bulle de valeur (sliders data-bubble="true" uniquement) : sans effet hors d'un geste en
    // cours, cf. updateSliderBubble() plus bas.
    updateSliderBubble(el);
}

// Marque un slider comme "en cours de manipulation" par l'utilisateur (doigt/souris sur le
// curseur), pour que les rafraîchissements poussés par le firmware ne lui arrachent pas le curseur
// des doigts en plein geste -- cf. procShadeState() dans 70-somfy.js, qui consulte dataset.dragging.
//
// Ce drapeau NE DOIT PAS être déduit de document.activeElement : un <input type=range> reste
// l'élément actif bien après le relâchement (jusqu'au clic/Tab suivant), donc le gel se prolongeait
// indéfiniment et bloquait toute mise à jour ultérieure -- dont l'incrémentation en direct pendant
// le mouvement réel de l'équipement.
// `fromKeyboard` distingue la voie clavier (onkeydown) de la voie pointeur (onpointerdown) : elles
// n'ont pas le même rythme, et la bulle de valeur ne se referme donc pas de la même façon (cf.
// sliderDragEnd).
function sliderDragStart(el, fromKeyboard) {
    el.dataset.dragging = 'true';
    showSliderBubble(el, fromKeyboard);
}
function sliderDragEnd(el) {
    el.dataset.dragging = 'false';
    if (_sliderBubbleOwner !== el) return;
    // Au clavier, chaque appui sur une flèche produit un keydown/keyup complet : masquer
    // immédiatement ferait clignoter la bulle touche par touche. Le délai est annulé par l'appui
    // suivant (showSliderBubble), et la bulle garde entre-temps la dernière valeur demandée.
    if (_sliderBubbleKeyboard) {
        if (_sliderBubbleHideTimer) clearTimeout(_sliderBubbleHideTimer);
        _sliderBubbleHideTimer = setTimeout(hideSliderBubble, 600);
        return;
    }
    hideSliderBubble();
}

// Filet de sécurité INDISPENSABLE : un <input type=range> ne reçoit PAS l'évènement 'pointerup'
// lorsque le geste se termine en dehors de ses limites (vérifié : seul window le voit, l'input ne
// reçoit que pointerdown + input). Or relâcher hors du slider est le cas NOMINAL, pas le cas
// tordu -- pour viser 100% on glisse naturellement au-delà du bord droit. Un handler onpointerup
// posé sur l'élément seul laissait donc dataset.dragging bloqué à 'true' une fois sur deux, d'où
// un comportement en apparence aléatoire (tantôt animé, tantôt figé). On écoute donc la fin de
// geste au niveau window, en phase de capture, et on relâche TOUS les sliders encore marqués.
['pointerup', 'pointercancel'].forEach(evt => {
    window.addEventListener(evt, () => {
        document.querySelectorAll('[data-dragging="true"]').forEach(el => sliderDragEnd(el));
    }, true);
});

// =========================================================================
// SECTION : BULLE DE VALEUR DES SLIDERS
// =========================================================================
// Tant qu'il déplace le curseur, l'utilisateur a le doigt (ou le pointeur) DESSUS et ne voit donc
// aucun chiffre : il vise à l'aveugle et ne découvre la valeur qu'après le relâchement, une fois la
// commande déjà partie. Cette bulle affiche le pourcentage visé juste au-dessus du curseur, pendant
// tout le geste.
//
// UN SEUL élément partagé, ajouté au <body> et positionné en JS (position:fixed) -- exactement le
// patron de .app-tooltip-portal plus bas, et pour la même raison, ici cumulée
// trois fois : .slider-wrapper, .carousel-viewport ET .somfyShadeCtl sont tous en overflow:hidden,
// une bulle enfant du slider y serait rognée bien avant d'atteindre le bord de la carte.
//
// N'apparaît QUE sur les sliders portant data-bubble="true" : ceux du positionneur MY et des
// plannings affichent déjà leur pourcentage à côté d'eux (.positioner-val, spanScheduleTargetPos),
// la bulle y ferait doublon.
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

// Abscisse du curseur VISIBLE, déduite de la valeur et non du rectangle de .slider-progress : ce
// div porte une transition de largeur (0.1s, cf. base.css), le lire ferait traîner la bulle derrière
// le doigt. On reproduit donc sa géométrie, qui diffère selon la variante :
//  - slider standard : trait blanc de 4px collé au bord droit du remplissage, précédé de 3px de
//    padding et 3px de marge -- son centre tombe 8px avant ce bord ;
//  - .tilt-slider : pilule de 14px centrée PILE sur ce bord droit, lui-même borné à 7px de chaque
//    extrémité (min-width/max-width).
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

    // La pastille est centrée sur le curseur (translateX(-50%)) : une carte collée au bord de
    // l'écran la ferait donc sortir d'une demi-largeur, d'où le bornage à la fenêtre.
    const half = _sliderBubbleW / 2;
    const left = Math.min(Math.max(x, margin + half), Math.max(margin + half, window.innerWidth - margin - half));
    bubble.style.left = `${Math.round(left)}px`;

    // Au-dessus du slider par défaut ; bascule en dessous s'il n'y a pas la place en haut de
    // fenêtre (même logique que showAppTooltip).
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
    // Mesure à l'ouverture SEULEMENT : la position est ensuite recalculée à chaque 'input' (jusqu'à
    // ~60 fois par seconde) et y relire offsetWidth/offsetHeight forcerait un calcul de mise en page
    // à chaque trame. La largeur ne dépend que du nombre de chiffres, on ne la reprend donc que
    // lorsqu'il change (cf. updateSliderBubble).
    _sliderBubbleW = bubble.offsetWidth;
    _sliderBubbleH = bubble.offsetHeight;
    _sliderBubbleLen = bubble.textContent.length;
    positionSliderBubble(el);
}

// Appelée par syncSliderProgress(), donc à chaque 'input' du geste -- mais aussi à chaque
// affectation programmatique de la valeur (procShadeState, ui.setValue...), d'où le garde-fou.
function updateSliderBubble(el) {
    // dataset.dragging repasse à 'false' AVANT que commitSliderTarget() ne replace le curseur sur
    // la position réelle (cf. 70-somfy.js) : sans cette condition, une bulle encore affichée
    // afficherait brusquement l'ancienne valeur au relâchement, soit l'inverse exact de son but.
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

// Une bulle en position:fixed ne suit pas son slider si la page bouge sous elle -- ce qui arrive
// bel et bien en tactile, où un geste à dominante verticale démarré sur le slider fait défiler le
// dashboard. Capture, pour attraper aussi les conteneurs défilants intermédiaires ; sans bulle
// ouverte, le rappel ne fait rien.
['scroll', 'resize'].forEach(evt => {
    window.addEventListener(evt, () => {
        if (_sliderBubbleOwner) positionSliderBubble(_sliderBubbleOwner);
    }, { passive: true, capture: true });
});

// =========================================================================
// SECTION : PROTECTION CONTRE LA PERTE DE MODIFICATIONS NON ENREGISTRÉES
// =========================================================================
// Plusieurs conteneurs peuvent être suivis en parallèle : au chargement, Général/Réseau/MQTT/Radio
// se peuplent quasiment en même temps (chacun appelle watchDirty() dans son propre callback), donc
// un unique conteneur "actif" écraserait les précédents avant même que l'utilisateur ne touche à
// rien. isDirty reste un drapeau global unique (recalculé), mais l'écoute est additive par conteneur.
let isDirty = false;
const _dirtyWatchContainers = new Set();

// N'ajoute/enlève JAMAIS de classe sur un parent : seul l'élément modifié reçoit .is-dirty. La mise
// en évidence d'un conteneur englobant est entièrement déléguée au CSS (voir base.css, règle
// .dirty-target:has(.is-dirty)) -- à placer manuellement dans le HTML sur les blocs voulus.
function _markDirty(evt) {
    const el = evt.target;
    if (!el || !el.classList) return;
    el.classList.add('is-dirty');
    isDirty = true;
}
function _recomputeIsDirty() {
    isDirty = !!document.querySelector('.is-dirty');
}

/**
 * Attache une écoute déléguée sur `container` : toute saisie/changement utilisateur sur un champ
 * (input/select/textarea, y compris les cases à cocher et sliders) à l'intérieur marque l'état
 * "modifié" et ajoute .is-dirty sur ce champ précis. À appeler UNE FOIS le formulaire rempli avec
 * ses valeurs actuelles (ui.toElement...), pour ne pas marquer "modifié" le simple remplissage
 * programmatique. Un même conteneur peut être réutilisé d'une ouverture à l'autre (même div pour
 * chaque équipement édité) : on repart alors d'un état visuel propre, sans dupliquer l'écoute.
 * @param {Element} container
 */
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
// Le compteur de la page Général lit les .is-dirty : il doit suivre tout nettoyage, y compris
// "Quitter sans enregistrer" depuis une autre page.
function _notifyDirtyCount() {
    if (typeof general !== 'undefined' && general.initialized) general.updateDirtyCount();
    if (typeof wifi !== 'undefined' && wifi.initialized) wifi.updateDirtyCount();
    if (typeof mqtt !== 'undefined' && mqtt.initialized) mqtt.updateDirtyCount();
    if (typeof somfy !== 'undefined' && somfy._radioSaveBar) somfy.updateRadioDirty();
}
// À appeler après une sauvegarde réussie ou un clic explicite sur Annuler/Fermer (Quitter sans
// enregistrer inclus). Sans argument : remet à zéro l'état visuel ET l'alerte pour TOUS les
// conteneurs suivis. Avec un `container` : ne nettoie que celui-ci puis recalcule isDirty/l'alerte
// -- indispensable quand un formulaire peut s'ouvrir par-dessus un autre encore non enregistré
// (ex: création de pièce à la volée depuis l'édition d'un équipement/groupe) : sauvegarder/annuler la
// pièce ne doit pas effacer les modifications en attente du formulaire parent resté ouvert derrière.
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

/**
 * Si isDirty, affiche une modale de confirmation ("Modifications non enregistrées") avant
 * d'exécuter onLeave ; sinon exécute onLeave immédiatement. onLeave n'est appelé que si
 * l'utilisateur choisit "Quitter sans enregistrer" (isDirty est alors réinitialisé avant).
 * onStay (optionnel) s'exécute si l'utilisateur choisit "Annuler" (reste sur la page) -- dans ce
 * cas l'alerte visuelle (niveau 2, orange) N'EST PAS retirée : elle doit rester affichée tant que
 * les modifications ne sont ni enregistrées ni abandonnées.
 * @param {Function} onLeave
 * @param {Function} [onStay]
 * @param {Object} [options]
 * @param {boolean} [options.force] - Affiche l'avertissement même si isDirty est false. Réservé
 *   aux verrous d'action en cours (cf. overlayLockGuard), où il n'y a aucun champ de formulaire
 *   à suivre via watchDirty().
 * @param {string} [options.titleKey] - Clé de traduction du titre (défaut : PROMPT_UNSAVED_TITLE).
 * @param {string} [options.msgKey] - Clé de traduction du message (défaut : PROMPT_UNSAVED_MSG).
 * @param {string} [options.icon] - Icône de la fenêtre (défaut : celle de son niveau).
 */
function confirmDiscardChanges(onLeave, onStay, options) {
    const opts = options || {};
    const scope = opts.scope || null;
    const scopeDirty = scope ? !!scope.querySelector('.is-dirty') : isDirty;
    if (!scopeDirty && !opts.force) { onLeave(); return; }
    // Passage au niveau 2 (avertissement) : la simple tentative de sortie escalade la mise en
    // évidence, même si l'utilisateur annule ensuite -- il doit repérer immédiatement les champs
    // à traiter s'il retente de quitter. Sans objet pour un avertissement "force" hors formulaire.
    if (scopeDirty) document.body.classList.add('dirty-alerted');
    const titleKey = opts.titleKey || 'PROMPT_UNSAVED_TITLE';
    const msgKey = opts.msgKey || 'PROMPT_UNSAVED_MSG';
    // Rester est le choix sûr, donc le bouton principal. Quand la sortie interrompt une action
    // en cours (force), quitter passe en rouge.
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
// SECTION : BARRE D'ENREGISTREMENT
// =========================================================================
// N'existe à l'écran que tant qu'une valeur diffère de la valeur enregistrée. La page lui passe la
// liste des différences { label, from, to, secret } : elle seule sait lire et comparer ses champs.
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
        // Vidée, la barre garde son dernier texte le temps de redescendre.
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
        // Libellés et valeurs viennent des champs saisis : échappés avant d'entrer dans la liste.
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
// SECTION : VERROUILLAGE D'OVERLAY PENDANT UNE ACTION EN COURS
// =========================================================================
// S'applique à toute action longue déclenchée DEPUIS un overlay
// (recherche de télécommande, MAJ OTA, scan fréquence/Wi-Fi, upload/restauration de fichier,
// téléchargement de pack de langue...) : la fonctionnalité pose/retire elle-même le verrou via
// setOverlayLock()/clearOverlayLock() au moment où l'action démarre/se termine, et les TROIS
// chemins de fermeture déclenchés par l'utilisateur (fond cliquable, [close], glisser mobile) --
// ainsi que tout bouton Annuler/Fermer dédié réécrit pour appeler requestCloseOverlay() -- passent
// désormais tous par ce même point d'entrée unique.
//
// Deux niveaux :
//  - 'confirm' : fermeture autorisée mais seulement après confirmation explicite (réutilise
//    confirmDiscardChanges() avec force) -- l'action est alors arrêtée proprement via
//    le callback onConfirm fourni à setOverlayLock(), avant la fermeture réelle.
//  - 'hard' : fermeture totalement bloquée tant que le verrou est posé (juste un retour visuel de
//    secousse, cf. flashOverlayLocked) -- réservé aux opérations qui continuent de toute façon
//    côté matériel/serveur une fois lancées (flash OTA, écriture d'un fichier de restauration...),
//    où laisser croire à l'utilisateur qu'il a annulé serait trompeur et sans retour possible.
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
// Retour visuel bref quand une fermeture est refusée en dur : une tentative silencieusement
// ignorée laisserait penser à un bug/gel de l'interface plutôt qu'à un blocage volontaire. La
// secousse seule ne dit pas POURQUOI -- toujours accompagnée de l'explication ci-dessous.
function flashOverlayLocked(overlay) {
    const target = overlay.querySelector('.message-content, .instructions-content') || overlay;
    target.classList.remove('overlay-locked-shake');
    void target.offsetWidth;
    target.classList.add('overlay-locked-shake');
    showLockedInfo(overlay);
}
// Explication affichée en plus de la secousse, via ui.infoMessage() (30-ui-binder.js) plutôt qu'un
// toast : les messages de verrouillage (ex: PROMPT_UPDATE_IN_PROGRESS_MSG -- "patientez, ne fermez
// pas cette fenêtre, n'éteignez pas l'appareil") sont trop longs pour la pastille compacte d'un
// message bref (ui.toast). ui.infoMessage() gère
// l'anti-empilement si l'utilisateur martèle le clic.
function showLockedInfo(overlay) {
    if (typeof ui === 'undefined' || typeof ui.infoMessage !== 'function') return;
    const titleKey = overlay.dataset.lockTitleKey || 'PROMPT_ACTION_IN_PROGRESS_TITLE';
    const msgKey = overlay.dataset.lockMsgKey || 'PROMPT_ACTION_IN_PROGRESS_MSG';
    ui.infoMessage(titleKey, msgKey);
}
// Repère si un verrou 'hard' est posé quelque part dans le DOM -- utilisé par le garde-fou
// beforeunload ci-dessous : F5 et fermeture d'onglet échappent à confirmDiscardChanges().
function anyHardLockPending() {
    return !!document.querySelector('[data-lock-mode="hard"]');
}

// Point d'entrée UNIQUE pour toute tentative de fermeture déclenchée par l'utilisateur (fond
// cliquable, [close], glisser mobile, boutons Annuler/Fermer dédiés) : applique le verrou d'action
// en cours, pour ne plus dépendre de chaque bouton pour
// appliquer la bonne règle -- cf. shOverlay()/handleMobileDismiss()/listener de clic ci-dessus.
// @param {Element} overlay
// @param {Function} [onClose] - transmis tel quel à closeOverlay() (callback post-fermeture).
function requestCloseOverlay(overlay, onClose) {
    if (!overlay) return;
    const lock = overlayLockGuard(overlay);
    if (lock && lock.hard) { flashOverlayLocked(overlay); return; }
    confirmDiscardChanges(() => {
        if (typeof overlay._onLockedLeave === 'function') overlay._onLockedLeave();
        closeOverlay(overlay, onClose);
    }, null, Object.assign({}, lock || {}, { scope: overlay }));
}

// Avertissement natif du navigateur (texte non personnalisable, imposé par tous les navigateurs
// modernes depuis des années pour éviter les abus) -- déclenché sur F5, fermeture d'onglet/
// fenêtre, ou navigation vers une autre URL, exactement les sorties que confirmDiscardChanges()
// ne peut pas intercepter puisqu'il ne s'exécute qu'en JS dans la page. Couvre les formulaires en
// cours (isDirty) et les verrous 'hard'
// (anyHardLockPending -- MAJ OTA, restauration de fichier... qu'un F5 accidentel ne doit pas
// laisser continuer en arrière-plan sans que l'utilisateur en soit averti).
// Rechargement décidé par l'APPLICATION elle-même (changement de langue, cf.
// General.onLanguageChanged) : à distinguer d'un F5 ou d'une fermeture d'onglet. Ce garde-fou
// n'existe que pour rattraper une navigation ACCIDENTELLE -- l'opposer à un rechargement que le code
// vient de déclencher lui-même n'a aucun sens, et le navigateur répond alors à
// window.location.reload() par une boîte de confirmation qui suspend tout.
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
// SECTION : ROUTEUR DE NAVIGATION (deep-linking par hash d'URL)
// =========================================================================
// Table de routage centrale : un seul point de vérité pour la correspondance entre les
// panneaux (data-grpid du DOM) et les slugs d'URL adressables (#dashboard, #shades...).
// Seule une "feuille" (panneau réellement affiché) possède un slug ; une section de premier
// niveau (System/Network/Somfy/Radio) résout automatiquement vers son sous-onglet par défaut.
//
// Le sous-onglet par défaut n'est PAS codé en dur : il est résolu dynamiquement (voir
// _resolveDefaultChild ci-dessous) comme le premier <span data-grpid> réellement présent dans le
// .subtab-container de la section, pour que la navigation suive toujours l'ordre visuel du HTML
// -- y compris après une réorganisation manuelle des onglets, sans synchronisation JS à refaire.
const ROUTE_TOP_LEVEL_IDS = new Set(['divSystemSettings', 'divNetworkSettings', 'divIntegrationSettings', 'divSomfySettings', 'divRadioSettings']);
function _resolveDefaultChild(grpid) {
    if (!ROUTE_TOP_LEVEL_IDS.has(grpid)) return grpid;
    // Le .subtab-container n'est affiché nulle part : il ne sert plus que de source pour l'ordre
    // des sous-onglets et pour leurs libellés (fil d'Ariane).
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
    // Les plannings sont adressés par CLÉ DE GROUPE (cible + jours, cf. somfy.groupKeyOf) et non
    // par identifiant de règle : s3-127, g2-62. Les autres éditeurs restent numériques, et la clé
    // n'est acceptée que là où elle a un sens -- ailleurs elle ouvrirait un éditeur sur un
    // identifiant qui n'existe pas.
    if (grpid === 'divSomfySchedules' && /^[sg]\d+-\d+$/.test(param)) return { grpid: grpid, editor: param, tab: '' };
    const editor = /^\d+$/.test(param) ? parseInt(param, 10) : null;
    return { grpid: grpid, editor: editor, tab: editor == null ? '' : tab };
}
// N'importe quel appelant (sidebar, onglets mobiles, boutons du dashboard, retour F5/historique)
// passe par isApplyingHash pour éviter qu'un hashchange déclenché par nous-mêmes ne relance une
// seconde fois la même navigation.
let isApplyingHash = false;
// Slug réellement affiché à l'écran en ce moment (mis à jour uniquement quand activateGrpid va
// au bout de sa bascule DOM) : sert de point de "retour" quand on doit annuler visuellement une
// navigation par bouton Précédent/Suivant bloquée par des modifications non enregistrées.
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

// Fil d'Ariane (desktop) : lit les libellés déjà traduits depuis la sidebar (section) et le
// .subtab-container (feuille) plutôt que de dupliquer une table de traduction -- reste donc
// automatiquement à jour avec la langue active et un éventuel renommage des onglets.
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
    // Le fil suit la barre latérale : la section (Habitation, Domotique, Système) ou, pour les
    // sous-pages de Radio, la page qui les porte.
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
// Navigation mobile : deux destinations (Tableau de bord, Menu), un titre et un retour.
// La pile ne retient que les pas faits DANS l'appli ; vide (lien direct, F5), le retour remonte
// au parent logique au lieu de quitter la page par history.back().
const mobileNav = {
    stack: [],
    pushing: false,
    tab: 'divHomePnl',
    state: { topId: 'divHomePnl', leafId: 'divHomePnl', editor: false },
    tabOf(topId) { return topId === 'divHomePnl' ? 'divHomePnl' : 'divSettingsPnl'; },
    // Appelé avant chaque location.hash posé par l'appli : mémorise d'où l'on part.
    willPush(fromSlug) { if (!this.pushing && fromSlug) this.stack.push(fromSlug); },
    // hashchange venu du navigateur : si c'est un retour d'un cran, la pile suit.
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
            // La marque vit dans l'onglet du navigateur, plus dans l'en-tête.
            document.title = (title.textContent ? title.textContent + ' · ' : '') + 'ESPSomfy-RTS';
        }
    },
    bind() {
        document.querySelectorAll('#mobileNav [data-tab-root]').forEach(b =>
            b.addEventListener('click', () => this.goTab(b.getAttribute('data-tab-root'))));
    },
    // Tuiles des listes du Menu : « n/MAX », relu à chaque ouverture du Menu.
    syncMenu() {
        if (typeof somfy === 'undefined') return;
        document.querySelectorAll('#divSettingsPnl [data-cap]').forEach(el => {
            const kind = el.getAttribute('data-cap'), n = somfy._cfgUsed(kind), max = somfy._cfgConf(kind).max;
            el.textContent = max ? `${n}/${max}` : `${n}`;
        });
    },
    addMenu() {
        // La tuile ouvre la liste, le rond « + » ajoute : deux boutons frères, pas imbriqués.
        const KINDS = [
            ['shade', 'svg-indicShutter', 'SUBTAB_DEVICES', 'BT_ADD_DEVICE', 'divSomfyMotors'],
            ['group', 'svg-group', 'SUBTAB_GROUPS', 'BT_ADD_GROUP', 'divSomfyGroups'],
            ['room', 'svg-navRoom', 'SUBTAB_ROOMS', 'BT_ADD_ROOM', 'divSomfyRooms'],
            ['schedule', 'svg-navSchedule', 'SUBTAB_SCHEDULES', 'SCHEDULE_ADD', 'divSomfySchedules'],
        ];
        const tile = ([kind, icon, title, addKey, page]) => {
            const n = somfy._cfgUsed(kind), max = somfy._cfgConf(kind).max;
            const cap = max ? `${n} ${tr('LIST_CAP_OF').replace('{MAX}', max)}` : `${n}`;
            return `<div class="add-tile add-tile-${kind}"><button type="button" class="set-tile" data-page="${page}"><span class="set-tile-icon"><svg><use href="#${icon}"></use></svg></span><b>${tr(title)}<svg><use href="#svg-arrowRight"></use></svg></b><span class="set-tile-val">${cap}</span></button>`
                + `<button type="button" class="add-tile-plus" data-add="${kind}" aria-label="${tr(addKey)}" title="${tr(addKey)}"${max && n >= max ? ' disabled' : ''}><svg><use href="#svg-add"></use></svg></button></div>`;
        };
        const div = document.createElement('div');
        div.className = 'modal-overlay is-panel';
        div.innerHTML = `<div class="message-content">${panelHead({ icon: 'svg-add', title: tr('DASH_ADD_MENU_TITLE'), desc: tr('DASH_ADD_MENU_DESC'), close: true, center: true })}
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
// Parent affiché dans le fil d'Ariane et entrée de la barre latérale qui porte une page.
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

/**
 * Point d'entrée UNIQUE de la navigation : résout n'importe quel data-grpid (section de premier
 * niveau ou feuille) vers le panneau réellement à afficher, applique tous les effets de bord
 * (auth, socket join/leave, fermeture des formulaires d'édition équipement/groupe...), synchronise
 * la sidebar/les onglets/les sous-onglets, puis reflète le résultat dans le hash de l'URL.
 * @param {string} grpid - data-grpid ciblé (section ou feuille)
 * @param {{updateHash?: boolean}} opts - updateHash=false quand l'appel provient déjà du hash
 *        (hashchange ou restauration au chargement), pour ne pas re-déclencher le routeur.
 * @returns {string} le slug résolu (utile pour la restauration initiale via replaceState)
 */
function activateGrpid(grpid, opts) {
    isRouting = true;
    try { return _activateGrpid(grpid, opts || {}); }
    finally { isRouting = false; }
}
function _activateGrpid(grpid, { updateHash = true, editor = null, tab = '', replace = false } = {}) {
    // Le Wizard reste seul maître de l'affichage tant qu'il n'est pas terminé/ignoré (mode AP) :
    // aucune navigation ne doit pouvoir le faire disparaître derrière le tableau de bord -- ni la
    // restauration de route au chargement (init(), qui appelle toujours activateGrpid une fois,
    // hash ou pas), ni un hashchange, ni un lien resté cliquable quelque part. onboarding.relaunch()
    // ne passe pas par ici et n'est donc pas concerné.
    if (isApMode && !window.__onboardingDone) return 'dashboard';
    if (!grpid || !get(grpid)) grpid = 'divHomePnl';
    let leafId = _resolveDefaultChild(grpid);
    // Les pages Équipements et Groupes ne portent plus que les fiches : sans fiche, Habitation, filtrée
    // sur leur nature. L'adresse est remplacée, sinon Précédent y ramènerait aussitôt.
    if ((leafId === 'divSomfyMotors' || leafId === 'divSomfyGroups') && editor == null && typeof habitation !== 'undefined') {
        habitation.arrive(leafId);
        grpid = leafId = 'divSomfyRooms';
        replace = true;
    }
    const topId = (leafId === 'divHomePnl') ? 'divHomePnl' : (ROUTE_LEAF_PARENT[leafId] || leafId);
    const isDashboard = (topId === 'divHomePnl');
    let activeEditor = null;

    // Garde d'authentification, appliquée avant toute bascule DOM : un lien profond (#schedules)
    // doit demander un login au lieu de l'exposer silencieusement.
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
                // Sécurité complète : le dashboard exige aussi une authentification.
                security.authUser();
                return 'dashboard';
            }
            // Sécurité "config only" : le dashboard reste public, on referme l'écran de login s'il est affiché.
            get('divUnauthenticated').style.display = 'none';
            get('divAuthenticated').style.display = '';
        }
        const divCfg = get('divConfigPnl'), header = get('appHeader');
        // Pas de "divHome.style.display = ''" forcé ici : tant que les
        // données n'ont pas encore été chargées (somfy.dataLoaded), on ne sait pas encore s'il
        // faut afficher le dashboard (avec ou sans la colonne Équipements/Groupes) ou divGetStarted
        // -- forcer divHomePnl visible ici l'exposait, vide, pendant la fenêtre de chargement,
        // avant que checkEmptyState() ci-dessous ne le recache pour laisser place à divGetStarted.
        // checkEmptyState() est seul responsable de l'affichage de divHomePnl (cf. son
        // "divHomePnl.style.display = ..." ci-dessous), qu'il tourne tout de suite (données déjà
        // chargées) ou plus tard, une fois somfy.dataLoaded passé à true.
        if (header) header.style.display = '';
        if (divCfg) divCfg.style.display = 'none';
        somfy.checkEmptyState();
        if (sockIsOpen) socket.send('leave:0');
        general.setSecurityConfig({ type: 0, username: '', password: '', pin: '', permissions: 0 });
        somfy.showEditShade(false);
        somfy.showEditGroup(false);

        // Sidebar : le dashboard est une section de premier niveau à part (pas un vrai
        // data-grpid de .submenu), mais elle doit quand même recevoir .active comme les
        // autres -- sinon aucune entrée de la sidebar n'apparaît sélectionnée sur le dashboard.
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

        // Sections de premier niveau : sidebar (.nav-item + son .submenu), puis leurs panneaux.
        document.querySelectorAll('.nav-item[data-grpid], .nav-dash[data-grpid]').forEach(i => i.classList.toggle('active', i.getAttribute('data-grpid') === (SIDEBAR_OWNER[leafId] || leafId)));
        const section = BREADCRUMB_PARENT[SIDEBAR_OWNER[leafId] || leafId] || '';
        document.querySelectorAll('.nav-section[data-section]').forEach(s => s.classList.toggle('active', s.getAttribute('data-section') === section));
        ['divHomePnl', ...ROUTE_TOP_LEVEL_IDS].forEach(id => {
            const panel = get(id);
            if (panel) panel.style.display = (id === topId) ? '' : 'none';
        });
        get('divSettingsPnl').style.display = (topId === 'divSettingsPnl') ? '' : 'none';
        if (topId === 'divSettingsPnl') mobileNav.syncMenu();

        // Sous-onglet actif : sidebar (.sub-nav-item), puis les panneaux listés par .subtab-container.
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
        // Rechargement depuis le boitier a chaque entree sur la page radio : sans lui, une
        // edition abandonnee survivait a la sortie et l'ecran affirmait une valeur que la carte
        // n'executait pas (cf. refreshRadio dans 70-somfy.js).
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
    // Hero avec un bloc Détails : sur mobile, un menu ⋮ (Détails, Aide) remplace le « ? » et le bloc.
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
        // Le hashchange qu'on vient de déclencher nous-même (dans activateGrpid, ou le
        // rétablissement au chargement) ne doit pas relancer une seconde navigation ; celui
        // provoqué par le bouton Précédent/Suivant ou une saisie manuelle de l'URL, si.
        if (isApplyingHash) { isApplyingHash = false; return; }
        const target = _parseRoute(location.hash);
        mobileNav.onBrowserNav(location.hash.slice(1));
        if (isDirty) {
            // Un hashchange déjà survenu (Précédent/Suivant) ne peut pas être annulé : on
            // rétablit immédiatement l'URL affichée avant de demander confirmation ; si
            // l'utilisateur choisit de quitter sans enregistrer, on réapplique la cible voulue.
            isApplyingHash = true;
            location.hash = currentSlug;
            confirmDiscardChanges(() => activateGrpid(target.grpid, { editor: target.editor, tab: target.tab }));
            return;
        }
        activateGrpid(target.grpid, { updateHash: false, editor: target.editor, tab: target.tab });
    });
    // Fermeture d'onglet/fenêtre ou rechargement (F5) : déjà couvert par le listener 'beforeunload'
    // au niveau module (voir plus haut), qui couvre aussi les verrous 'hard', pas seulement isDirty.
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

// --- Champs de secret (mot de passe/PIN) : le serveur ne renvoie jamais la valeur réelle, juste
// un booléen "défini/pas défini". Ces helpers affichent un masque factice (des puces) quand un
// secret existe déjà, le font disparaître dès que l'utilisateur interagit avec le champ pour
// saisir une nouvelle valeur, et permettent de distinguer "toujours factice" (= non modifié) de
// "réellement saisi" au moment de la sauvegarde — sans jamais confondre les puces factices avec
// une vraie valeur à envoyer au serveur.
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
        // L'utilisateur a révélé le champ (masque effacé) mais l'a quitté sans rien saisir :
        // on remet le masque factice plutôt que de laisser un champ vide trompeur.
        if (input.dataset.hadValue === 'true' && input.dataset.secretDummy === 'false' && input.value === '') {
            showDummy();
        }
    });
}
// Ramène un champ secret à l'état "aucun secret enregistré" : plus de masque factice, et hadValue
// à false pour que le retour au masque sur blur (cf. initSecretField) ne le ressuscite pas.
// Utilisé à l'ouverture d'un formulaire, pour repartir d'un champ réellement vierge.
function clearSecretField(input) {
    if (!input) return;
    const eye = input.parentElement ? input.parentElement.querySelector('.password-eye') : null;
    input.value = '';
    input.dataset.secretDummy = 'false';
    input.dataset.hadValue = 'false';
    if (eye) eye.style.display = '';
}
// initSecretField() pose ses écouteurs : une seule fois par champ, puis on ne fait que remettre
// le masque ou vider.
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
// Valeur réelle d'un champ secret : chaîne vide tant que le masque factice n'a pas été effacé,
// même si l'utilisateur n'a jamais cliqué dedans (ex: sauvegarde sans avoir touché au champ).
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
            // On efface les 4 cases ensemble (un PIN se ressaisit en entier), sans voler le focus
            // à la case que l'utilisateur vient de cliquer.
            list.forEach(inp => { inp.value = ''; inp.dataset.secretDummy = 'false'; });
        }
    };
    list.forEach(inp => {
        inp.value = hasValue ? SECRET_DUMMY_CHAR : '';
        inp.dataset.secretDummy = hasValue ? 'true' : 'false';
        // Porté par le DOM plutôt que par la fermeture, comme hadValue dans initSecretField :
        // le retour automatique au masque ci-dessous se relit ainsi sur le même support que
        // secretDummy, sans état parallèle invisible depuis le DOM.
        inp.dataset.hadValue = hasValue ? 'true' : 'false';
        inp.addEventListener('focus', reveal);
        inp.addEventListener('blur', () => {
            // On laisse le temps au focus de se poser sur la case suivante/précédente du même
            // groupe (tabulation interne) avant de juger que l'utilisateur a quitté le PIN entier.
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

// --- Sections d'une page migrée (classes gen-, main.css) ----------------------------------
// Sous 768 px les titres de section se collent sous la navigation : le filet ne se pose que sur
// le titre effectivement collé, d'où le calcul au défilement.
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

// --- Onglets d'une page migrée (Général, Appareil, Connexion) -----------------------------
// Mobile : l'onglet précédent/suivant n'apparaît en pied de page que si l'onglet affiché dépasse de l'écran.
// Mobile : tous les onglets s'écrivent sur une ligne qui défile, au-dessus d'une barre segmentée
// qui reste seule collée sous l'en-tête pendant le défilement (.is-min). Les onglets masqués
// sortent de la barre.
function genTabsVisible(strip) {
    // Affichage réel : un onglet peut sortir par son attribut ou une classe (type de connexion).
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
// Repli de la bande d'onglets dès qu'elle se colle sous l'en-tête (mobile ; ailleurs sans effet).
// Calcul direct à chaque évènement : une ou deux bandes visibles au plus, et requestAnimationFrame
// est suspendu dans un onglet en arrière-plan.
window.addEventListener('scroll', () => {
    document.querySelectorAll('.gen-tabs').forEach(st => {
        if (!st.offsetParent) return;
        const top = parseFloat(getComputedStyle(st).top) || 0;
        st.classList.toggle('is-min', window.scrollY > 0 && st.getBoundingClientRect().top <= top + 0.5);
    });
}, { passive: true });
function bindGenTabs(ids) {
    const strip = get(ids.tabs), panels = get(ids.panels), pager = get(ids.pager);
    // Un onglet masqué (page Connexion : selon le type choisi) sort de la navigation.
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
        // Tous les onglets, masqués compris : un onglet masqué resté « selected » reparaîtrait
        // sélectionné à côté du vrai (page Connexion, type choisi après coup).
        strip.querySelectorAll('.gen-tab').forEach(t => {
            const on = parseInt(t.dataset.tab, 10) === i;
            t.classList.toggle('selected', on);
            t.setAttribute('aria-selected', on ? 'true' : 'false');
            // Bande défilante : on ne bouge qu'elle, jamais la page.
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
    // La hauteur de l'onglet change au chargement, à l'affichage de la page, à la rotation.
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

// Grille gen- dont le JS masque des tuiles : nth-of-type (main.css) les compte quand même. On pose
// .gen-span sur la dernière tuile visible quand leur nombre est impair, à la place de cette règle.
function genGridSpan(grid) {
    grid.classList.add('js-span');
    const tiles = [...grid.children].filter(e => e.tagName === 'DIV');
    tiles.forEach(t => t.classList.remove('gen-span'));
    const vis = tiles.filter(t => getComputedStyle(t).display !== 'none');
    if (vis.length % 2) vis[vis.length - 1].classList.add('gen-span');
}

// --- Coque des fenêtres de la page Général (classes genmod-, overlays.css) ---------------
// Deux colonnes : à gauche ce que fait l'appareil (icône, titre, état courant), à droite ce
// qu'on lui demande. Partagée par les fenêtres de la page : un seul gabarit en mémoire plutôt
// que des chaînes jumelles.
// `id` sert de préfixe aux parties que le JS réécrit ensuite : <id>State, <id>Chips, <id>Hint.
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
function genModalShell(o) {
    const close = () => `<button type="button" class="genmod-close" data-genmod-close
    aria-label="${tr('BT_CLOSE')}"><svg><use href="#svg-closeOverlay"></use></svg></button>`;
    return `
    <section class="genmod-side${o.skin ? ' hero-skin" data-obj="' + o.skin : o.obj ? '" data-obj="' + o.obj : ''}"${o.sys ? ' data-sys' : ''}>
    <div class="modalHeader-handle" onclick="handleMobileDismiss(this)"></div>
    <svg class="genmod-side-icon"><use href="#${o.icon}"></use></svg>
    <div>
    <h2 class="genmod-side-title">${tr(o.titleKey)}</h2>
    <p class="genmod-side-desc">${tr(o.descKey)}</p>
    </div>
    ${/* Placée ici et pas en fin de section : en tablette la grille l'attend en 3e colonne
         de la 1re rangée, et l'état qui suit s'étale sur toute la largeur. */ ''}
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
// Verrou en vol : la croix et les moyens d'import cessent de répondre. Appelée par
// setOverlayLock / clearOverlayLock, donc tout chemin qui pose ou lève un verrou est couvert
// sans avoir à y penser. Sans effet hors des fenêtres genmod-.
// En-tête d'un Panneau (overlays.css) : poignée mobile, pastille ronde des pages, titre et
// description, croix grise. title/desc sont du HTML : échapper ce qui vient de l'utilisateur.
// o : icon | media, obj, tone ('bad'…), title, desc, id (du titre), close, center (mobile), lead (avant la pastille).
function panelHead(o) {
    const media = o.media === false ? '' : `<span class="hero-media${o.tone ? ' is-' + o.tone : ''}"${o.obj ? ` data-obj="${o.obj}"` : ''}>${o.media || `<svg><use href="#${o.icon}"></use></svg>`}</span>`;
    return `<div class="modalHeader-handle" data-close onclick="handleMobileDismiss(this)"></div>
    <div class="side-panel-head${o.center ? ' is-center' : ''}">${o.lead || ''}${media}
    <div class="side-panel-texts"><h2${o.id ? ` id="${o.id}"` : ''}>${o.title}</h2>${o.desc ? `<p class="side-panel-desc">${o.desc}</p>` : ''}</div>
    ${o.tools || ''}${o.close ? `<button type="button" class="genmod-close" close data-close aria-label="${escAttr(tr('BT_CLOSE'))}"><svg><use href="#svg-closeOverlay"></use></svg></button>` : ''}</div>`;
}
// Panneau hébergé par openSidePanel : fermé par la croix ou tout [data-close], un clic sur le
// fond et Échap. « Détails » d'un hero : copie du bloc replié, ids retirés (la page garde les
// siens, mis à jour en direct) ; un bouton du panneau le referme avant d'agir.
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

// Tooltip d'aide générique (icônes ?), unifié sur le design du tooltip uptime (.app-tooltip, cf.
// main.css). UN SEUL élément partagé,
// ajouté au <body> et positionné en JS en position:fixed -- les conteneurs qui hébergent ces
// icônes (overlays scrollables type UploadFile-content, cartes overflow:hidden...) rogneraient
// sinon la bulle dès qu'elle dépasse, ce qu'un simple survol CSS ancré comme .uptime-tooltip ne
// permet pas d'éviter partout.
//
// Contrat des déclencheurs (délégation sur [data-tooltip-text] / [data-tooltip-tr]) :
//   - data-tooltip-text="<html>"      contenu déjà résolu (ex: composé dynamiquement en JS)
//   - data-tooltip-tr="CLE1,CLE2"     une ou plusieurs clés tr(), jointes par un saut de ligne
//   - data-tooltip-title="<texte>"    titre déjà résolu (optionnel)
//   - data-tooltip-title-tr="CLE"     clé tr() pour le titre (optionnel)
let appTooltipHideTimer = null;
let appTooltipTrigger = null;
function getAppTooltipEl() {
    let pop = get('appTooltipPortal');
    if (!pop) {
        pop = document.createElement('div');
        pop.id = 'appTooltipPortal';
        pop.className = 'app-tooltip app-tooltip-portal';
        pop.innerHTML = '<div class="app-tooltip-title"></div><div class="app-tooltip-body"></div>';
        // Passer du déclencheur à la bulle (petit espace entre les deux) ne doit pas la refermer.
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

    // Positionné sous l'icône par défaut ; bascule au-dessus si pas de place en bas de fenêtre.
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
    // Phase bulle -- volontairement PAS de phase de
    // capture ici : un stopPropagation posé en capture au niveau document interceptait TOUT clic
    // de la page avant même qu'il n'atteigne sa cible, y compris ceux visant la fermeture au clic
    // extérieur des overlays (.inst-overlay/.modal-overlay, cf. shOverlay/closeOverlay plus haut),
    // provoquant leur fermeture/réouverture intempestive. Le seul cas d'icône imbriquée dans un
    // élément cliquable (bouton "Signaler un bug" en page Firmware) est géré localement par un
    // stopPropagation posé DIRECTEMENT sur ce déclencheur (cf. index.html), pas ici.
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
// trOr : ce bandeau peut s'afficher pendant un git.lockFS, quand /lang ne répond plus (cf. trOr).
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
    // Restaure la route depuis le hash de l'URL au chargement (deep-link direct ou F5) ; par
    // défaut le Dashboard si absent/inconnu. replaceState (réécriture manuelle ci-dessous) pour
    // ne pas ajouter une entrée d'historique superflue au tout premier chargement.
    const initialRoute = _parseRoute(location.hash);
    const resolvedSlug = activateGrpid(initialRoute.grpid, { updateHash: false, editor: initialRoute.editor, tab: initialRoute.tab });
    if (location.hash.slice(1) !== resolvedSlug) {
        history.replaceState(null, '', location.pathname + location.search + '#' + resolvedSlug);
    }

    // En sécurité complète, le préchargement initial (socket.onopen) saute général/somfy/réseau/MQTT
    // tant que l'utilisateur n'est pas authentifié (le serveur les protège désormais). On les
    // recharge donc dès qu'une connexion réussit, sinon le dashboard et les réglages resteraient
    // vides après un login sans rechargement de page.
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
