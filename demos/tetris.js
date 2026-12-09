(function () {
    var cols = 10, rows = 18;
    var cell = (SCR_H / rows) | 0;
    if (cell * cols > SCR_W) cell = (SCR_W / cols) | 0;
    var ox = ((SCR_W - cols * cell) / 2) | 0;
    var oy = ((SCR_H - rows * cell) / 2) | 0;

    var shapes = [
        [[1,1,1,1]],
        [[1,1],[1,1]],
        [[0,1,0],[1,1,1]],
        [[1,0,0],[1,1,1]],
        [[0,0,1],[1,1,1]],
        [[0,1,1],[1,1,0]],
        [[1,1,0],[0,1,1]]
    ];
    var colors = [0x07FF, 0xFFE0, 0xF81F, 0xFD20, 0x001F, 0x07E0, 0xF800];

    var board = [];
    for (var r = 0; r < rows; r++) {
        board[r] = [];
        for (var c = 0; c < cols; c++) board[r][c] = 0;
    }

    var cur, col, px, py;
    function spawn() {
        var id = rand(shapes.length);
        cur = shapes[id];
        col = colors[id];
        px = ((cols - cur[0].length) / 2) | 0;
        py = 0;
    }

    function collides(sh, nx, ny) {
        for (var y = 0; y < sh.length; y++) {
            for (var x = 0; x < sh[y].length; x++) {
                if (!sh[y][x]) continue;
                var bx = nx + x, by = ny + y;
                if (bx < 0 || bx >= cols || by >= rows) return true;
                if (by >= 0 && board[by][bx]) return true;
            }
        }
        return false;
    }

    function rotate(sh) {
        var h = sh.length, w = sh[0].length, res = [];
        for (var x = 0; x < w; x++) {
            res[x] = [];
            for (var y = 0; y < h; y++) res[x][y] = sh[h - 1 - y][x];
        }
        return res;
    }

    function merge() {
        for (var y = 0; y < cur.length; y++) {
            for (var x = 0; x < cur[y].length; x++) {
                if (cur[y][x] && py + y >= 0) board[py + y][px + x] = col;
            }
        }
        for (var r = rows - 1; r >= 0; r--) {
            var full = true;
            for (var c = 0; c < cols; c++) if (!board[r][c]) { full = false; break; }
            if (full) {
                board.splice(r, 1);
                var empty = [];
                for (var c2 = 0; c2 < cols; c2++) empty[c2] = 0;
                board.unshift(empty);
                r++;
            }
        }
    }

    spawn();
    var tick = 0;
    while (true) {
        var k = key();
        if (k === KEY_BACK) break;
        if (k === KEY_LEFT  && !collides(cur, px - 1, py)) px--;
        if (k === KEY_RIGHT && !collides(cur, px + 1, py)) px++;
        if (k === KEY_DOWN  && !collides(cur, px, py + 1)) py++;
        if (k === KEY_UP || k === KEY_OK) {
            var rot = rotate(cur);
            if (!collides(rot, px, py)) cur = rot;
        }

        if (++tick >= 8) {
            tick = 0;
            if (!collides(cur, px, py + 1)) {
                py++;
            } else {
                merge();
                spawn();
                if (collides(cur, px, py)) break;
            }
        }

        cls(0);
        rect(ox - 1, oy - 1, cols * cell + 2, rows * cell + 2, 0x4208);
        rect(ox, oy, cols * cell, rows * cell, 0x0000);
        for (var r = 0; r < rows; r++) {
            for (var c = 0; c < cols; c++) {
                if (board[r][c]) rect(ox + c * cell, oy + r * cell, cell - 1, cell - 1, board[r][c]);
            }
        }
        for (var y = 0; y < cur.length; y++) {
            for (var x = 0; x < cur[y].length; x++) {
                if (cur[y][x]) rect(ox + (px + x) * cell, oy + (py + y) * cell, cell - 1, cell - 1, col);
            }
        }
        flip();
        sleep(40);
    }
    cls(0); flip();
})();
