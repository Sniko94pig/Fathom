#pragma once
#include "common/link.h"
#include "core/model.h"
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>

namespace ui {
class Menu;
}

namespace launcher::live {

class Game {
public:
    Game(core::Model& model, const wchar_t* exe);
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    void Pump(bool injected, ui::Menu& own, ui::Menu& shown);
    bool Linked() const { return linked; }
    bool Waiting() const;

private:
    struct Sent {
        long long seq = 0;
        uint64_t at = 0;
        bool on = false;
    };

    void Queue(core::Feature& f, const char* op, uint64_t now);
    void Mirror(uint64_t now);
    void Offline(int mode);
    void Drop();

    core::Model& m;
    std::wstring exe;
    flink::Client client;
    std::deque<std::string> outbox;
    std::unordered_map<std::string, Sent> pending;
    std::unordered_map<std::string, std::pair<uint64_t, uint64_t>> sliders;
    std::string state;
    long long seq = 0, ack = 0;
    uint64_t retry = 0, beat = 0, since = 0, seen = 0, mirrored = 0;
    bool linked = false, fresh = false;
    int mode = -1;
};

}
