// Tekent een cassette: grijze behuizing, crème etiket met regenboogstrepen,
// venster met draaiende spoelen. Zelfde code in de mockup (HTML canvas) en de app (QML Canvas).
// o: { bg, fg, dim, title, artist, progress (0..1), angleL, angleR, scroll (s),
//      cover (afbeelding of url, of null) }
// Tekencoördinaten: 380 x 236, geschaald naar W x H.
function cassetteReelRadius(progress, left) {
    var minR = 14, maxR = 25;
    var f = Math.max(0, Math.min(1, progress));
    return minR + (maxR - minR) * Math.sqrt(left ? 1 - f : f);
}
function cassetteDraw(ctx, W, H, o) {
    var BODY = "#3d4046", BODY_DARK = "#2b2d32", EDGE = "#22242a", RIDGE = "#4a4e55";
    var CREAM = "#f1e7cd", INK = "#2c2a26", INK_DIM = "#6b6457";
    var STRIPES = ["#3f9a94", "#79b49a", "#f2c14e", "#f39237", "#e8613a", "#d9443c"];
    var TAPE = "#4b3a2c";

    function rr(x, y, w, h, r) {
        ctx.beginPath();
        ctx.moveTo(x + r, y);
        ctx.arcTo(x + w, y, x + w, y + h, r);
        ctx.arcTo(x + w, y + h, x, y + h, r);
        ctx.arcTo(x, y + h, x, y, r);
        ctx.arcTo(x, y, x + w, y, r);
        ctx.closePath();
    }
    function pill(x, y, w, h) {
        var r = h / 2;
        ctx.beginPath();
        ctx.moveTo(x + r, y);
        ctx.lineTo(x + w - r, y);
        ctx.arc(x + w - r, y + r, r, -Math.PI / 2, Math.PI / 2, false);
        ctx.lineTo(x + r, y + h);
        ctx.arc(x + r, y + r, r, Math.PI / 2, Math.PI * 1.5, false);
        ctx.closePath();
    }
    function circle(x, y, r) { ctx.beginPath(); ctx.arc(x, y, r, 0, Math.PI * 2, false); }
    function scrollText(text, x, y, w, size, font) {
        ctx.font = font;
        var tw = ctx.measureText(text).width;
        ctx.save();
        ctx.beginPath();
        ctx.rect(x, y - size, w, size * 1.4);
        ctx.clip();
        if (tw <= w) {
            ctx.fillText(text, x, y);
        } else {
            var gap = 40, off = (o.scroll * 30) % (tw + gap);
            ctx.fillText(text, x - off, y);
            ctx.fillText(text, x - off + tw + gap, y);
        }
        ctx.restore();
    }
    function screw(x, y) {
        circle(x, y, 6);
        ctx.fillStyle = EDGE; ctx.fill();
        circle(x, y, 4.5);
        ctx.fillStyle = "#55595f"; ctx.fill();
        ctx.strokeStyle = EDGE; ctx.lineWidth = 1.4;
        ctx.beginPath();
        ctx.moveTo(x - 3, y - 3); ctx.lineTo(x + 3, y + 3);
        ctx.moveTo(x + 3, y - 3); ctx.lineTo(x - 3, y + 3);
        ctx.stroke();
    }
    function hub(cx, cy, angle) {
        circle(cx, cy, 13);
        ctx.fillStyle = "#e9e6df"; ctx.fill();
        circle(cx, cy, 8);
        ctx.fillStyle = BODY_DARK; ctx.fill();
        ctx.fillStyle = "#e9e6df";
        for (var i = 0; i < 6; i++) {
            ctx.save();
            ctx.translate(cx, cy);
            ctx.rotate(angle + i * Math.PI / 3);
            ctx.fillRect(-1.6, -8.5, 3.2, 3.5);
            ctx.restore();
        }
    }

    ctx.clearRect(0, 0, W, H);
    ctx.save();
    ctx.scale(W / 380, H / 236);
    ctx.lineJoin = "round";
    ctx.textAlign = "left";

    // behuizing met fijne ribbels langs de randen
    rr(2, 2, 376, 232, 12);
    ctx.fillStyle = BODY; ctx.fill();
    ctx.lineWidth = 2; ctx.strokeStyle = EDGE;
    ctx.stroke();
    ctx.strokeStyle = RIDGE; ctx.lineWidth = 1;
    for (var gx = 30; gx < 352; gx += 4) {
        ctx.beginPath(); ctx.moveTo(gx, 5); ctx.lineTo(gx, 11); ctx.stroke();
    }
    for (var gy = 30; gy < 170; gy += 4) {
        ctx.beginPath(); ctx.moveTo(6, gy); ctx.lineTo(14, gy); ctx.stroke();
        ctx.beginPath(); ctx.moveTo(366, gy); ctx.lineTo(374, gy); ctx.stroke();
    }

    // schroeven in de hoeken
    screw(15, 15); screw(365, 15); screw(15, 221); screw(365, 221);

    // etiket
    var lx = 24, ly = 14, lw = 332, lh = 156;
    rr(lx, ly, lw, lh, 6);
    ctx.fillStyle = CREAM; ctx.fill();

    // regenboogstrepen
    var sy0 = 66, sh = 13;
    for (var s = 0; s < STRIPES.length; s++) {
        ctx.fillStyle = STRIPES[s];
        ctx.fillRect(lx, sy0 + s * sh, lw, sh);
    }

    // albumhoes als kleine sticker rechtsboven op het etiket
    var cx0 = 305, cy0 = 19, cs = 42;
    ctx.fillStyle = CREAM;
    ctx.fillRect(cx0 - 3, cy0 - 3, cs + 6, cs + 6);
    if (o.cover) {
        ctx.drawImage(o.cover, cx0, cy0, cs, cs);
    } else {
        ctx.fillStyle = "#e3d8bb";
        ctx.fillRect(cx0, cy0, cs, cs);
        ctx.fillStyle = INK_DIM;
        ctx.textAlign = "center";
        ctx.font = "bold 26px monospace";
        ctx.fillText("♪", cx0 + cs / 2, cy0 + cs / 2 + 9);
        ctx.textAlign = "left";
    }

    // titel en artiest bovenaan op het etiket
    ctx.fillStyle = INK;
    scrollText(o.title || "", 36, 37, 256, 19, "bold 19px monospace");
    ctx.fillStyle = INK_DIM;
    scrollText(o.artist || "", 36, 57, 256, 14, "14px monospace");
    ctx.fillStyle = INK;
    ctx.font = "bold 11px monospace";
    ctx.fillText("A  ·  C-90", 36, 163);

    // venster met spoelen
    // gecentreerd op de cassette (midden x = 190)
    var wx = 106, wy = 82, ww = 168, wh = 56;
    var rl = 145, rrx = 235, rcy = wy + wh / 2;
    pill(wx - 4, wy - 4, ww + 8, wh + 8);
    ctx.fillStyle = BODY_DARK; ctx.fill();
    pill(wx, wy, ww, wh);
    ctx.fillStyle = "#1c1d21"; ctx.fill();
    ctx.fillStyle = TAPE;
    circle(rl, rcy, cassetteReelRadius(o.progress, true)); ctx.fill();
    circle(rrx, rcy, cassetteReelRadius(o.progress, false)); ctx.fill();
    // kijkvenstertje in het midden
    ctx.fillStyle = "rgba(255,255,255,0.10)";
    ctx.fillRect(176, wy + 14, 28, wh - 28);
    ctx.strokeStyle = "rgba(255,255,255,0.35)"; ctx.lineWidth = 1;
    ctx.strokeRect(176, wy + 14, 28, wh - 28);
    hub(rl, rcy, o.angleL);
    hub(rrx, rcy, o.angleR);

    // onderkant met koppen en geleidegaatjes
    ctx.beginPath();
    ctx.moveTo(84, 234); ctx.lineTo(102, 180); ctx.lineTo(278, 180); ctx.lineTo(296, 234);
    ctx.closePath();
    ctx.fillStyle = BODY_DARK; ctx.fill();
    ctx.lineWidth = 1.5; ctx.strokeStyle = EDGE; ctx.stroke();
    ctx.strokeStyle = RIDGE; ctx.lineWidth = 1;
    for (var bx = 112; bx < 270; bx += 4) {
        ctx.beginPath(); ctx.moveTo(bx, 184); ctx.lineTo(bx, 190); ctx.stroke();
    }
    screw(190, 199);
    ctx.fillStyle = "#15161a";
    circle(128, 218, 6); ctx.fill();
    circle(252, 218, 6); ctx.fill();
    ctx.fillRect(158, 212, 12, 12);
    ctx.fillRect(210, 212, 12, 12);
    // lichte rand om de cassette, met een donkere er net binnen; als laatste, zodat niets eroverheen valt
    if (o.edge) {
        rr(4.5, 4.5, 371, 227, 10);
        ctx.lineWidth = 2; ctx.strokeStyle = EDGE; ctx.stroke();
        rr(2, 2, 376, 232, 12);
        ctx.lineWidth = 3; ctx.strokeStyle = o.edge; ctx.stroke();
    }
    ctx.restore();
}
