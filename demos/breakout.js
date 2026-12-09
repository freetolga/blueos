(function () {
    var W = SCR_W, H = SCR_H;
    var pw = (W / 5) | 0; if (pw < 24) pw = 24;
    var ph = 5, py = H - 14, bsz = 4;
    var cols = 8, rows = 4, mx = 4, gap = 2, topY = 10;
    var bw = ((W - mx * 2 - gap * (cols - 1)) / cols) | 0;
    var bh = 6;
    var colors = [0xF800, 0xFD20, 0xFFE0, 0x07E0];

    var bricks = [];
    var rem = cols * rows;
    for (var i = 0; i < rem; i++) bricks[i] = 1;

    var px = ((W - pw) / 2) | 0;
    var bx = ((W - bsz) / 2) | 0;
    var by = py - bsz - 2;
    var vx = 2, vy = -2;

    while (rem > 0) {
        var k = key();
        if (k === KEY_BACK) break;
        if (k === KEY_LEFT)  px -= (pw / 2) | 0;
        if (k === KEY_RIGHT) px += (pw / 2) | 0;
        if (px < mx) px = mx;
        if (px + pw > W - mx) px = W - mx - pw;

        bx += vx; by += vy;
        if (bx <= mx) { bx = mx; vx = -vx; }
        else if (bx + bsz >= W - mx) { bx = W - mx - bsz; vx = -vx; }
        if (by <= 4) { by = 4; vy = -vy; }
        if (by + bsz >= H) break;

        if (vy > 0 && by + bsz >= py && by <= py + ph && bx + bsz >= px && bx <= px + pw) {
            by = py - bsz; vy = -vy;
            var hit = (bx + (bsz >> 1)) - (px + (pw >> 1));
            if (hit < -(pw >> 2) && vx > -3) vx--;
            else if (hit > (pw >> 2) && vx < 3) vx++;
        }

        for (var r = 0; r < rows; r++) {
            for (var c = 0; c < cols; c++) {
                var idx = r * cols + c;
                if (!bricks[idx]) continue;
                var rx = mx + c * (bw + gap);
                var ry = topY + r * (bh + gap);
                if (bx + bsz >= rx && bx <= rx + bw && by + bsz >= ry && by <= ry + bh) {
                    bricks[idx] = 0; rem--; vy = -vy;
                    r = rows; break;
                }
            }
        }

        cls(0);
        for (var r2 = 0; r2 < rows; r2++) {
            for (var c2 = 0; c2 < cols; c2++) {
                if (bricks[r2 * cols + c2]) {
                    rect(mx + c2 * (bw + gap), topY + r2 * (bh + gap), bw, bh, colors[r2]);
                }
            }
        }
        rect(px, py, pw, ph, 0xFFFF);
        rect(bx, by, bsz, bsz, 0x07FF);
        flip();
        sleep(25);
    }
    cls(0); flip();
})();
