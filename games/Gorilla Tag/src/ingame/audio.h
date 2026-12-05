#pragma once
#include <string>
#include <vector>

namespace gtaudio {

bool Decode(const std::wstring& path, int rate, std::vector<float>& mono, std::string& err);

}
