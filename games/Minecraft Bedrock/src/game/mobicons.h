#pragma once
#include <atomic>
#include <string>
#include <vector>

namespace mobicons {

std::wstring GamePacks();
int Make(const std::wstring& out, const std::wstring& packs, const std::vector<std::string>& ids, const std::string& stamp,
         const std::atomic<bool>& stop);

}
