#pragma once
#include "core/model.h"
#include <string>
#include <utility>
#include <vector>

namespace gorillatag {

void BuildFeatures(core::Model& m);

const std::vector<std::pair<std::string, std::string>>& MenuSections();
const std::vector<std::pair<std::string, std::string>>& MenuParents();

}
