// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
/* ESPSomfy-RTS — assistant de flash web (GitHub Pages, HTTPS), basé sur ESP Web Tools.
 *
 * UN ASSISTANT EN TUILES (design A2), une étape visible à la fois, cf. goStep() :
 *
 *   step1 Connexion ──> step2 Matériel ──> step3 Version ──> step4 Installation ──> step5 Terminé
 *                   ──[Téléverser]──> fenêtre de téléversement manuel
 *                   ──[Journaux]────> console série
 *
 * LA CONNEXION D'ABORD. Le port était autrefois demandé au tout dernier moment, au clic sur
 * « Installer » : un visiteur pouvait répondre à trois écrans avant d'apprendre que son navigateur
 * ne sait pas parler série, ou que son câble USB n'a pas de fil de données. Il est maintenant
 * retenu d'emblée et conservé dans `port` jusqu'au flash ou à la déconnexion.
 *
 * Les étapes vivent dans le FLUX NORMAL de la colonne défilante du gabarit gen-hero : aucune
 * hauteur imposée, aucun défilement interne — rien de commun avec les écrans glissants à hauteur
 * mesurée abandonnés en leur temps. Seuls le téléversement manuel et la console série restent des
 * fenêtres : ils se superposent à n'importe quelle étape.
 *
 * FLASH : on pilote directement flash.js, le module bas niveau qu'exporte esp-web-tools
 * (Transport/ESPLoader d'esptool-js, cf. son code source -- exporté publiquement, pas un détail
 * interne détourné). C'est le MÊME moteur que le composant <esp-web-install-button>, qui l'utilise
 * en interne ; on ne réutilise juste pas SA fenêtre de progression (look non personnalisable,
 * toujours en thème clair) -- la nôtre (#flashDialog dans installer/index.html) reprend nos variables
 * CSS existantes, donc suit automatiquement le thème clair/sombre du site, et nos traductions.
 *
 * CONSOLE SÉRIE (#logsOverlay) : elle ne doit rien à esp-web-tools. Web Serial seul suffit --
 * port.open({baudRate: 115200}), une boucle de lecture, et setSignals() pour le bouton de
 * réinitialisation. Le port étant unique, la console et le flash ne peuvent pas tourner ensemble :
 * startFlash() ferme la console d'abord (cf. stopLogs()).
 *
 * VERSIONS DU FIRMWARE : le site porte les cinq dernières 3.x et la dernière 2.x, recopiées à
 * chaque déploiement par .github/workflows/pages.yml (cf. tools/pages/mirror_releases.py) et
 * décrites dans manifests/index.json. Il faut bien les héberger : les binaires ne peuvent pas
 * être tirés des releases depuis le navigateur, release-assets.githubusercontent.com n'envoyant
 * aucun en-tête CORS, quelle que soit la forme d'URL employée.
 *
 * Ce sont des ARCHIVES .zip, déballées ici même par lireArchive() -- la fonction que le
 * téléversement manuel utilisait déjà. Les deux chemins se rejoignent donc sur leur dernière
 * ligne droite : un blob, un manifeste fabriqué en mémoire, flash(). Le site n'héberge ainsi que
 * 7,6 Mio par version au lieu de 31,6, sans rien coûter à l'utilisateur (le CDN de Pages gzippe
 * les .bin de toute façon : 4 128 768 o mesurés en 1 129 689 o sur le fil).
 *
 * Les versions plus anciennes restent listées dans le sélecteur, grisées : elles s'installent par
 * le bouton de téléversement, pas en un clic.
 *
 * LANGUE DE L'APPAREIL : les releases qui publient un descriptif de langues (bloc "langues"
 * d'index.json, cf. mirror_releases.py) offrent un sélecteur. L'image factory est alors suivie
 * d'une SECONDE part : l'image du système de fichiers portant la langue choisie, écrite à
 * l'offset de la partition spiffs PAR-DESSUS celle, vide, que l'image fusionnée vient de poser
 * -- l'ordre des parts est porteur. La langue d'usine (en, fr sur BOX) est dans l'application.
 * Sans descriptif (anciennes versions) et pour les BOX, le sélecteur reste masqué.
 *
 * L'effacement complet avant écriture est demandé explicitement (dernier argument de flash(),
 * cf. startFlash()) plutôt que piloté par le champ "new_install_prompt_erase" du manifeste (celui-
 * ci n'est lu que par la boîte de dialogue PAR DÉFAUT qu'on n'utilise plus ici).
 *
 * La page reste elle-même traduisible (FR/EN/DE/ES). Le choix de la langue, le dictionnaire, la
 * bannière, le pied de page et le thème viennent de js/layout.js, commun à toutes les pages du
 * site ; ce fichier ne garde que ce qui lui est propre.
 */
'use strict';

// Bundle local (./vendor/esp-flash.js) plutôt qu'un import direct depuis un CDN (unpkg?module,
// puis esm.sh) : les deux ont chacun échoué différemment sur la même dépendance transitive
// d'esptool-js (atob-lite) en conditions réelles -- l'un dès l'import ("does not provide an
// export named 'default'"), l'autre en plein milieu d'un flash réel ("String contains an
// invalid character" au décodage du stub uploadé sur la puce), alors que la connexion et la
// détection de la puce avaient réussi. Ce bundle est construit par tools/esp-flash-bundle/ (vrai
// `npm install` + esbuild, cf. son package.json) et publié par .github/workflows/pages.yml :
// aucune résolution de dépendance à la volée au chargement de la page.
import { flash } from './vendor/esp-flash.js';

const SITE_ROOT = new URL('../', import.meta.url);

