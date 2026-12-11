#pragma once
#include <string>

namespace jsv8 {

enum class Result { Ok, Threw, NoIsolate, NoContext, Crashed, NotLoaded };

bool Load(std::string& missing);
bool Loaded();
Result Eval(const std::string& code, std::string& out);
const char* Name(Result r);

}
