#pragma once
#include "core/model.h"
#include <vector>

namespace launcher {

struct SoonMenu {
    const char* id;
    void (*build)(core::Model&);
};

const std::vector<SoonMenu>& SoonMenus();

}
