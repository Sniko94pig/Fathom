#pragma once
#include <functional>
#include <string>
#include <vector>

namespace gtpicker {

void Start(const std::wstring& targetFolder, std::function<void(std::vector<std::wstring> copied, std::string note)> done);
bool Busy();

}
