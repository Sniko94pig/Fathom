#pragma once
#include "core/model.h"
#include <string>

namespace mcbe {

void BuildFeatures(core::Model& m);
bool OwnWorldOnly(const std::string& id);

}
