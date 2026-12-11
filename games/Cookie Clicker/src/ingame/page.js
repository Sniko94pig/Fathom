function (V) {
    var w = window;
    var old = w.__fathomCookie;
    if (old && old.v === V) return;
    if (old && typeof old.stop === 'function') {
        try { old.stop(); } catch (e) {}
    }

    var S = { u: false, a: false, r: 10, p: 1, g: false, f: false, s: 1 };
    var W = { spend: null, ubuy: null, obuy: null, price: null, uprice: null, osell: null };
    var depth = 0;
    var sellDepth = 0;
    var lastMain = 0;
    var owed = 0;
    var lastAcd = 0;
    var clickTimer = 0;
    var nextClick = 0;
    var namesSent = false;
    var lastPower = 1;
    var lastFree = false;
    var stopped = false;
    var lastSync = Date.now();
    var seen = {};
    var seenIds = [];
    var watch = setInterval(function () {
        if (Date.now() - lastSync > 15000) stop();
    }, 1000);

    function game() {
        return (typeof Game === 'object' && Game && Game.ready && Game.ObjectsById && Game.ObjectsById.length) ? Game : null;
    }

    function ascending() {
        return !!(Game.OnAscend || Game.AscendTimer > 0);
    }

    function num(v, lo, hi, def) {
        v = Number(v);
        if (!isFinite(v)) return def;
        return Math.min(hi, Math.max(lo, v));
    }

    function text(e) {
        return String((e && e.message) || e);
    }

    function spawnGolden() {
        new Game.shimmer('golden', { noWrath: true });
    }

    function speedUp() {
        var frame = 1000 / Game.fps;
        if (S.s <= 1) {
            lastMain = 0;
            owed = 0;
            return;
        }
        if (!Game.catchupLogic) {
            var now = Date.now();
            var dt = lastMain ? now - lastMain : frame;
            lastMain = now;
            dt = Math.min(1000, Math.max(frame, dt));
            var room = Math.max(0, 3500 - Math.max(0, Game.accumulatedDelay));
            var add = Math.min((S.s - 1) * dt, room);
            if (add > 0) Game.accumulatedDelay += add;
            owed = add > 0 ? add / frame : 0;
        } else if (owed >= 1) {
            owed -= 1;
            if (lastAcd > 0 && Game.autoclickerDetected === lastAcd - 1) Game.autoclickerDetected = lastAcd;
        }
    }

    function onLogic() {
        try {
            if (stopped || !game()) return;
            speedUp();
            lastAcd = Game.autoclickerDetected;
            if (S.g && !ascending() && Game.shimmerTypes && Game.shimmerTypes.golden && Game.shimmerTypes.golden.n <= 0) spawnGolden();
        } catch (e) {}
    }

    function onPower(v) {
        try {
            if (!stopped && S.p > 1 && typeof v === 'number' && isFinite(v)) return v * S.p;
        } catch (e) {}
        return v;
    }

    function hasHook(name, fn) {
        var list = Game.modHooks && Game.modHooks[name];
        return !!(list && list.indexOf(fn) !== -1);
    }

    function setHook(name, fn, on) {
        if (on && !hasHook(name, fn)) Game.registerHook(name, fn);
        if (!on && hasHook(name, fn)) Game.removeHook(name, fn);
    }

    function guard(fn) {
        return function () {
            depth++;
            try {
                return fn.apply(this, arguments);
            } finally {
                depth--;
            }
        };
    }

    function sellGuard(fn) {
        return function () {
            sellDepth++;
            try {
                return fn.apply(this, arguments);
            } finally {
                sellDepth--;
            }
        };
    }

    function wrapUnlimited(on) {
        if (on && !W.spend) {
            var spend = Game.Spend;
            var mine = function (howmuch) {
                if (S.u && !stopped && depth > 0) return;
                return spend.apply(this, arguments);
            };
            W.spend = { orig: spend, mine: mine };
            Game.Spend = mine;
            var ub = Game.Upgrade.prototype.buy;
            var umine = guard(ub);
            W.ubuy = { orig: ub, mine: umine };
            Game.Upgrade.prototype.buy = umine;
            W.obuy = [];
            for (var i = 0; i < Game.ObjectsById.length; i++) {
                var o = Game.ObjectsById[i];
                if (typeof o.buy !== 'function') continue;
                var m = guard(o.buy);
                W.obuy.push({ o: o, orig: o.buy, mine: m });
                o.buy = m;
            }
        } else if (!on && W.spend) {
            if (Game.Spend === W.spend.mine) Game.Spend = W.spend.orig;
            if (Game.Upgrade.prototype.buy === W.ubuy.mine) Game.Upgrade.prototype.buy = W.ubuy.orig;
            for (var j = 0; j < W.obuy.length; j++) {
                var x = W.obuy[j];
                if (x.o.buy === x.mine) x.o.buy = x.orig;
            }
            W.spend = null;
            W.ubuy = null;
            W.obuy = null;
        }
    }

    function refreshPrices() {
        for (var i = 0; i < Game.ObjectsById.length; i++) {
            var o = Game.ObjectsById[i];
            try { o.price = o.getPrice(); } catch (e) {}
        }
        Game.storeToRefresh = 1;
        Game.upgradesToRebuild = 1;
    }

    function wrapFree(on) {
        if (on && !W.price) {
            var mbp = Game.modifyBuildingPrice;
            var mine = function (building, price) {
                if (S.f && !stopped && sellDepth === 0 && price < 1e300) return 0;
                return mbp.apply(this, arguments);
            };
            W.price = { orig: mbp, mine: mine };
            Game.modifyBuildingPrice = mine;
            W.osell = [];
            for (var i = 0; i < Game.ObjectsById.length; i++) {
                var o = Game.ObjectsById[i];
                var names = ['sell', 'getReverseSumPrice'];
                for (var k = 0; k < names.length; k++) {
                    var fn = o[names[k]];
                    if (typeof fn !== 'function') continue;
                    var m = sellGuard(fn);
                    W.osell.push({ o: o, key: names[k], orig: fn, mine: m });
                    o[names[k]] = m;
                }
            }
            var ugp = Game.Upgrade.prototype.getPrice;
            var umine = function () {
                if (S.f && !stopped && this.pool !== 'prestige') return 0;
                return ugp.apply(this, arguments);
            };
            W.uprice = { orig: ugp, mine: umine };
            Game.Upgrade.prototype.getPrice = umine;
        } else if (!on && W.price) {
            if (Game.modifyBuildingPrice === W.price.mine) Game.modifyBuildingPrice = W.price.orig;
            if (Game.Upgrade.prototype.getPrice === W.uprice.mine) Game.Upgrade.prototype.getPrice = W.uprice.orig;
            for (var j = 0; j < W.osell.length; j++) {
                var x = W.osell[j];
                if (x.o[x.key] === x.mine) x.o[x.key] = x.orig;
            }
            W.price = null;
            W.uprice = null;
            W.osell = null;
        }
        if (on !== lastFree) {
            lastFree = on;
            refreshPrices();
        }
    }

    function rate() {
        return num(S.r, 1, 100, 10);
    }

    function autoLoop() {
        clickTimer = 0;
        if (!S.a || stopped) return;
        var wait = 100;
        try {
            var G = game();
            if (G) {
                var now = Date.now();
                var period = 1000 / rate();
                if (!nextClick || nextClick > now + period) nextClick = now;
                if (now >= nextClick) {
                    var gap = now - (Number(G.lastClick) || 0);
                    var least = rate() <= 15 ? 67 : 20;
                    if (gap >= least) {
                        var held = G.Click;
                        G.ClickCookie();
                        G.Click = held;
                        nextClick = Math.max(nextClick + period, now + period * 0.95);
                        wait = nextClick - now;
                    } else {
                        wait = least - gap;
                    }
                } else {
                    wait = nextClick - now;
                }
            }
        } catch (e) {
            wait = 250;
        }
        clickTimer = setTimeout(autoLoop, Math.max(1, Math.min(1000, wait)));
    }

    function setAuto(on) {
        if (on && !clickTimer) {
            nextClick = 0;
            clickTimer = setTimeout(autoLoop, 0);
        } else if (!on && clickTimer) {
            clearTimeout(clickTimer);
            clickTimer = 0;
        }
    }

    function apply(fail) {
        var steps = [
            ['unlimited_cookies', function () { wrapUnlimited(S.u); }],
            ['free_shopping', function () { wrapFree(S.f); }],
            ['game_speed', function () { setHook('logic', onLogic, S.s > 1 || S.g); }],
            ['click_power', function () {
                setHook('cookiesPerClick', onPower, S.p > 1);
                if (S.p !== lastPower) {
                    lastPower = S.p;
                    Game.recalculateGains = 1;
                }
            }],
            ['auto_click', function () { setAuto(S.a); }]
        ];
        for (var i = 0; i < steps.length; i++) {
            try {
                steps[i][1]();
            } catch (e) {
                if (fail) fail.push([steps[i][0], text(e)]);
            }
        }
    }

    function addCookies(n) {
        n = Number(n);
        if (!(n > 0) || !isFinite(n)) return 'Type how many cookies to add';
        if (!(Game.cookies + n < 1e300)) return 'That is too many cookies for the game';
        Game.cookies += n;
        return '';
    }

    function addBuilding(key, n) {
        var o = Game.Objects[key];
        if (!o) return 'No building called ' + key;
        n = Math.floor(num(n, 0, 10000, 0));
        if (n < 1) return 'Type how many to add';
        var grow = Number(Game.priceIncrease) || 1.15;
        var added = 0;
        for (var i = 0; i < n; i++) {
            if (!(o.basePrice * Math.pow(grow, Math.max(0, o.amount + 1 - (o.free || 0))) < 1e300)) break;
            added++;
            o.amount++;
            o.bought++;
            o.price = o.getPrice();
            if (o.buyFunction) o.buyFunction();
            o.highest = Math.max(o.highest, o.amount);
            Game.BuildingsOwned++;
        }
        if (!added) return 'No more can be added: the price would get too big for the game';
        Game.recalculateGains = 1;
        if (o.id !== 0 && typeof l === 'function') {
            var row = l('row' + o.id);
            if (row && row.classList) row.classList.add('enabled');
        }
        if (typeof o.refresh === 'function') o.refresh();
        Game.storeToRefresh = 1;
        if (typeof PlaySound === 'function') PlaySound('snd/buy' + (1 + Math.floor(Math.random() * 4)) + '.mp3', 0.75);
        if (added < n) return 'Only ' + commas(added) + ' added: more would make the price too big for the game';
        return '';
    }

    function commas(n) {
        return String(n).replace(/\B(?=(\d{3})+(?!\d))/g, ',');
    }

    function buyAll(n) {
        n = Math.floor(num(n, 0, 1000, 0));
        if (n < 1) return 'Type how many times to buy';
        var list = [];
        for (var i = 0; i < Game.ObjectsById.length; i++) {
            var o = Game.ObjectsById[i];
            if (o && !o.locked && typeof o.buy === 'function') list.push(o);
        }
        if (!list.length) return 'No building is unlocked yet';
        var grow = Number(Game.priceIncrease) || 1.15;
        var keep = !!(S.u && W.spend && !stopped);
        var bank = Number(Game.cookies) || 0;
        var plan = [];
        for (var k = 0; k < list.length; k++) plan.push(0);
        for (var r = 0; r < n; r++) {
            var any = false;
            for (var j = 0; j < list.length; j++) {
                var b = list[j];
                var raw = b.basePrice * Math.pow(grow, Math.max(0, b.amount + plan[j] - (b.free || 0)));
                if (!(raw < 1e300)) continue;
                var cost = Math.ceil(Game.modifyBuildingPrice(b, raw));
                if (!(cost <= bank)) continue;
                if (!keep) bank -= cost;
                plan[j]++;
                any = true;
            }
            if (!any) break;
        }
        var mode = Game.buyMode;
        var sound = w.PlaySound;
        var quiet = function () {};
        var total = 0;
        var full = true;
        Game.buyMode = 1;
        if (typeof sound === 'function') w.PlaySound = quiet;
        try {
            for (var q = 0; q < list.length; q++) {
                if (!plan[q]) {
                    full = false;
                    continue;
                }
                var before = list[q].amount;
                list[q].buy(plan[q]);
                var got = list[q].amount - before;
                if (got > 0) total += got;
                if (got < n) full = false;
            }
        } finally {
            Game.buyMode = mode;
            if (w.PlaySound === quiet) w.PlaySound = sound;
        }
        if (!total) return 'Your cookies are not enough for any building';
        Game.storeToRefresh = 1;
        if (typeof w.PlaySound === 'function') w.PlaySound('snd/buy' + (1 + Math.floor(Math.random() * 4)) + '.mp3', 0.75);
        if (full) return 'Bought ' + commas(n) + ' of each unlocked building (' + commas(total) + ' in all)';
        return 'Bought ' + commas(total) + ' buildings, then your cookies ran out';
    }

    function icon(o) {
        var ic = [0, o.icon];
        if (typeof o.iconFunc === 'function') {
            try {
                var got = o.iconFunc();
                if (got && got.length >= 2) ic = got;
            } catch (e) {}
        }
        return [Number(ic[0]), Number(ic[1])];
    }

    function owned() {
        var out = [];
        for (var i = 0; i < Game.ObjectsById.length; i++) {
            var o = Game.ObjectsById[i];
            var ic = icon(o);
            out.push([Number(o.amount) || 0, o.locked ? 1 : 0, ic[0], ic[1], Number(o.icon)]);
        }
        return out;
    }

    function buyOne(key, n) {
        var o = Game.Objects[key];
        if (!o || typeof o.buy !== 'function') return 'No building called ' + key;
        n = Math.floor(num(n, 0, 1000, 0));
        if (n < 1) return 'Pick how many to buy';
        var name = o.dname || key;
        var grow = Number(Game.priceIncrease) || 1.15;
        var room = 0;
        while (room < n && o.basePrice * Math.pow(grow, Math.max(0, o.amount + room + 1 - (o.free || 0))) < 1e300) room++;
        if (!room) return 'No more ' + name + ' can be bought: the price would get too big for the game';
        var mode = Game.buyMode;
        var before = o.amount;
        Game.buyMode = 1;
        try {
            o.buy(room);
        } finally {
            Game.buyMode = mode;
        }
        var got = o.amount - before;
        if (got > 0) Game.storeToRefresh = 1;
        if (!got) return 'Not enough cookies for ' + name;
        if (got < n) return 'Bought ' + commas(got) + ' x ' + name + (got === room ? ': more would make the price too big for the game' : ', then your cookies ran out');
        return 'Bought ' + commas(got) + ' x ' + name;
    }

    function run(act) {
        if (!game()) return 'Wait until the game has loaded';
        if (ascending()) return 'Not while ascending';
        var kind = act[1];
        if (kind === 'cookies') return addCookies(act[2]);
        if (kind === 'golden') {
            spawnGolden();
            return '';
        }
        if (kind === 'building') return addBuilding(String(act[2]), act[3]);
        if (kind === 'buyall') return buyAll(act[2]);
        if (kind === 'buyone') return buyOne(String(act[2]), act[3]);
        return 'Unknown action';
    }

    function names() {
        var out = [];
        for (var i = 0; i < Game.ObjectsById.length; i++) {
            var o = Game.ObjectsById[i];
            var list = [o.name, o.dname, o.single, o.plural, o.bsingle, o.bplural, o.displayName];
            var row = [];
            for (var j = 0; j < list.length; j++) row.push(typeof list[j] === 'string' ? list[j] : '');
            out.push(row);
        }
        return out;
    }

    function stop() {
        stopped = true;
        clearInterval(watch);
        S.u = false;
        S.a = false;
        S.g = false;
        S.f = false;
        S.s = 1;
        S.p = 1;
        setAuto(false);
        if (typeof Game === 'object' && Game) {
            try { wrapUnlimited(false); } catch (e) {}
            try { wrapFree(false); } catch (e) {}
            try { if (Game.modHooks) { setHook('logic', onLogic, false); setHook('cookiesPerClick', onPower, false); } } catch (e) {}
            try { if (lastPower !== 1) { lastPower = 1; Game.recalculateGains = 1; } } catch (e) {}
        }
        if (w.__fathomCookie && w.__fathomCookie.v === V) delete w.__fathomCookie;
    }

    function remember(id, msg) {
        seen[id] = msg;
        seenIds.push(id);
        if (seenIds.length > 64) delete seen[seenIds.shift()];
    }

    function sync(p) {
        p = p || {};
        lastSync = Date.now();
        var out = { v: V, ready: 0, asc: 0, done: [] };
        if (p.stop) {
            stop();
            out.stopped = 1;
            return JSON.stringify(out);
        }
        if (stopped) {
            out.stopped = 1;
            return JSON.stringify(out);
        }
        S.u = !!p.u;
        S.a = !!p.a;
        S.g = !!p.g;
        S.f = !!p.f;
        S.r = num(p.r, 1, 100, 10);
        S.p = num(p.p, 1, 100, 1);
        S.s = num(p.s, 1, 10, 1);
        var G = game();
        if (G) {
            out.ready = 1;
            out.asc = ascending() ? 1 : 0;
            var fail = [];
            apply(fail);
            if (fail.length) out.fail = fail;
        }
        var acts = p.act || [];
        for (var i = 0; i < acts.length; i++) {
            var id = acts[i][0];
            var msg = '';
            if (Object.prototype.hasOwnProperty.call(seen, id)) {
                msg = seen[id];
            } else {
                try {
                    msg = run(acts[i]);
                } catch (e) {
                    msg = 'The game refused: ' + text(e);
                }
                remember(id, msg);
            }
            out.done.push([id, msg]);
        }
        if (G && (p.names || !namesSent)) {
            out.names = names();
            namesSent = true;
        }
        if (G) out.own = owned();
        return JSON.stringify(out);
    }

    w.__fathomCookie = { v: V, sync: sync, stop: stop };
}
