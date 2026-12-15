#pragma once
#include <string>
#include <vector>

namespace schemrules {

struct State {
    std::string key, value;
};

struct Need {
    std::vector<std::string> items;
    int count = 1;
    bool skip = false;
};

std::string Short(const std::string& id);
std::vector<State> Parse(const std::string& states);
std::string Get(const std::vector<State>& st, const char* key);
Need NeedFor(const std::string& id, const std::vector<State>& st);
bool SameBlock(const std::string& want, const std::string& have);
bool SameFacing(const std::vector<State>& want, const std::vector<State>& have);
bool Soft(const std::string& id);
bool Opens(const std::string& id);
bool Falls(const std::string& id);
bool Late(const std::string& id, const std::string& states);
std::string Turn(const std::string& states, int rot);

}
