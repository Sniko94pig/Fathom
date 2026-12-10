#pragma once
#include "ingame/cheats.h"
#include "ingame/log.h"
#include "imgui.h"
#include <string>
#include <vector>

namespace gtmove {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);

}

namespace gttag {

struct Beam {
    bool show = false;
    bool locked = false;
    un::Vec3 from, to;
};

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
Beam GunBeam();

}

namespace gtesp {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
void DrawHud(int w, int h);
bool GamemodeColors();

}

namespace gtvis {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);

}

namespace gtplay {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
void PlayerPage(ImVec2 a, ImVec2 b);
void SoundPage(ImVec2 a, ImVec2 b);
bool Busy();

}

namespace gtroom {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
void RoomPage(ImVec2 a, ImVec2 b);
void SetCode(const std::string& code);
std::string Code();
bool Leaving(const gt::Ctx& c, bool panic);
void LeaveFailed();

}

namespace gtname {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
void NamePage(ImVec2 a, ImVec2 b);

}

namespace gtcos {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);
void CosmeticPage(ImVec2 a, ImVec2 b);
std::vector<std::string> Outfit();
void SetOutfit(const std::vector<std::string>& ids);

}

namespace gthz {

bool Resolve();
bool Supported(const std::string& id);
void Tick(const gt::Ctx& c);
void Release(const gt::Ctx& c);
void Action(const std::string& id, const std::vector<std::string>& in, const gt::Ctx& c);
std::string Result(const std::string& id, const std::vector<std::string>& in);

}
