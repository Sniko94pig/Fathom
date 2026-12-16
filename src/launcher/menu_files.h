#pragma once
#include <string>

namespace launcher::menufiles {

enum class State { Ready, Missing, Getting, Failed };

struct Status {
    State state = State::Missing;
    float part = 0.0f;
};

void Prefetch(const std::wstring& file);
bool Ensure(const std::wstring& file, std::string& error);
Status Get(const std::wstring& file);
void Stop();

}