// Catalogue unique : boîtiers vendus préconfigurés puis cartes génériques, dans le même écran.
// `kind` ne sert qu'à les ranger dans deux grilles de présentation différente (photo pour les
// boîtiers, libellé + description pour les cartes).
//
// Les images des boîtiers sont hébergées localement (docs/img/*.webp, ~25 Ko chacune) plutôt que
// sur github.com/user-attachments/... (~1,9 Mo en PNG plein format) : la latence de chargement
// depuis un domaine tiers était visible et disgracieuse à l'arrivée sur cet écran.
//
// Les `id` des cartes génériques DOIVENT être les valeurs exactes de `matrix.env` dans build.yaml :
// pages.yml nomme chaque manifeste généré d'après `frag['variant']`, lui-même égal à matrix.env --
// un id qui diverge donne un manifeste introuvable (404 silencieux, vécu une fois : garder les
// deux alignés). Ces manifestes proviennent de la DERNIÈRE RELEASE PUBLIÉE, pas du dernier push :
// renommer un environnement de build ici et là-bas laisse le wizard en 404 jusqu'à la release
// suivante.
// cores/ramKB/nativeUsb/psram : caractéristiques silicium utilisées par coreReliability()
// ci-dessous pour calculer la note affichée sur chaque carte. Absentes des boîtiers seuls
// (matériel figé, rien à choisir).
//   - ramKB est la RAM INTERNE, jamais la PSRAM externe (portée par le champ `psram` séparément).
//   - nativeUsb/psram reflètent CE PROJET précisément, pas la puce en général : psram vient de
//     `-D BOARD_HAS_PSRAM`, posé UNIQUEMENT sur [env:esp32wrover] dans platformio.ini -- le S3 a
//     un connecteur USB natif (ARDUINO_USB_CDC_ON_BOOT=1) mais son env ne déclare pas cette
//     macro, donc pas de bonus PSRAM même si le module physique en embarque parfois. nativeUsb
//     pour le C3 est FAUX ici : `board = esp32-c3-devkitm-1` est la variante à pont CP2102N (le
//     "M" du nom), pas la esp32-c3-devkitc-1 qui expose l'USB natif de la puce directement.
const HARDWARE = [
    { kind: 'box', id: 'box_wifi', titleKey: 'installer_box_wifi_title', image: new URL('img/box-wifi.webp', SITE_ROOT).href, alt: 'ESPSomfy-RTS BOX-Wifi' },
    { kind: 'box', id: 'box_eth', titleKey: 'installer_box_eth_title', image: new URL('img/box-eth.webp', SITE_ROOT).href, alt: 'ESPSomfy-RTS BOX-Wifi & Ethernet' },
    { kind: 'diy', id: 'esp32', label: 'ESP32', cores: 2, ramKB: 520, nativeUsb: false, psram: false },
    { kind: 'diy', id: 'esp32wrover', label: 'ESP32-Wrover', cores: 2, ramKB: 520, nativeUsb: false, psram: true },
    { kind: 'diy', id: 'esp32c3', label: 'ESP32-C3', cores: 1, ramKB: 400, nativeUsb: false, psram: false },
    { kind: 'diy', id: 'esp32s2', label: 'ESP32-S2', cores: 1, ramKB: 320, nativeUsb: true, psram: false },
    { kind: 'diy', id: 'esp32s3', label: 'ESP32-S3', cores: 2, ramKB: 512, nativeUsb: true, psram: false },
    { kind: 'diy', id: 'esp32c6', label: 'ESP32-C6', cores: 1, ramKB: 512, nativeUsb: true, psram: false },
];

// Note de fiabilité réseau /5, CALCULÉE plutôt que déclarée à la main pour chaque carte, à partir
// de QUATRE caractéristiques :
//   - cœurs (2 pts) : la pile réseau (async_tcp) est épinglée sur un cœur dédié côté ESP32
//     double-cœur (cf. data-dev/js et le commentaire de platformio.ini sur
//     CONFIG_ARDUINO_RUNNING_CORE) ; sur un mono-cœur (C3, S2), elle cohabite avec la boucle
//     applicative sur le même cœur, ce qui l'a déjà rendue plus sensible à la charge lors des
//     essais de stabilité du projet.
//   - RAM interne (2 pts) : marge avant fragmentation du tas sous plusieurs clients web/WebSocket
//     (cf. le chantier "capacité multi-clients").
//   - USB natif (1 pt) : évite le pilote CP2102/CH340 -- la cause la plus fréquente du "aucun
//     port dans la liste" pointée par #noPortHint sur cette même page. N'AFFECTE PAS la
//     stabilité réseau, seulement le confort d'installation.
//   - PSRAM (1 pt) : mémoire supplémentaire bien réelle sur le Wrover, mais que CE firmware
//     n'alloue nulle part (psramFound() n'y sert qu'à choisir un suffixe d'OTA, cf.
//     ConfigSettings::begin()) -- elle compte comme un atout matériel neutre, pas comme un gain
//     de stabilité démontré.
// Cœurs+RAM seuls plafonnent à 4/5 : un double-cœur "nu" (ESP32 classique) atterrit donc en
// "Fonctionnel" (4/5) et non "Recommandé" (5/5, réservé aux cartes qui ajoutent l'USB natif ou la
// PSRAM) -- c'est le point d'ancrage qui a changé avec l'ajout de ces deux derniers critères, pas
// une dégradation de sa fiabilité réseau réelle : ESP32 et ESP32-S3 partagent le même score
// cœurs+RAM, seul le bonus les sépare désormais. Math.min() n'est qu'un filet de sécurité : aucune
// carte du catalogue actuel ne cumule cœurs+RAM au maximum ET les deux bonus à la fois.
function coreReliability(item) {
    const coreScore = item.cores >= 2 ? 2 : 0;
    const ramScore = item.ramKB >= 512 ? 2 : item.ramKB >= 400 ? 1 : 0;
    const bonus = (item.nativeUsb ? 1 : 0) + (item.psram ? 1 : 0);
    const score = Math.min(5, coreScore + ramScore + bonus);
    const tier = score >= 5 ? 'good' : score >= 3 ? 'mid' : 'low';
    return { score, tier };
}

// Catalogue des versions recopiées sur le site, écrit au déploiement par
// tools/pages/mirror_releases.py : { puces, versions[{tag, cartes{id: chemin .zip}}], manuelles[] }.
const INDEX_PATH = new URL('manifests/index.json', SITE_ROOT);

let t = {};
let port = null;
let selected = null;
let catalogue = null;

const $ = (id) => document.getElementById(id);

/* ------------------------------------------------------------------ Traductions */

// Tout le mécanisme (langue retenue, chargement, traduction des [data-i18n]) vit dans
// js/layout.js. Ne reste ici que la conséquence propre à cette page : garder une copie du
// dictionnaire pour les textes construits en JavaScript.
function onTranslationsChanged() {
    t = SiteLayout.dict;
    updateRatingLabels();
}

document.addEventListener('i18n:changed', onTranslationsChanged);

// t[key] avec substitution de {token} -> value ; repli sur la clé elle-même si absente (ne
// devrait pas arriver, les 4 langues sont tenues alignées, cf. version_docs.py --check).
function tr(key, tokens) {
    let s = t[key] !== undefined ? t[key] : key;
    if (tokens) {
        for (const [k, v] of Object.entries(tokens)) s = s.replaceAll(`{${k}}`, v);
    }
    return s;
}

/* ------------------------------------------------------------------ Navigation de l'assistant */

const STEP_IDS = ['step1', 'step2', 'step3', 'step4', 'step5'];
let currentStep = 1;
// Étape à retrouver quand le flash échoue (3 depuis l'assistant, 1 depuis le téléversement
// manuel) ; un flash réussi ramène toujours à l'étape 1.
let stepBeforeFlash = 1;
let flashOk = false;

