#include "map/pins.h"
#include <cctype>

namespace cpmap {

std::string DistrictName(const std::string& key) {
    std::string out;
    for (size_t i = 0; i < key.size(); ++i) {
        char c = key[i];
        if (c == '_') {
            out.push_back(' ');
            continue;
        }
        if (i > 0 && std::isupper((unsigned char)c) && std::islower((unsigned char)key[i - 1])) out.push_back(' ');
        out.push_back(c);
    }
    return out;
}

bool LoadPins(Archives&, std::vector<Place>&, std::string& note, const std::atomic<bool>*) {
    note = "no map pins yet";
    return false;
}

}
