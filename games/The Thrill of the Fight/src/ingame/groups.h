#pragma once
#include "ingame/cheats.h"
#include "ingame/log.h"
#include <string>
#include <vector>

namespace ttfight {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const tt::Ctx& c);
void Release(const tt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const tt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);

}

namespace ttdef {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const tt::Ctx& c);
void Release(const tt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const tt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);

}

namespace ttspam {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const tt::Ctx& c);
void Release(const tt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const tt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);

}

namespace ttworld {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const tt::Ctx& c);
void Release(const tt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const tt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
bool Settle();

}

namespace ttcore {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const tt::Ctx& c);
void Release(const tt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const tt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
void Glove(int hand, un::Vec3 target, int priority, bool noHit);

}