function goStep(n) {
    currentStep = n;
    STEP_IDS.forEach((id, i) => { $(id).hidden = (i + 1) !== n; });
    document.querySelectorAll('#stepsRail .pip').forEach((pip) => {
        const p = parseInt(pip.dataset.step, 10);
        pip.classList.toggle('on', n <= 4 && p === n);
        pip.classList.toggle('done', p < n || n === 5);
    });
    window.scrollTo({ top: 0 });
}

/* ------------------------------------------------------------------ État de la connexion */

function isCompatible() {
    return 'serial' in navigator && window.isSecureContext;
}

// Titre et texte de l'étape 1 changent de clé de traduction plutôt que d'être dupliqués dans
// deux blocs : SiteLayout.apply() relit l'attribut et repose le texte, dans la langue courante,
// sans que ce fichier n'ait à connaître un seul libellé.
function setConnected(connecte) {
    $('connBadge').hidden = !connecte;
    $('btnConnect').hidden = connecte;
    $('mainActions').hidden = !connecte;
    $('toolsSecondary').hidden = !connecte;
    $('cardTitle').setAttribute('data-i18n', connecte ? 'installer_connected_title' : 'installer_connect_title');
    $('cardBody').setAttribute('data-i18n', connecte ? 'installer_connected_body' : 'installer_connect_body');
    if (connecte) $('noPortHint').hidden = true;
    SiteLayout.apply();
}

async function connect() {
    if (!isCompatible()) return;
    $('noPortHint').hidden = true;
    try {
        port = await navigator.serial.requestPort();
    } catch (err) {
        // NotFoundError couvre DEUX cas que le navigateur ne distingue pas : la fenêtre fermée
        // sans rien choisir, et la fenêtre ouverte sur une liste vide. D'où un message qui répond
        // au second sans contredire le premier.
        $('noPortHint').hidden = false;
        return;
    }
    setConnected(true);
    oublierMateriel();
    goStep(2);
}

// forget() rend l'autorisation accordée au site, pas seulement le port : sans lui, le sélecteur
// natif proposerait l'appareil comme déjà autorisé au prochain clic. Il n'existe que depuis
// Chrome 103, d'où l'appel protégé -- son absence n'empêche rien, elle laisse juste
// l'autorisation en place.
async function disconnect() {
    await stopLogs();
    closeLogs();
    if (port && port.forget) {
        try { await port.forget(); } catch (err) { /* sans effet sur la suite */ }
    }
    port = null;
    selected = null;
    catalogue = null;
    setConnected(false);
    goStep(1);
}

/* ------------------------------------------------------------------ Étape du matériel */

// Onglets du tableau de bord du firmware (cf. data-dev/js/40-general.js, switchMobileTab) : la
// classe .active sur le bouton commande à la fois sa couleur et la position du soulignement, ce
// dernier par un sélecteur :has() en CSS -- rien à piloter ici que l'état.
function initTabs(idFenetre) {
    const fenetre = $(idFenetre);
    fenetre.querySelectorAll('.tab-btn').forEach((btn) => {
        btn.addEventListener('click', () => activerOnglet(btn));
    });
}

// Séparé du branchement : la reconnaissance du nom de fichier s'en sert aussi pour amener
// l'utilisateur sur l'onglet qui décrit le fichier qu'il vient de choisir.
function activerOnglet(btn) {
    const fenetre = btn.closest('.tab-scope');
    const change = !btn.classList.contains('active');
    fenetre.querySelectorAll('.tab-btn').forEach((b) => {
        b.classList.toggle('active', b === btn);
    });
    fenetre.querySelectorAll('.hw-panel').forEach((p) => {
        p.classList.toggle('is-active', p.id === btn.dataset.panel);
    });
    // Le matériel retenu vit dans l'onglet qu'on vient de quitter, et il n'y est plus visible :
    // le laisser en place afficherait une version choisie pour une carte qu'on ne voit pas, et
    // « Installer » écrirait cette image-là. On repart donc du choix du matériel.
    if (change && fenetre.closest('#step2')) oublierMateriel();
}

// État « rien de choisi » de l'étape du matériel : aucune carte marquée, pas de version, et les
// boutons de progression inertes. Sert à la connexion comme au changement d'onglet.
function oublierMateriel() {
    selected = null;
    document.querySelectorAll('#step2 .box-card, #step2 .hw-card').forEach((el) => {
        el.classList.remove('is-selected');
    });
    $('boxEthBootNotice').hidden = true;
    $('preReleaseNotice').hidden = true;
    $('btnToVersion').disabled = true;

    const sel = $('fwVersion');
    const invite = document.createElement('option');
    invite.disabled = true;
    invite.textContent = tr('installer_version_pick_hw');
    sel.replaceChildren(invite);
    sel.disabled = true;
    $('startFlashBtn').disabled = true;
    $('langField').hidden = true;
}

function renderHardware() {
    const boxGrid = $('boxGrid');
    const diyGrid = $('diyGrid');
    boxGrid.innerHTML = '';
    diyGrid.innerHTML = '';

    HARDWARE.forEach((item) => {
        const card = document.createElement('button');
        card.type = 'button';
        card.dataset.id = item.id;
        if (item.kind === 'box') {
            card.className = 'box-card';
            card.innerHTML = `
        <span class="box-card-label" data-i18n="${item.titleKey}"></span>
        <img class="box-card-img" src="${item.image}" alt="${item.alt}" loading="lazy">
        `;
            boxGrid.appendChild(card);
        } else {
            card.className = 'hw-card';
            const { score, tier } = coreReliability(item);
            // Étoiles pleines/vides posées ici (fixes) ; le libellé accessible et la ligne de
            // caractéristiques sont remplis à part par updateRatingLabels() -- les deux
            // interpolent des valeurs, ce que le mécanisme data-i18n du site ne fait pas.
            const stars = Array.from({ length: 5 }, (_, i) =>
                `<svg width="13" height="13"${i >= score ? ' class="is-empty"' : ''}><use href="#svg-star"/></svg>`
            ).join('');
            card.innerHTML = `
            <span class="hw-card-label">${item.label}</span>
            <span class="hw-card-rating tier-${tier}" data-score="${score}">${stars}</span>
            <span class="hw-card-desc"></span>
        `;
            diyGrid.appendChild(card);
        }
        card.addEventListener('click', () => selectHardware(item));
    });
    updateRatingLabels();
}

