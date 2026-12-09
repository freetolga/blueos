(function () {
        var W = SCR_W, H = SCR_H;
        var bx = (W / 4) | 0;
        var by = (H >> 1);
        var vy = 0;
        var bsz = 6;

        var pw = 14, gap = 36;
        var px = W;
        var gapY = 20 + rand(H - gap - 40);

        while (true) {
                    var k = key();
                    if (k === KEY_BACK) break;
                    if (k === KEY_UP || k === KEY_OK) vy = -5;

                    vy += 1;
                    if (vy > 5) vy = 5;
                    by += vy;

                    px -= 2;
                    if (px + pw < 0) {
                                    px = W;
                                    gapY = 20 + rand(H - gap - 40);
                                }

                    if (by < 0 || by + bsz >= H) break;
                    if (bx + bsz > px && bx < px + pw) {
                                    if (by < gapY || by + bsz > gapY + gap) break;
                                }

                    cls(0x0010);
                    rect(px, 0, pw, gapY, 0x07E0);
                    rect(px, gapY + gap, pw, H - (gapY + gap), 0x07E0);
                    rect(bx, by, bsz, bsz, 0xFFE0);
                    flip();
                    sleep(35);
                }
        cls(0); flip();
})();
