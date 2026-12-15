#include "launcher/soon.h"
#include "core/backrooms_features.h"
#include "core/bladeandsorcery_features.h"
#include "core/doom_features.h"
#include "core/sideeffects_features.h"
#include "core/terraria_features.h"
#include "core/waterpark_features.h"

namespace launcher {

const std::vector<SoonMenu>& SoonMenus() {
    static const std::vector<SoonMenu> list = {{"doom", doom::BuildFeatures},
                                               {"backrooms", backrooms::BuildFeatures},         {"sideeffects", sideeffects::BuildFeatures},
                                               {"waterpark", waterpark::BuildFeatures},         {"terraria", terraria::BuildFeatures},
                                               {"bladeandsorcery", bladeandsorcery::BuildFeatures}};
    return list;
}

}