// Ligne de caractéristiques de chaque carte, dérivée des mêmes champs que la note : rien à
// déclarer carte par carte, et rien à traduire de plus que les cinq fragments.
function hwTraits(item) {
    const parts = [
        tr(item.cores >= 2 ? 'installer_trait_dual' : 'installer_trait_single'),
        tr('installer_trait_ram', { ram: item.ramKB }),
    ];
    if (item.nativeUsb) parts.push(tr('installer_trait_usb'));
    if (item.psram) parts.push(tr('installer_trait_psram'));
    return parts.join(' · ');
}

// title/aria-label de chaque note et ligne de caractéristiques : reconstruits ici (et non en
// data-i18n, qui ne fait aucune interpolation de token). Appelée au premier rendu ET à chaque
// changement de langue (cf. onTranslationsChanged) puisque renderHardware() ne tourne qu'une
// fois.
function updateRatingLabels() {
    document.querySelectorAll('.hw-card').forEach((card) => {
        const item = HARDWARE.find((h) => h.id === card.dataset.id);
        const desc = card.querySelector('.hw-card-desc');
        if (item && desc) desc.textContent = hwTraits(item);
    });
    document.querySelectorAll('.hw-card-rating').forEach((el) => {
        const label = tr('installer_hw_rating_aria', { score: el.dataset.score });
        el.setAttribute('title', label);
        el.setAttribute('aria-label', label);
    });
}

// Choisir ne lance plus rien : la sélection est un état visible, et c'est le bouton du pied de la
// fenêtre qui déclenche. Sans quoi il n'y aurait aucun moment pour choisir une version.
async function selectHardware(item) {
    selected = item;

    document.querySelectorAll('#step2 .box-card, #step2 .hw-card').forEach((el) => {
        el.classList.toggle('is-selected', el.dataset.id === item.id);
    });
    $('btnToVersion').disabled = false;

    // Note bouton-poussoir : uniquement pertinente pour le boîtier Wi-fi & Ethernet (le Wi-fi
    // seul n'a pas ce mode d'entrée en flash manuel).
    $('boxEthBootNotice').hidden = item.id !== 'box_eth';

    // C'est buildVersionSelect() qui décide si le bouton s'active : une carte peut très bien
    // n'avoir aucune version en ligne.
    await buildVersionSelect();
}

/* ------------------------------------------------------------------ Version */

// Le catalogue ne change qu'au déploiement, mais il n'est pas versionné dans l'URL comme le sont
// le CSS et le JS (cf. version_docs.py) : `no-cache` impose une revalidation, donc un 304 la
// plupart du temps et la liste à jour dès la release suivante.
async function chargerCatalogue() {
    if (catalogue) return catalogue;
    const res = await fetch(INDEX_PATH, { cache: 'no-cache' });
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    catalogue = await res.json();
    return catalogue;
}

// Trois sortes d'entrées, dans cet ordre : les versions installables d'un clic pour CETTE carte ;
// celles qui sont bien sur le site mais ne proposent pas cette carte-là (les 2.x n'ont pas de
// boîtiers, et leur ESP32-S3 se décline en deux tailles de flash qu'on ne devine pas) ; puis
// toutes les autres releases du dépôt. Les deux dernières sortes sont grisées et renvoient au
// téléversement : elles existent, elles s'installent, mais pas en un clic.
async function buildVersionSelect() {
    const sel = $('fwVersion');
    const attente = document.createElement('option');
    attente.textContent = tr('installer_version_loading');
    sel.replaceChildren(attente);
    sel.disabled = true;
    $('startFlashBtn').disabled = true;

    let cat;
    try {
        cat = await chargerCatalogue();
    } catch (err) {
        attente.textContent = tr('installer_version_unavailable');
        return;
    }

    const options = [];
    let installables = 0;
    for (const v of cat.versions) {
        const zip = v.cartes[selected.id];
        const o = document.createElement('option');
        if (zip) {
            o.value = zip;
            o.dataset.puce = cat.puces[selected.id];
            o.dataset.tag = v.tag;
            o.textContent = v.prerelease ? tr('installer_version_pre', { version: v.tag }) : v.tag;
            if (v.prerelease) o.dataset.pre = '1';
            installables++;
        } else {
            o.disabled = true;
            o.textContent = tr('installer_version_manual', { version: v.tag });
        }
        options.push(o);
    }
    for (const v of cat.manuelles || []) {
        const o = document.createElement('option');
        o.disabled = true;
        o.textContent = tr('installer_version_manual', { version: v.tag });
        options.push(o);
    }

    if (!installables) {
        const aucune = document.createElement('option');
        aucune.disabled = true;
        aucune.textContent = tr('installer_version_none');
        options.unshift(aucune);
    }
    sel.replaceChildren(...options);
    // Une liste dont toutes les entrées sont grisées n'a rien à offrir : elle reste inerte.
    sel.disabled = !installables;
    $('startFlashBtn').disabled = !installables;
    majPreReleaseNotice();
    majLangSelect();
}

// Une pré-version se choisit sciemment. Le libellé la signale déjà, mais il disparaît dès que la
// liste se referme : l'avertissement, lui, reste sous les yeux jusqu'au clic sur « Installer ».
function majPreReleaseNotice() {
    const choix = $('fwVersion').selectedOptions[0];
    $('preReleaseNotice').hidden = !(choix && choix.dataset.pre === '1');
}

function versionCourante() {
    const choix = $('fwVersion').selectedOptions[0];
    if (!choix || !choix.dataset.tag || !catalogue) return null;
    return catalogue.versions.find((v) => v.tag === choix.dataset.tag) || null;
}

// Jusqu'à la génération 5 de la table, le C6 avait la sienne (8 Mo) : ses versions de cette époque
// publient encore une variante « c6 », les suivantes partagent celle des autres cartes.
function varianteFs(langues) {
    if (!selected || selected.kind === 'box') return null;
    return selected.id === 'esp32c6' && langues && langues.offsets && langues.offsets.c6 ? 'c6' : '4mb';
}

function majLangSelect() {
    const champ = $('langField');
    const sel = $('fsLang');
    const version = versionCourante();
    const langues = version && version.langues;
    const variante = varianteFs(langues);
    const nomNatif = (code) => (langues && langues.natives && langues.natives[code]) || code;
    const codes = langues && variante && langues.offsets && langues.offsets[variante]
        ? Object.keys(langues.packs).filter((c) => langues.packs[c][variante])
        : [];
    if (!codes.length) {
        champ.hidden = true;
        sel.replaceChildren();
        return;
    }
    codes.sort((a, b) => nomNatif(a).localeCompare(nomNatif(b)));
    const anglais = document.createElement('option');
    anglais.value = '';
    anglais.textContent = tr('installer_lang_english_only');
    const options = [anglais];
    for (const code of codes) {
        const o = document.createElement('option');
        o.value = code;
        o.textContent = nomNatif(code);
        options.push(o);
    }
    sel.replaceChildren(...options);
    if (codes.includes(SiteLayout.lang)) sel.value = SiteLayout.lang;
    champ.hidden = false;
}

