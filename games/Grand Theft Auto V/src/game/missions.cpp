#include "game/internal.h"
#include "ingame/log.h"
#include "ui/icons.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace gtav {

namespace {

enum Group { Story, Strangers, Heists, Activities };

struct Sprite {
    int id;
    const char* name;
    const char* icon;
    int group;
};

const Sprite kSprites[] = {
    {78, "Michael mission", "m_michael", Story},
    {112, "Michael mission", "m_michael", Story},
    {88, "Franklin mission", "m_franklin", Story},
    {210, "Franklin mission", "m_franklin", Story},
    {211, "Franklin mission", "m_franklin", Story},
    {212, "Franklin mission", "m_franklin", Story},
    {213, "Franklin mission", "m_franklin", Story},
    {214, "Franklin mission", "m_franklin", Story},
    {79, "Trevor mission", "m_trevor", Story},
    {123, "Trevor mission", "m_trevor", Story},
    {208, "Trevor mission", "m_trevor", Story},
    {209, "Trevor mission", "m_trevor", Story},
    {124, "Michael and Trevor mission", "m_michael", Story},
    {77, "Lester mission", "m_lester", Story},
    {86, "Lamar mission", "m_lamar", Story},
    {108, "Devin Weston mission", "m_other", Story},
    {207, "Devin Weston mission", "m_other", Story},
    {120, "Solomon Richards mission", "m_other", Story},
    {106, "FIB mission", "m_other", Story},
    {89, "Cheng mission", "m_other", Story},
    {76, "Simeon mission", "m_other", Story},
    {293, "Simeon mission", "m_other", Story},
    {352, "Martin Madrazo mission", "m_other", Story},
    {62, "Assassination", "m_assassin", Story},
    {66, "Strangers and Freaks", "m_stranger", Strangers},
    {114, "Strangers and Freaks", "m_stranger", Strangers},
    {115, "Strangers and Freaks", "m_stranger", Strangers},
    {381, "Barry", "m_stranger", Strangers},
    {382, "Dom", "m_stranger", Strangers},
    {383, "Mary-Ann", "m_stranger", Strangers},
    {384, "Cletus", "m_stranger", Strangers},
    {385, "Josh", "m_stranger", Strangers},
    {386, "The Minute Men", "m_stranger", Strangers},
    {387, "Omega", "m_stranger", Strangers},
    {388, "Tonya", "m_stranger", Strangers},
    {389, "Beverly", "m_stranger", Strangers},
    {400, "Abigail", "m_stranger", Strangers},
    {59, "Heist", "m_heist", Heists},
    {80, "Jewel store job", "m_heist", Heists},
    {104, "Merryweather heist", "m_heist", Heists},
    {105, "Bureau raid", "m_heist", Heists},
    {107, "The Big Score", "m_heist", Heists},
    {118, "Paleto Score", "m_heist", Heists},
    {96, "Heist", "m_heist", Heists},
    {113, "Heist", "m_heist", Heists},
    {363, "Heist setup", "m_heist", Heists},
    {84, "Rampage", "m_other", Activities},
    {141, "Hunting", "m_other", Activities},
    {38, "Race", "m_other", Activities},
    {309, "Race", "m_other", Activities},
    {315, "Race", "m_other", Activities},
    {316, "Sea race", "m_other", Activities},
    {376, "Bike race", "m_other", Activities},
    {127, "Off-road race", "m_other", Activities},
    {126, "Triathlon", "m_other", Activities},
    {68, "Towing", "m_other", Activities},
    {317, "Towing", "m_other", Activities},
    {198, "Taxi", "m_other", Activities},
    {267, "Property", "m_dollar", Activities},
    {269, "Altruist cult", "m_other", Activities},
};

struct MapSprite {
    int id;
    const char* name;
    const char* icon;
};

const MapSprite kMapSprites[] = {
    {36, "Cable car", PIC_FASTTRAVEL}, {90, "Flight school", PIC_PLANE},   {93, "Bar", PIC_SHOP},
    {94, "Parachute jump", PIC_FLAG},  {377, "Parachute jump", PIC_FLAG},  {100, "Car wash", PIC_CAR},
    {102, "Comedy club", PIC_SHOP},    {103, "Darts", PIC_FLAG},           {109, "Golf", PIC_FLAG},
    {122, "Tennis", PIC_FLAG},         {135, "Cinema", PIC_SHOP},          {136, "Live music", PIC_SHOP},
    {147, "Arms dealing", PIC_CRATE},  {251, "Arms dealing plane", PIC_PLANE}, {197, "Yoga", PIC_PERSON},
    {266, "Fairground", PIC_FLAG},     {308, "Submarine", PIC_SUB},        {357, "Garage", PIC_GARAGE},
};

const char* const kGroupNames[4] = {"Story", "Strangers and Freaks", "Heists", "Activities"};

double nextScan = 0;
int lastTotal = -1;
std::vector<core::Marker> marks;
std::unordered_map<std::string, std::string> zones;

std::string Zone(const V3& at) {
    const char* code = n::GET_NAME_OF_ZONE(at.x, at.y, at.z);
    if (!code || !*code) return {};
    auto it = zones.find(code);
    if (it != zones.end()) return it->second;
    std::string name;
    if (n::DOES_TEXT_LABEL_EXIST(code)) {
        const char* t = n::GET_FILENAME_FOR_AUDIO_CONVERSATION(code);
        if (t && *t && std::string(t) != "NULL") name = t;
    }
    if (zones.size() > 256) zones.clear();
    return zones[code] = name;
}

void Scan() {
    if (st.time < nextScan) return;
    nextScan = st.time + 1.0;
    std::vector<core::ProgressEntry> lists[4];
    std::vector<core::Marker> found;
    if (st.ped) {
        for (const Sprite& s : kSprites) {
            int b = n::GET_FIRST_BLIP_INFO_ID(s.id);
            for (int guard = 0; guard < 64 && b && n::DOES_BLIP_EXIST(b); ++guard, b = n::GET_NEXT_BLIP_INFO_ID(s.id)) {
                V3 at = n::GET_BLIP_INFO_ID_COORD(b);
                if (at.x == 0.0f && at.y == 0.0f) continue;
                core::ProgressEntry e;
                e.id = std::to_string(b);
                e.name = s.name;
                e.detail = Zone(at);
                e.icon = s.icon;
                e.hasPos = true;
                e.x = at.x;
                e.y = -at.y;
                e.z = at.z;
                e.order = (int)std::hypot(at.x - st.pos.x, at.y - st.pos.y);
                lists[s.group].push_back(e);
                core::Marker mk;
                mk.type = core::MarkerType::Place;
                mk.name = e.detail.empty() ? std::string(s.name) : std::string(s.name) + ", " + e.detail;
                mk.x = at.x;
                mk.y = -at.y;
                mk.z = at.z;
                mk.icon = PIC_MISSION;
                found.push_back(mk);
            }
        }
        for (const MapSprite& s : kMapSprites) {
            int b = n::GET_FIRST_BLIP_INFO_ID(s.id);
            for (int guard = 0; guard < 64 && b && n::DOES_BLIP_EXIST(b); ++guard, b = n::GET_NEXT_BLIP_INFO_ID(s.id)) {
                V3 at = n::GET_BLIP_INFO_ID_COORD(b);
                if (at.x == 0.0f && at.y == 0.0f) continue;
                std::string zone = Zone(at);
                core::Marker mk;
                mk.type = core::MarkerType::Place;
                mk.name = zone.empty() ? std::string(s.name) : std::string(s.name) + ", " + zone;
                mk.x = at.x;
                mk.y = -at.y;
                mk.z = at.z;
                mk.icon = s.icon;
                found.push_back(mk);
            }
        }
    }
    int total = 0;
    std::vector<core::ProgressStat> stats;
    for (int g = 0; g < 4; ++g) total += (int)lists[g].size();
    for (int g = 0; g < 4; ++g) stats.push_back({kGroupNames[g], (int)lists[g].size(), total});
    if (total != lastTotal) {
        LOG("missions on the map: %d story, %d strangers, %d heists, %d activities", (int)lists[0].size(), (int)lists[1].size(),
            (int)lists[2].size(), (int)lists[3].size());
        lastTotal = total;
    }
    marks = found;
    WithModel([&](core::Model& m) {
        for (int g = 0; g < 4; ++g) m.progress[g] = std::move(lists[g]);
        m.progressStats = std::move(stats);
        m.progressLoaded = true;
    });
}

}

void MissionsInit() {
    WithModel([](core::Model& m) {
        m.progressAction = [](int, const core::ProgressEntry& e) {
            float x = e.x, y = -e.y, z = e.z;
            std::string name = e.name;
            Post([x, y, z, name] {
                LOG("mission teleport: %s at %.0f, %.0f, %.0f", name.c_str(), x, y, z);
                TeleportTo(x, y, z);
            });
        };
    });
}

void MissionsTick() { Scan(); }

void MissionsOff() {
    marks.clear();
    nextScan = 0;
}

std::vector<core::Marker> MissionMarkers() { return marks; }

}
