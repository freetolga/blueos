(function () {
    var W = SCR_W, H = SCR_H;
    var pw = 4, ph = (H / 4) | 0;
    var p1y = ((H - ph) / 2) | 0;
    var p2y = p1y;
    var bx = (W >> 1), by = (H >> 1);
    var vx = 2, vy = 2, bsz = 4;

    while (true) {
        var k = key();
        if (k === KEY_BACK) break;
        if (k === KEY_UP)   p1y -= 6;
        if (k === KEY_DOWN) p1y += 6;
        if (p1y < 2) p1y = 2;
        if (p1y + ph > H - 2) p1y = H - 2 - ph;

        /* Basit AI rakip */
        var aiMid = p2y + (ph >> 1);
        if (by < aiMid - 2) p2y -= 2;
        else if (by > aiMid + 2) p2y += 2;
        if (p2y < 2) p2y = 2;
        if (p2y + ph > H - 2) p2y = H - 2 - ph;

        bx += vx; by += vy;
        if (by <= 2 || by + bsz >= H - 2) vy = -vy;

        if (vx < 0 && bx <= 8 + pw && by + bsz >= p1y && by <= p1y + ph) {
            bx = 8 + pw; vx = -vx;
        }
        if (vx > 0 && bx + bsz >= W - 8 - pw && by + bsz >= p2y && by <= p2y + ph) {
            bx = W - 8 - pw - bsz; vx = -vx;
        }

        if (bx < 0 || bx > W) {
            bx = (W >> 1); by = (H >> 1);
            vx = (vx > 0) ? -2 : 2;
        }

        cls(0);
        for (var y = 4; y < H - 4; y += 8) rect((W >> 1) - 1, y, 2, 4, 0x4208);
        rect(8, p1y, pw, ph, 0x07E0);
        rect(W - 8 - pw, p2y, pw, ph, 0xF800);
        rect(bx, by, bsz, bsz, 0xFFFF);
        flip();
        sleep(25);
    }
    cls(0); flip();
})();
