#pragma once
#include <vector>

namespace gtkeys {

void Pause();
void Scan(const std::vector<int>* watch, std::vector<int>& fresh);

}
