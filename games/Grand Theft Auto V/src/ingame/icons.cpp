#include "ingame/icons.h"
#include "stb_image.h"
#include <windows.h>
#include <iterator>

namespace icons {

namespace {

const int kResource = 402;
const int kCell = 64;
const int kColumns = 10;

const char* const kNames[] = {
    "pistol", "heavy_pistol", "ap_pistol", "revolver", "stun_gun", "flare_gun", "marksman_pistol", "micro_smg", "smg", "assault_smg",
    "tommy_gun", "pump_shotgun", "sawnoff", "double_barrel", "assault_shotgun", "musket", "assault_rifle", "carbine", "bullpup",
    "machine_gun", "sniper", "heavy_sniper", "rpg", "grenade_launcher", "minigun", "homing_launcher", "firework_launcher", "railgun",
    "compact_launcher", "grenade", "sticky_bomb", "proximity_mine", "gas_canister", "molotov", "pipe_bomb", "ball", "snowball", "flare",
    "knife", "switchblade", "dagger", "bat", "nightstick", "pool_cue", "hammer", "crowbar", "golf_club", "bottle", "hatchet", "battle_axe",
    "machete", "knuckle", "wrench", "flashlight", "jerry_can", "fire_extinguisher", "parachute", "bullets", "sniper_round", "shells",
    "rocket", "launcher_round", "armor", "candy", "soda", "first_aid", "m_michael", "m_franklin", "m_trevor", "m_lester", "m_lamar",
    "m_heist", "m_stranger", "m_assassin", "m_other", "m_dollar",
};

}

ui::Atlas Load(void* module) {
    ui::Atlas a;
    HMODULE self = (HMODULE)module;
    HRSRC r = self ? FindResourceW(self, MAKEINTRESOURCEW(kResource), MAKEINTRESOURCEW(10)) : nullptr;
    HGLOBAL g = r ? LoadResource(self, r) : nullptr;
    const void* data = g ? LockResource(g) : nullptr;
    DWORD size = r ? SizeofResource(self, r) : 0;
    if (!data || !size) return a;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory((const unsigned char*)data, (int)size, &w, &h, &comp, 4);
    if (!px) return a;
    int count = (int)std::size(kNames);
    int rows = (count + kColumns - 1) / kColumns;
    if (w < kColumns * kCell || h < rows * kCell) {
        stbi_image_free(px);
        return a;
    }
    a.width = w;
    a.height = h;
    a.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    for (int i = 0; i < count; ++i) {
        float x = (float)((i % kColumns) * kCell), y = (float)((i / kColumns) * kCell);
        a.rects[kNames[i]] = {(x + 0.5f) / w, (y + 0.5f) / h, (x + kCell - 0.5f) / w, (y + kCell - 0.5f) / h};
    }
    return a;
}

}