/* ------------------------------------------------------------------ Téléversement manuel */

/* UNIQUEMENT des images complètes. Elles s'écrivent à l'adresse 0 et réécrivent la table de
 * partitions au passage : elles sont donc justes quoi qu'il y ait déjà sur la puce. Une
 * installation partielle devrait connaître les offsets de la table DÉJÀ EN PLACE, et ceux-ci
 * diffèrent d'une génération à l'autre -- LittleFS à 0x290000 sur la v2 amont, spiffs à 0x370000
 * sur la v3, et le garde-fou check_partition_layout.py en mentionne encore une autre. Les lire
 * sur la puce demanderait ESPLoader, que le paquet embarqué n'exporte pas.
 *
 * Le nom du fichier porte la puce visée, sur trois conventions différentes :
 *   v3            ESPSomfyRTS_<ver>_factory_esp32s3.zip, ..._factory_esp32_BOX_wifi.zip
 *   v2 (2.5.x)    SomfyController.onboard.esp32s3_4mb.bin.zip
 *   v2 (<= 2.4.7) SomfyController.onboard.esp32s3.bin.zip
 * D'où une reconnaissance par motifs, du plus spécifique au plus général : "esp32" est un préfixe
 * de tous les autres, il doit donc passer en dernier. */
const FAMILLES = [
    [/esp32-?s3/i, 'ESP32-S3'],
    [/esp32-?s2/i, 'ESP32-S2'],
    [/esp32-?c3/i, 'ESP32-C3'],
    [/esp32/i, 'ESP32'],
];

let manualBlob = null;
// Modèle de puce déduit du NOM du fichier, seule source disponible : rien dans une image fusionnée
// ne dit à quelle puce elle est destinée, et la lire sur l'appareil demanderait ESPLoader, que le
// paquet embarqué n'exporte pas. Le nom d'origine des releases le porte toujours -- d'où le refus
// net quand il a été renommé, plutôt qu'une liste déroulante que l'utilisateur devrait remplir
// alors qu'il vient déjà de choisir son fichier.
let manualChip = null;

function familleDepuisNom(nom) {
    for (const [motif, famille] of FAMILLES) {
        if (motif.test(nom)) return famille;
    }
    return null;
}

function manualErreur(message) {
    const el = $('manualError');
    el.textContent = message || '';
    el.hidden = !message;
}

