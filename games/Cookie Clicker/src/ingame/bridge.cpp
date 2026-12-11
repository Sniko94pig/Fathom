#include "ingame/bridge.h"
#include "ingame/v8.h"
#include <nlohmann/json.hpp>

namespace bridge {

namespace {

const char* kHelper = R"JS((function () {
    var g = globalThis;
    if (g.__fathomCookie && g.__fathomCookie.v === 1) return 'ok';
    var list = null;
    try {
        var e = process.mainModule && process.mainModule.require('electron');
        if (e && e.webContents && typeof e.webContents.getAllWebContents === 'function')
            list = function () { return e.webContents.getAllWebContents(); };
    } catch (x) {}
    if (!list) {
        try {
            var b = process._linkedBinding('electron_browser_web_contents');
            if (b && typeof b.getAllWebContents === 'function') list = function () { return b.getAllWebContents(); };
        } catch (x) {}
    }
    if (!list) return 'noelectron';
    var h = {
        v: 1, busy: false, since: 0, n: 0, inbox: [],
        find: function () {
            var a = list() || [];
            for (var i = 0; i < a.length; i++) {
                var w = a[i];
                try {
                    if (w && !w.isDestroyed() && typeof w.executeJavaScript === 'function' && /\/src\/index\.html/i.test(w.getURL())) return w;
                } catch (x) {}
            }
            return null;
        },
        send: function (code) {
            var now = Date.now();
            if (h.busy && now - h.since < 10000) return 'busy';
            var w = h.find();
            if (!w) return 'nopage';
            var id = ++h.n;
            h.busy = true;
            h.since = now;
            var p;
            try {
                p = w.executeJavaScript(code, false);
            } catch (x) {
                h.busy = false;
                return 'error ' + String(x && x.message || x);
            }
            Promise.resolve(p).then(function (r) {
                if (id === h.n) h.busy = false;
                h.inbox.push(typeof r === 'string' ? r : JSON.stringify({ err: 'unexpected reply' }));
            }, function (x) {
                if (id === h.n) h.busy = false;
                h.inbox.push(JSON.stringify({ err: String(x && x.message || x) }));
            });
            return 'sent';
        },
        take: function () {
            var a = h.inbox;
            h.inbox = [];
            return a;
        }
    };
    g.__fathomCookie = h;
    return 'ok';
})())JS";

std::string Quote(const std::string& s) {
    return nlohmann::json(s).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

}

bool Install(std::string& err, bool& broken) {
    broken = false;
    std::string out;
    jsv8::Result r = jsv8::Eval(kHelper, out);
    if (r == jsv8::Result::Crashed || r == jsv8::Result::NotLoaded) broken = true;
    if (r != jsv8::Result::Ok) {
        err = std::string(jsv8::Name(r)) + (out.empty() ? "" : ": " + out);
        return false;
    }
    if (out != "ok") {
        err = out.empty() ? "no answer" : out;
        return false;
    }
    return true;
}

Reply Push(const std::string& pageCode) {
    Reply reply;
    std::string code = "(function (h, c) { if (!h || h.v !== 1) return '{\"s\":\"nohelper\"}'; var s = c ? h.send(c) : 'idle'; "
                       "return JSON.stringify({ s: s, r: h.take() }); })(globalThis.__fathomCookie, " +
                       Quote(pageCode) + ")";
    std::string out;
    jsv8::Result r = jsv8::Eval(code, out);
    if (r == jsv8::Result::Crashed || r == jsv8::Result::NotLoaded) {
        reply.status = Status::Broken;
        reply.error = jsv8::Name(r);
        return reply;
    }
    if (r != jsv8::Result::Ok) {
        reply.status = Status::Failed;
        reply.error = std::string(jsv8::Name(r)) + (out.empty() ? "" : ": " + out);
        return reply;
    }
    nlohmann::json j = nlohmann::json::parse(out, nullptr, false);
    if (j.is_discarded() || !j.is_object() || !j.contains("s") || !j["s"].is_string()) {
        reply.status = Status::Failed;
        reply.error = "unreadable answer";
        return reply;
    }
    std::string s = j["s"].get<std::string>();
    if (s == "sent") reply.status = Status::Sent;
    else if (s == "idle") reply.status = Status::Idle;
    else if (s == "busy") reply.status = Status::Busy;
    else if (s == "nopage") reply.status = Status::NoPage;
    else if (s == "nohelper") reply.status = Status::NoHelper;
    else {
        reply.status = Status::Failed;
        reply.error = s;
    }
    if (j.contains("r") && j["r"].is_array())
        for (const auto& e : j["r"])
            if (e.is_string()) reply.replies.push_back(e.get<std::string>());
    return reply;
}

void Remove() {
    std::string out;
    jsv8::Eval("(function () { delete globalThis.__fathomCookie; return 'ok'; })()", out);
}

}
