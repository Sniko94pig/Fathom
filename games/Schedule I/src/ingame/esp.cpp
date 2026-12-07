#include "ingame/cheats.h"
#include "ingame/espview.h"

namespace schedule1 {

namespace {

bool Resolve(std::string& err) {
    err = "not ready";
    return false;
}

}

const Group& EspGroup() {
    static Group g{"Esp", &Resolve, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    return g;
}

}

namespace espview {

void Draw(float) {}

void Clear() {}

}
