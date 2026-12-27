// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: GPL-3.0-or-later

.pragma library

function clamp(value, lo, hi) {
    return Math.max(lo, Math.min(hi, value));
}

// Frame of a zone on a canvas of (canvasWidth, canvasHeight) with inner and outer gaps.
// Matches 08-Editor PlacementSamples.frame when gaps are equal (default 8 px).
function zoneFrame(x, y, w, h, canvasWidth, canvasHeight, innerGap, outerTop, outerBottom, outerLeft, outerRight, endX, endY) {
    const ex = endX !== undefined ? endX : 1;
    const ey = endY !== undefined ? endY : 1;
    const nearX = x < 0.002 ? outerLeft : innerGap / 2;
    const nearY = y < 0.002 ? outerTop : innerGap / 2;
    const farX = (x + w) > ex - 0.002 ? outerRight : innerGap / 2;
    const farY = (y + h) > ey - 0.002 ? outerBottom : innerGap / 2;
    const left = Math.round(x * canvasWidth) + nearX;
    const top = Math.round(y * canvasHeight) + nearY;
    const right = Math.round((x + w) * canvasWidth) - farX;
    const bottom = Math.round((y + h) * canvasHeight) - farY;
    return {
        "x": left,
        "y": top,
        "width": Math.max(1, right - left),
        "height": Math.max(1, bottom - top)
    };
}

// Converts [[x, y, w, h], ...] into LayoutPreview windows array.
function templatePreviewZones(zones) {
    if (!zones)
        return [];
    return zones.map(z => ({
        "x": z[0],
        "y": z[1],
        "w": z[2],
        "h": z[3],
        "label": "",
        "selected": false
    }));
}

// Splits a Qt PortableText shortcut string like "Ctrl+Shift+H", "Ctrl+K, Ctrl+D", or "Ctrl+,"
// into keycap tokens, matching settings.cpp's PortableText comma grammar.
function shortcutKeys(shortcut) {
    if (!shortcut || shortcut === "")
        return [];
    const raw = String(shortcut);
    const chords = [];
    let current = "";
    let hasNonSpace = false;
    let lastNonSpace = "";
    for (let i = 0; i < raw.length; ++i) {
        const ch = raw[i];
        if (ch === "," && hasNonSpace && lastNonSpace !== "+") {
            chords.push(current);
            current = "";
            hasNonSpace = false;
            lastNonSpace = "";
            continue;
        }
        current += ch;
        if (ch.trim() !== "") {
            hasNonSpace = true;
            lastNonSpace = ch;
        }
    }
    chords.push(current);

    const parts = [];
    for (let c = 0; c < chords.length; ++c) {
        const text = chords[c].trim();
        let token = "";
        for (let i = 0; i < text.length; ++i) {
            if (text[i] === "+" && token !== "") {
                parts.push(token);
                token = "";
            } else {
                token += text[i];
            }
        }
        if (token !== "")
            parts.push(token);
    }
    return parts;
}

// Finds shared internal edges between zones for DividerLayer.
// Each entry: { upright, at, from, to, minAt, maxAt, zoneId1, zoneId2 }.
function computeDividers(zones, minZoneSize) {
    if (!zones || zones.length < 2)
        return [];
    const found = {};
    const near = (a, b) => Math.abs(a - b) < 0.005;
    const minSize = (minZoneSize !== undefined && minZoneSize > 0) ? minZoneSize : 0.05;
    for (let i = 0; i < zones.length; ++i) {
        const a = zones[i];
        if (!a || !a.id)
            continue;
        for (let j = 0; j < zones.length; ++j) {
            if (i === j)
                continue;
            const b = zones[j];
            if (!b || !b.id)
                continue;
            if (near(a.x + a.width, b.x) && b.x > 0.005 && b.x < 0.995) {
                const from = Math.max(a.y, b.y);
                const to = Math.min(a.y + a.height, b.y + b.height);
                if (to - from > 0.01) {
                    const key = "v" + Math.round(b.x * 200);
                    const old = found[key];
                    const pairMin = Math.max(minSize, a.x + minSize);
                    const pairMax = Math.min(1 - minSize, b.x + b.width - minSize);
                    found[key] = {
                        "upright": true,
                        "at": old ? old.at : b.x,
                        "from": old ? Math.min(old.from, from) : from,
                        "to": old ? Math.max(old.to, to) : to,
                        "minAt": old ? Math.max(old.minAt, pairMin) : pairMin,
                        "maxAt": old ? Math.min(old.maxAt, pairMax) : pairMax,
                        "zoneId1": old ? old.zoneId1 : a.id,
                        "zoneId2": old ? old.zoneId2 : b.id
                    };
                }
            }
            if (near(a.y + a.height, b.y) && b.y > 0.005 && b.y < 0.995) {
                const from = Math.max(a.x, b.x);
                const to = Math.min(a.x + a.width, b.x + b.width);
                if (to - from > 0.01) {
                    const key = "h" + Math.round(b.y * 200);
                    const old = found[key];
                    const pairMin = Math.max(minSize, a.y + minSize);
                    const pairMax = Math.min(1 - minSize, b.y + b.height - minSize);
                    found[key] = {
                        "upright": false,
                        "at": old ? old.at : b.y,
                        "from": old ? Math.min(old.from, from) : from,
                        "to": old ? Math.max(old.to, to) : to,
                        "minAt": old ? Math.max(old.minAt, pairMin) : pairMin,
                        "maxAt": old ? Math.min(old.maxAt, pairMax) : pairMax,
                        "zoneId1": old ? old.zoneId1 : a.id,
                        "zoneId2": old ? old.zoneId2 : b.id
                    };
                }
            }
        }
    }
    return Object.values(found).map(edge => {
        if (edge.minAt > edge.maxAt) {
            edge.minAt = edge.at;
            edge.maxAt = edge.at;
        }
        return edge;
    });
}

function formatPercent(value) {
    return Math.round(value * 100) + "%";
}

function formatPixels(value) {
    return Math.round(value) + "px";
}

function toHexByte(channel) {
    const v = Math.max(0, Math.min(255, Math.round(channel * 255)));
    return (v < 16 ? "0" : "") + v.toString(16).toUpperCase();
}

function colorToHexArgb(c) {
    if (!c)
        return "#800078D4";
    return "#" + toHexByte(c.a) + toHexByte(c.r) + toHexByte(c.g) + toHexByte(c.b);
}
