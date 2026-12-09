(function () {
    var sz = 6;
    var gw = (SCR_W / sz) | 0;
    var gh = (SCR_H / sz) | 0;
    var sx = [(gw >> 1), (gw >> 1) - 1, (gw >> 1) - 2];
    var sy = [(gh >> 1), (gh >> 1), (gh >> 1)];
    var dx = 1, dy = 0;
    var fx = rand(gw), fy = rand(gh);

    while (true) {
        var k = key();
        if (k === KEY_BACK) break;
        if (k === KEY_UP    && dy === 0) { dx = 0; dy = -1; }
        if (k === KEY_DOWN  && dy === 0) { dx = 0; dy = 1;  }
        if (k === KEY_LEFT  && dx === 0) { dx = -1; dy = 0; }
        if (k === KEY_RIGHT && dx === 0) { dx = 1; dy = 0;  }

        var nx = sx[0] + dx;
        var ny = sy[0] + dy;
        if (nx < 0 || nx >= gw || ny < 0 || ny >= gh) break;

        var hit = false;
        for (var i = 0; i < sx.length; i++) {
            if (sx[i] === nx && sy[i] === ny) { hit = true; break; }
        }
        if (hit) break;

        sx.unshift(nx); sy.unshift(ny);
        if (nx === fx && ny === fy) {
            fx = rand(gw); fy = rand(gh);
        } else {
            sx.pop(); sy.pop();
        }

        cls(0);
        rect(fx * sz, fy * sz, sz - 1, sz - 1, 0xF800);
        for (var j = 0; j < sx.length; j++) {
            rect(sx[j] * sz, sy[j] * sz, sz - 1, sz - 1, j === 0 ? 0xFFE0 : 0x07E0);
        }
        flip();
        sleep(110);
    }
    cls(0); flip();
})();