// Lecture d'archive maison plutôt qu'une bibliothèque : il n'y a qu'une entrée à extraire, et
// DecompressionStream fait tout le travail de décompression. On passe par le RÉPERTOIRE CENTRAL
// (en fin de fichier) et non par l'en-tête local : c'est la seule source qui porte toujours la
// taille compressée, un zip écrit en flux la laissant à zéro en tête.
async function lireArchive(fichier) {
    const buf = new Uint8Array(await fichier.arrayBuffer());
    const dv = new DataView(buf.buffer);

    let eocd = -1;
    const plancher = Math.max(0, buf.length - 65557);
    for (let i = buf.length - 22; i >= plancher; i--) {
        if (dv.getUint32(i, true) === 0x06054b50) { eocd = i; break; }
    }
    if (eocd < 0) throw new Error(tr('installer_manual_zip_error'));

    const entrees = dv.getUint16(eocd + 10, true);
    let p = dv.getUint32(eocd + 16, true);
    for (let n = 0; n < entrees; n++) {
        if (dv.getUint32(p, true) !== 0x02014b50) throw new Error(tr('installer_manual_zip_error'));
        const methode = dv.getUint16(p + 10, true);
        const taille = dv.getUint32(p + 20, true);
        const lNom = dv.getUint16(p + 28, true);
        const lExtra = dv.getUint16(p + 30, true);
        const lComm = dv.getUint16(p + 32, true);
        const debutLocal = dv.getUint32(p + 42, true);
        const nom = new TextDecoder().decode(buf.subarray(p + 46, p + 46 + lNom));
        p += 46 + lNom + lExtra + lComm;
        if (!nom.toLowerCase().endsWith('.bin')) continue;

        // Les longueurs nom/extra de l'en-tête LOCAL peuvent différer de celles du répertoire
        // central : c'est lui qui donne le vrai début des données.
        const lNom2 = dv.getUint16(debutLocal + 26, true);
        const lExtra2 = dv.getUint16(debutLocal + 28, true);
        const debut = debutLocal + 30 + lNom2 + lExtra2;
        const donnees = buf.subarray(debut, debut + taille);

        if (methode === 0) return { nom, blob: new Blob([donnees]) };
        if (methode === 8) {
            const flux = new Blob([donnees]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
            return { nom, blob: await new Response(flux).blob() };
        }
        throw new Error(tr('installer_manual_zip_error'));
    }
    throw new Error(tr('installer_manual_no_bin'));
}

async function onManualFile() {
    manualBlob = null;
    manualChip = null;
    manualErreur('');
    $('manualFlashBtn').disabled = true;
    $('manualStatus').textContent = '';

    const fichier = $('manualFile').files[0];
    const libelle = $('manualFileName');
    libelle.textContent = fichier ? fichier.name : tr('installer_manual_choose');
    libelle.classList.toggle('is-set', !!fichier);
    if (!fichier) return;

    manualChip = familleDepuisNom(fichier.name);
    if (!manualChip) {
        manualErreur(tr('installer_manual_chip_unknown'));
        return;
    }

    // Le nom dit de quelle génération vient l'image : on ouvre l'onglet qui la décrit, pour que
    // la légende sous les yeux soit celle du fichier retenu.
    const nomBas = fichier.name.toLowerCase();
    if (nomBas.includes('onboard')) activerOnglet($('tabV2'));
    else if (nomBas.includes('factory')) activerOnglet($('tabV3'));

    $('manualStatus').textContent = tr('installer_manual_reading');
    try {
        if (fichier.name.toLowerCase().endsWith('.zip')) {
            const { nom, blob } = await lireArchive(fichier);
            manualBlob = blob;
            $('manualStatus').textContent = tr('installer_manual_ready', { nom, taille: Math.round(blob.size / 1024), puce: manualChip });
        } else {
            manualBlob = fichier;
            $('manualStatus').textContent = tr('installer_manual_ready', { nom: fichier.name, taille: Math.round(fichier.size / 1024), puce: manualChip });
        }
    } catch (err) {
        $('manualStatus').textContent = '';
        manualErreur(err.message || String(err));
        return;
    }
    $('manualFlashBtn').disabled = false;
}

// flash.js sait résoudre un manifeste en blob: (il le teste explicitement avant de le résoudre
// contre location), et une URL blob: passée en `path` se résout en elle-même : le fichier local
// se donne donc à la bibliothèque sans rien changer au paquet embarqué.
// Le manifeste n'annonce QU'UNE famille de puce, celle choisie dans la fenêtre : si la puce
// détectée ne correspond pas, flash.js abandonne sur "not_supported" avant la moindre écriture.
// C'est tout ce qui sépare l'utilisateur d'une image de C3 écrite sur un ESP32.
async function startManualFlash() {
    if (!isCompatible() || !port || !manualBlob || !manualChip) return;

    closeManualOverlay();
    await stopLogs();
    closeLogs();

    const url = URL.createObjectURL(manualBlob);
    const manifest = {
        name: $('manualFile').files[0].name,
        version: '',
        builds: [{ chipFamily: manualChip, parts: [{ path: url, offset: 0 }] }],
    };

    if (port.readable || port.writable) {
        try { await port.close(); } catch (err) { /* au pire flash() échouera proprement */ }
    }

    openFlashDialog();
    try {
        await flash(onFlashEvent, port, url, manifest, true);
    } finally {
        URL.revokeObjectURL(url);
    }
}

function openManualOverlay() {
    if (!port) return;
    $('manualOverlay').hidden = false;
}

function closeManualOverlay() {
    $('manualOverlay').hidden = true;
}

/* ------------------------------------------------------------------ Fenêtre de flash maison */

// Même spinner que ui.waitMessage() côté appareil (data-dev/js/30-ui-binder.js, .wait-spinner
// dans overlays.css) : deux cercles dans un viewBox de 50, l'anneau de fond puis l'arc animé.
// Et mêmes icônes svg-warning/svg-error/svg-success que ui.serviceError() (symboles définis en
// bas de installer/index.html), plutôt que des emoji.
const WAIT_SPINNER = '<svg class="wait-spinner" viewBox="25 25 50 50">'
    + '<circle class="wait-spinner-track" cx="50" cy="50" r="20" fill="none" stroke-width="3"/>'
    + '<circle class="wait-spinner-arc" cx="50" cy="50" r="20" fill="none" stroke-width="3" stroke-miterlimit="10"/>'
    + '</svg>';
const flashIcons = {
    busy: WAIT_SPINNER,
    progress: WAIT_SPINNER,
    success: '<svg class="flash-dialog-svg-icon"><use href="#svg-success"/></svg>',
    error: '<svg class="flash-dialog-svg-icon"><use href="#svg-error"/></svg>',
};

// 'busy' et 'progress' partagent la même icône (WAIT_SPINNER) : pendant l'écriture, onFlashEvent
// appelle setFlashDialog() à chaque pourcentage reçu (potentiellement plusieurs fois par
// seconde). Sans ce garde-fou, innerHTML est réécrit à chaque appel -> le spinner repart de zéro
// avant même d'avoir complété un tour, l'animation paraît saccadée. On ne touche à l'icône que
// lorsque sa catégorie change réellement.
const ICON_CATEGORY = { busy: 'spinner', progress: 'spinner', success: 'success', error: 'error' };
let lastIconCategory = null;

let flashLogLines = [];

function logFlashLine(text) {
    const time = new Date().toLocaleTimeString();
    flashLogLines.push(`[${time}] ${text}`);
    const content = $('flashLogContent');
    content.textContent = flashLogLines.join('\n');
    content.scrollTop = content.scrollHeight;
}

function setFlashDialog(kind, title, message, pct) {
    const category = ICON_CATEGORY[kind] || 'spinner';
    if (category !== lastIconCategory) {
        $('flashDialogIcon').innerHTML = flashIcons[kind] || WAIT_SPINNER;
        lastIconCategory = category;
    }
    $('flashDialogTitle').textContent = title;
    $('flashDialogMessage').textContent = message || '';
    logFlashLine(message ? `${title} -- ${message}` : title);

    const progress = $('flashProgress');
    if (kind === 'progress' && typeof pct === 'number') {
        progress.hidden = false;
        progress.classList.remove('indeterminate');
        $('flashProgressBar').style.width = `${pct}%`;
    } else if (kind === 'busy') {
        progress.hidden = false;
        progress.classList.add('indeterminate');
    } else {
        progress.hidden = true;
    }

    const closable = kind === 'success' || kind === 'error';
    $('flashDialogActions').hidden = !closable;
    $('flashDialog').classList.toggle('is-error', kind === 'error');
}

function openFlashDialog() {
    flashOk = false;
    // Mémorisée une seule fois : openFlashDialog() peut être rappelée pendant l'étape 4 même.
    if (currentStep !== 4) stepBeforeFlash = currentStep;
    flashLogLines = [];
    $('flashLogContent').textContent = '';
    $('flashLog').hidden = true;
    $('flashLogToggle').textContent = tr('installer_flash_show_logs');
    goStep(4);
    setFlashDialog('busy', tr('installer_flash_state_initializing'), '');
}

// « Fermer » après un échec : retour là d'où le flash est parti (étape 3, ou étape 1 pour un
// téléversement manuel). Après un succès on est déjà passé à l'étape 5.
function closeFlashDialog() {
    goStep(flashOk ? 1 : stepBeforeFlash);
}

function toggleFlashLog() {
    const log = $('flashLog');
    log.hidden = !log.hidden;
    $('flashLogToggle').textContent = tr(log.hidden ? 'installer_flash_show_logs' : 'installer_flash_hide_logs');
    if (!log.hidden) $('flashLogContent').scrollTop = $('flashLogContent').scrollHeight;
}

function download(name, text) {
    const blob = new Blob([text], { type: 'text/plain' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = name;
    a.click();
    URL.revokeObjectURL(url);
}

// Traduit chaque évènement de flash.js (cf. son code source, réexporté par esp-web-tools) en
// mise à jour de notre fenêtre. Toujours défensif sur les champs (`details` diffère selon
// `state`) : un champ absent/inattendu retombe sur le message brut de la bibliothèque plutôt que
// de planter l'affichage.
function onFlashEvent(ev) {
    const chip = ev.chipFamily || '';
    switch (ev.state) {
        case 'initializing':
            setFlashDialog('busy',
                ev.details && ev.details.done
                    ? tr('installer_flash_state_connected', { chip })
                    : tr('installer_flash_state_initializing'),
                '');
            break;
        case 'preparing':
            setFlashDialog('busy', tr('installer_flash_state_preparing'), '');
            break;
        case 'erasing':
            setFlashDialog('busy', tr('installer_flash_state_erasing'), '');
            break;
        case 'writing': {
            const pct = ev.details && typeof ev.details.percentage === 'number' ? ev.details.percentage : 0;
            setFlashDialog('progress', tr('installer_flash_state_writing', { pct }), '', pct);
            break;
        }
        case 'finished':
            setFlashDialog('success', tr('installer_flash_state_finished_title'), tr('installer_flash_state_finished_body'));
            flashOk = true;
            goStep(5);
            break;
        case 'error': {
            const code = ev.details && ev.details.error;
            let msg;
            if (code === 'not_supported') msg = tr('installer_flash_error_not_supported', { chip });
            else if (code === 'failed_initialize') msg = tr('installer_flash_error_init');
            else msg = tr('installer_flash_error_generic', { message: ev.message || code || '?' });
            setFlashDialog('error', tr('installer_flash_error_title'), msg);
            break;
        }
        default:
            setFlashDialog('busy', ev.message || '', '');
    }
}

// Même dernière ligne droite que le téléversement manuel : une archive, déballée dans le
// navigateur, donnée à flash.js par un manifeste fabriqué en mémoire. Le site n'héberge donc que
// des .zip -- quatre fois moins d'octets que les images extraites, pour un volume transféré
// identique, le CDN de Pages gzippant de toute façon les .bin.
async function startFlash() {
    const choix = $('fwVersion').selectedOptions[0];
    const zipUrl = choix ? choix.value : '';
    const puce = choix ? choix.dataset.puce : '';
    if (!isCompatible() || !port || !zipUrl || !puce) return;

    // La console série tient le port ouvert : flash.js ne pourrait pas l'ouvrir.
    await stopLogs();
    closeLogs();

    openFlashDialog();
    setFlashDialog('busy', tr('installer_flash_state_preparing'), '');

    const version = versionCourante();
    const codeLang = !$('langField').hidden ? $('fsLang').value : '';
    const langues = codeLang && version ? version.langues : null;
    const variante = varianteFs(version && version.langues);

    // Récupéré et déballé AVANT de toucher au port : inutile d'aller plus loin, et surtout de
    // lancer un effacement, si l'image n'est même pas récupérable.
    let image;
    let imageFs = null;
    try {
        const res = await fetch(new URL(zipUrl, SITE_ROOT));
        if (!res.ok) throw new Error(`HTTP ${res.status}`);
        ({ blob: image } = await lireArchive(await res.blob()));
        if (langues) {
            const resFs = await fetch(new URL(langues.packs[codeLang][variante], SITE_ROOT));
            if (!resFs.ok) throw new Error(`HTTP ${resFs.status}`);
            ({ blob: imageFs } = await lireArchive(await resFs.blob()));
        }
    } catch (err) {
        setFlashDialog('error', tr('installer_flash_error_title'), tr('installer_flash_error_image'));
        return;
    }

    // PAS de port.open() ici : flash.js l'ouvre lui-même en interne (esploader.main() ->
    // detectChip() -> connect()). Vérifié en conditions réelles : un port.open() explicite avant
    // flash() fait échouer cette ouverture interne avec "DOMException: Port is already open"
    // (webserial.js), pas la connexion au ROM bootloader elle-même.
    // Filet de sécurité : si le port est resté ouvert (console série mal refermée, tentative
    // précédente interrompue par une erreur), le refermer avant de relancer flash() dessus.
    if (port.readable || port.writable) {
        try { await port.close(); } catch (err) { /* ignoré : au pire flash() échouera proprement */ }
    }

    const url = URL.createObjectURL(image);
    const urlFs = imageFs ? URL.createObjectURL(imageFs) : null;
    const parts = [{ path: url, offset: 0 }];
    if (urlFs) parts.push({ path: urlFs, offset: parseInt(langues.offsets[variante], 16) });
    const manifest = {
        name: 'ESPSomfy-RTS',
        version: choix.dataset.tag || '',
        builds: [{ chipFamily: puce, parts }],
    };
    // eraseFirst=true : effacement complet systématique (cf. commentaire d'en-tête, remplace le
    // "new_install_prompt_erase" du manifeste que seule la boîte de dialogue par défaut lisait).
    try {
        await flash(onFlashEvent, port, url, manifest, true);
    } finally {
        URL.revokeObjectURL(url);
        if (urlFs) URL.revokeObjectURL(urlFs);
    }
}

/* ------------------------------------------------------------------ Console série */

// Aucune dépendance à esp-web-tools ici : Web Serial suffit. `reading` est la promesse de la
// boucle de lecture -- stopLogs() l'attend pour être sûr que le port est bien libéré avant qu'un
// flash ne le réclame.
let logsReader = null;
let logsPipe = null;
let logsLines = [];
// Le flux série arrive par paquets USB, pas par lignes : une ligne peut être coupée en deux
// paquets, et un paquet peut en contenir plusieurs. Ces deux variables portent la ligne en cours
// d'accumulation et l'heure à laquelle son PREMIER caractère est arrivé -- horodater à la fin
// daterait une ligne longue de l'instant où l'appareil a fini de l'écrire, pas de celui où il a
// commencé.
let logsPartial = '';
let logsStamp = '';
const LOGS_BAUD = 115200;

function setLogsText(text) {
    $('logsContent').textContent = text;
}

// [HH:MM:SS] à l'heure locale du navigateur, comme le fait web.esphome.io. Surtout pas l'heure de
// l'appareil : il n'en a pas au démarrage, et c'est justement ce qu'on lit dans ces journaux.
function horodatage() {
    const d = new Date();
    const deuxChiffres = (n) => String(n).padStart(2, '0');
    return `[${deuxChiffres(d.getHours())}:${deuxChiffres(d.getMinutes())}:${deuxChiffres(d.getSeconds())}]`;
}

function appendLogs(chunk) {
    if (logsLines.length === 0 && !logsPartial) setLogsText('');
    if (!logsStamp) logsStamp = horodatage();

    // \r\n comme \n : l'ESP32 termine ses lignes des deux façons selon la bibliothèque qui écrit.
    const morceaux = (logsPartial + chunk).split(/\r?\n/);
    // Le dernier morceau n'est pas terminé par un saut de ligne : il reste en attente.
    logsPartial = morceaux.pop();
    for (const ligne of morceaux) {
        logsLines.push(`${logsStamp} ${ligne}`);
        logsStamp = horodatage();
    }
    if (!logsPartial) logsStamp = '';
    renderLogs();
}

function renderLogs() {
    const el = $('logsContent');
    // Collé en bas TANT QUE l'utilisateur y est déjà : s'il a remonté pour lire, on ne lui
    // arrache pas sa position à chaque ligne reçue.
    const stick = el.scrollTop + el.clientHeight >= el.scrollHeight - 4;
    // La ligne en cours est affichée avec son horodatage sans attendre son saut de ligne, sinon
    // une trace qui s'écrit lentement resterait invisible jusqu'à sa dernière lettre.
    const attente = logsPartial ? `${logsLines.length ? '\n' : ''}${logsStamp} ${logsPartial}` : '';
    el.textContent = logsLines.join('\n') + attente;
    if (stick) el.scrollTop = el.scrollHeight;
}

async function openLogs() {
    if (!port) return;
    logsLines = [];
    logsPartial = '';
    logsStamp = '';
    setLogsText(tr('installer_logs_waiting'));
    $('logsOverlay').hidden = false;

    if (!port.readable) {
        try {
            await port.open({ baudRate: LOGS_BAUD });
        } catch (err) {
            setLogsText(tr('installer_logs_open_error', { message: err.message || String(err) }));
            return;
        }
    }
    readLogs();
}

// Boucle de lecture. TextDecoderStream plutôt qu'un TextDecoder manuel : il recolle les
// caractères multi-octets coupés entre deux paquets USB, ce qu'une conversion paquet par paquet
// casserait (accents tronqués en plein milieu d'une ligne).
async function readLogs() {
    const decoder = new TextDecoderStream();
    // La promesse est retenue : elle ne se règle qu'une fois le tuyau défait, et stopLogs()
    // doit l'attendre avant de fermer le port.
    logsPipe = port.readable.pipeTo(decoder.writable).catch(() => {});
    logsReader = decoder.readable.getReader();
    $('logsDot').classList.add('is-live');
    try {
        for (;;) {
            const { value, done } = await logsReader.read();
            if (done) break;
            if (value) appendLogs(value);
        }
    } catch (err) {
        appendLogs(`\n[${tr('installer_logs_stopped')}] ${err.message || String(err)}\n`);
    } finally {
        $('logsDot').classList.remove('is-live');
    }
}

async function stopLogs() {
    if (logsReader) {
        try { await logsReader.cancel(); } catch (err) { /* déjà fermé */ }
        try { logsReader.releaseLock(); } catch (err) { /* idem */ }
        logsReader = null;
    }
    if (logsPipe) {
        try { await logsPipe; } catch (err) { /* le tuyau signale l'annulation : attendu */ }
        logsPipe = null;
    }
    if (port && (port.readable || port.writable)) {
        try { await port.close(); } catch (err) { /* au pire le prochain open() échouera */ }
    }
    $('logsDot').classList.remove('is-live');
}

function closeLogs() {
    $('logsOverlay').hidden = true;
}

// Réinitialisation matérielle, exactement comme esptool : sur le montage d'auto-reset des cartes
// ESP32, RTS pilote EN (la broche de reset) et DTR pilote IO0. RTS affirmé met EN à la masse,
// donc l'appareil redémarre ; DTR laissé au repos garde IO0 haut, donc un démarrage normal et non
// une entrée en bootloader.
async function resetDevice() {
    if (!port || !port.readable) return;
    try {
        await port.setSignals({ dataTerminalReady: false, requestToSend: true });
        await new Promise((r) => setTimeout(r, 120));
        await port.setSignals({ dataTerminalReady: false, requestToSend: false });
    } catch (err) {
        appendLogs(`\n[${tr('installer_logs_reset_error')}] ${err.message || String(err)}\n`);
    }
}

function clearLogs() {
    logsLines = [];
    logsPartial = '';
    logsStamp = '';
    setLogsText('');
}

/* ------------------------------------------------------------------ Init */

function checkCompat() {
    if (!isCompatible()) {
        $('compatWarning').hidden = false;
        $('btnConnect').disabled = true;
    }
}

async function init() {
    checkCompat();
    initTabs('step2');
    initTabs('manualOverlay');
    renderHardware();

    $('btnConnect').addEventListener('click', connect);
    $('btnDisconnect').addEventListener('click', disconnect);
    $('btnToHardware').addEventListener('click', () => goStep(2));
    $('btnBackHw').addEventListener('click', () => goStep(1));
    $('btnToVersion').addEventListener('click', () => goStep(3));
    $('btnBackVer').addEventListener('click', () => goStep(2));
    $('btnRestart').addEventListener('click', () => goStep(1));
    $('btnDoneLogs').addEventListener('click', openLogs);
    $('fwVersion').addEventListener('change', () => { majPreReleaseNotice(); majLangSelect(); });
    $('startFlashBtn').addEventListener('click', startFlash);
    $('btnManual').addEventListener('click', openManualOverlay);
    $('manualClose').addEventListener('click', closeManualOverlay);
    $('manualFile').addEventListener('change', onManualFile);
    $('manualFlashBtn').addEventListener('click', startManualFlash);
    $('flashDialogClose').addEventListener('click', closeFlashDialog);
    $('flashLogToggle').addEventListener('click', toggleFlashLog);
    $('flashLogDownload').addEventListener('click', () => download('espsomfy-rts-flash-log.txt', flashLogLines.join('\n')));

    $('logsBtn').addEventListener('click', openLogs);
    $('logsClose').addEventListener('click', async () => { await stopLogs(); closeLogs(); });
    $('logsStop').addEventListener('click', stopLogs);
    $('logsClear').addEventListener('click', clearLogs);
    $('logsReset').addEventListener('click', resetDevice);
    // La ligne en cours part avec le reste : télécharger pendant qu'une trace s'écrit ne doit pas
    // la faire disparaître du fichier.
    $('logsDownload').addEventListener('click', () => {
        const tout = logsPartial ? logsLines.concat(`${logsStamp} ${logsPartial}`) : logsLines;
        download('espsomfy-rts-serial-log.txt', tout.join('\n') + '\n');
    });

    // Le port reste ouvert tant que l'onglet vit : le refermer au départ évite de laisser le
    // périphérique verrouillé pour la prochaine application qui voudra l'ouvrir.
    window.addEventListener('beforeunload', () => { if (port && port.readable) port.close().catch(() => {}); });

    // renderHardware() vient d'insérer des data-i18n. Selon l'ordre dans lequel les abonnés à
    // DOMContentLoaded sont appelés, la première traduction de layout.js peut être passée AVANT
    // cette insertion (c'est le cas dès que le dictionnaire est déjà en cache) et laisser les
    // cartes vides : on la rejoue donc explicitement, une fois tout le balisage en place.
    await SiteLayout.ready;
    SiteLayout.apply();
}

document.addEventListener('DOMContentLoaded', init);
