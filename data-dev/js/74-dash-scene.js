// Illustrations des tuiles du tableau de bord : l'icône du sprite recadrée bord à bord, d'après la position.
const dashScene = {
    kind(type) {
        if (type === 0) return 'roller';
        if (type === 1) return 'blind';
        if (type === 2 || type === 7 || type === 8) return 'drapery';
        if (type === 3) return 'awning';
        if (type === 5 || type === 6) return 'garage';
        if (type === 9 || type === 10) return 'switch';
        if (type >= 11 && type <= 16) return 'gate';
        return 'shutter';
    },
    CROP: { shutter: '11.5 11 25 28.5', garage: '9 17 30 25.6', switch: '11 11 26 26' },
    tileArtClass(type) {
        const k = this.kind(type);
        return k === 'drapery' || k === 'awning' ? ' is-drape' : k === 'switch' ? ' is-switch' : '';
    },
    tileArt(shade, p) {
        const t = shade.shadeType, k = this.kind(t);
        if (k === 'switch') return `<svg class="dcard-art-svg" viewBox="${this.CROP.switch}" preserveAspectRatio="xMidYMid meet" style="--shade-position:${p};--fpos:${p}%" aria-hidden="true"><use href="#dt-svg-switch${t === 9 ? 1 : 2}" width="48" height="48"></use></svg>`;
        const back = k === 'gate' ? '' : `<div class="dcard-art-back"><svg viewBox="${this.CROP[k === 'garage' ? 'garage' : 'shutter']}" preserveAspectRatio="none" aria-hidden="true"><use href="#dtw-svg-${k === 'garage' ? 'garage' : 'shutter'}" width="48" height="48"></use></svg></div>`;
        return `${back}<svg class="cover-fx" aria-hidden="true"></svg>`;
    },
    gateArt(type, pos) {
        const p = pos / 100, swing = type === 12 || type === 15, right = type === 13 || type === 16;
        const tr = 'transition:transform .4s ease-in-out', ns = 'vector-effect="non-scaling-stroke"';
        const n = w => Math.max(3, Math.round(w / 5.5));
        const leaf = (x, w) => `<rect x="${x}" y="17" width="${w}" height="4" fill="var(--dt-panel)"/><rect x="${x}" y="62" width="${w}" height="8" fill="var(--dt-panel)"/>`
            + Array.from({ length: n(w) + 1 }, (_, i) => `<rect x="${(x + i * (w - 1.6) / n(w)).toFixed(2)}" y="17" width="1.6" height="53" fill="var(--dt-panel)"/>`).join('')
            + `<rect x="${x}" y="17" width="3.4" height="53" rx="1" fill="var(--dt-stile)"/><rect x="${x + w - 3.4}" y="17" width="3.4" height="53" rx="1" fill="var(--dt-stile)"/><rect x="${x}" y="17" width="${w}" height="3" rx="1" fill="var(--dt-stile)"/>`;
        const L = 11, W = 78, mid = L + W / 2;
        const leaves = swing
            ? `<g style="transform-box:fill-box;transform-origin:left center;transform:scaleX(${p});${tr}">${leaf(L, W / 2 - .6)}</g><g style="transform-box:fill-box;transform-origin:right center;transform:scaleX(${p});${tr}">${leaf(mid + .6, W / 2 - .6)}</g>`
            : `<g style="transform:translateX(${((right ? 1 : -1) * (1 - p) * (W + 14)).toFixed(1)}px);${tr}">${leaf(L, W)}</g>`;
        const wall = (x) => `<rect x="${x}" y="11" width="7.6" height="59" fill="var(--dt-wall)"/><rect x="${x}" y="11" width="7.6" height="1.6" fill="var(--dt-wall2)"/>`;
        return `<svg class="dcard-art-svg" viewBox="0 0 100 76" preserveAspectRatio="none" aria-hidden="true"><rect width="100" height="76" fill="url(#dt-glass)"/><path d="M0 52Q8 44 16 50Q24 43 33 49Q42 42 52 48Q61 41 70 48Q80 42 88 49Q95 44 100 48V70H0Z" fill="var(--dt-hedge)"/><rect y="58" width="100" height="12" fill="var(--dt-lawn)"/><path d="M40 70L46 58H54L60 70Z" fill="var(--dt-path)"/><rect y="70" width="100" height="6" fill="var(--dt-ground)"/><path d="M0 72.6H100" stroke="var(--dt-wall2)" stroke-width="1" ${ns}/>`
            + leaves + wall(0) + wall(92.4)
            + `<rect x="7.6" y="14" width="3.6" height="58" rx=".8" fill="var(--dt-stile)"/><rect x="88.8" y="14" width="3.6" height="58" rx=".8" fill="var(--dt-stile)"/></svg>`;
    }
};
