#include "game/internal.h"
#include "game/lists.h"
#include "ingame/log.h"
#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace gtav {

namespace {

std::vector<uint32_t> known;
std::unordered_map<uint32_t, bool> gunCache;
std::unordered_map<uint32_t, std::string> weaponNames;
std::vector<std::pair<std::string, std::string>> iconLinks;
double nextIconCheck = 0;

struct Picture {
    const char* weapon;
    const char* icon;
};

const Picture kPictures[] = {
    {"WEAPON_PISTOL", "pistol"}, {"WEAPON_COMBATPISTOL", "pistol"}, {"WEAPON_APPISTOL", "ap_pistol"}, {"WEAPON_PISTOL50", "heavy_pistol"},
    {"WEAPON_STUNGUN", "stun_gun"}, {"WEAPON_SNSPISTOL", "pistol"}, {"WEAPON_HEAVYPISTOL", "heavy_pistol"}, {"WEAPON_VINTAGEPISTOL", "pistol"},
    {"WEAPON_MARKSMANPISTOL", "marksman_pistol"}, {"WEAPON_REVOLVER", "revolver"}, {"WEAPON_DOUBLEACTION", "revolver"},
    {"WEAPON_NAVYREVOLVER", "revolver"}, {"WEAPON_FLAREGUN", "flare_gun"}, {"WEAPON_MACHINEPISTOL", "ap_pistol"},
    {"WEAPON_CERAMICPISTOL", "pistol"}, {"WEAPON_GADGETPISTOL", "pistol"}, {"WEAPON_PISTOL_MK2", "pistol"}, {"WEAPON_SNSPISTOL_MK2", "pistol"},
    {"WEAPON_REVOLVER_MK2", "revolver"}, {"WEAPON_RAYPISTOL", "stun_gun"}, {"WEAPON_PISTOLXM3", "pistol"},
    {"WEAPON_MICROSMG", "micro_smg"}, {"WEAPON_SMG", "smg"}, {"WEAPON_ASSAULTSMG", "assault_smg"}, {"WEAPON_COMBATPDW", "smg"},
    {"WEAPON_MINISMG", "micro_smg"}, {"WEAPON_GUSENBERG", "tommy_gun"}, {"WEAPON_SMG_MK2", "smg"}, {"WEAPON_RAYCARBINE", "railgun"},
    {"WEAPON_PUMPSHOTGUN", "pump_shotgun"}, {"WEAPON_SAWNOFFSHOTGUN", "sawnoff"}, {"WEAPON_ASSAULTSHOTGUN", "assault_shotgun"},
    {"WEAPON_BULLPUPSHOTGUN", "pump_shotgun"}, {"WEAPON_HEAVYSHOTGUN", "assault_shotgun"}, {"WEAPON_DBSHOTGUN", "double_barrel"},
    {"WEAPON_AUTOSHOTGUN", "assault_shotgun"}, {"WEAPON_MUSKET", "musket"}, {"WEAPON_COMBATSHOTGUN", "pump_shotgun"},
    {"WEAPON_PUMPSHOTGUN_MK2", "pump_shotgun"},
    {"WEAPON_ASSAULTRIFLE", "assault_rifle"}, {"WEAPON_CARBINERIFLE", "carbine"}, {"WEAPON_ADVANCEDRIFLE", "bullpup"},
    {"WEAPON_SPECIALCARBINE", "carbine"}, {"WEAPON_BULLPUPRIFLE", "bullpup"}, {"WEAPON_COMPACTRIFLE", "assault_rifle"},
    {"WEAPON_MILITARYRIFLE", "carbine"}, {"WEAPON_HEAVYRIFLE", "carbine"}, {"WEAPON_TACTICALRIFLE", "carbine"},
    {"WEAPON_ASSAULTRIFLE_MK2", "assault_rifle"}, {"WEAPON_CARBINERIFLE_MK2", "carbine"}, {"WEAPON_SPECIALCARBINE_MK2", "carbine"},
    {"WEAPON_BULLPUPRIFLE_MK2", "bullpup"},
    {"WEAPON_MG", "machine_gun"}, {"WEAPON_COMBATMG", "machine_gun"}, {"WEAPON_COMBATMG_MK2", "machine_gun"},
    {"WEAPON_SNIPERRIFLE", "sniper"}, {"WEAPON_HEAVYSNIPER", "heavy_sniper"}, {"WEAPON_MARKSMANRIFLE", "sniper"},
    {"WEAPON_PRECISIONRIFLE", "sniper"}, {"WEAPON_HEAVYSNIPER_MK2", "heavy_sniper"}, {"WEAPON_MARKSMANRIFLE_MK2", "sniper"},
    {"WEAPON_GRENADELAUNCHER", "grenade_launcher"}, {"WEAPON_GRENADELAUNCHER_SMOKE", "grenade_launcher"}, {"WEAPON_RPG", "rpg"},
    {"WEAPON_MINIGUN", "minigun"}, {"WEAPON_FIREWORK", "firework_launcher"}, {"WEAPON_RAILGUN", "railgun"},
    {"WEAPON_HOMINGLAUNCHER", "homing_launcher"}, {"WEAPON_COMPACTLAUNCHER", "compact_launcher"}, {"WEAPON_RAYMINIGUN", "minigun"},
    {"WEAPON_GRENADE", "grenade"}, {"WEAPON_STICKYBOMB", "sticky_bomb"}, {"WEAPON_SMOKEGRENADE", "gas_canister"},
    {"WEAPON_BZGAS", "gas_canister"}, {"WEAPON_MOLOTOV", "molotov"}, {"WEAPON_PROXMINE", "proximity_mine"}, {"WEAPON_SNOWBALL", "snowball"},
    {"WEAPON_PIPEBOMB", "pipe_bomb"}, {"WEAPON_BALL", "ball"}, {"WEAPON_FLARE", "flare"},
    {"WEAPON_KNIFE", "knife"}, {"WEAPON_NIGHTSTICK", "nightstick"}, {"WEAPON_HAMMER", "hammer"}, {"WEAPON_BAT", "bat"},
    {"WEAPON_CROWBAR", "crowbar"}, {"WEAPON_GOLFCLUB", "golf_club"}, {"WEAPON_BOTTLE", "bottle"}, {"WEAPON_DAGGER", "dagger"},
    {"WEAPON_HATCHET", "hatchet"}, {"WEAPON_KNUCKLE", "knuckle"}, {"WEAPON_MACHETE", "machete"}, {"WEAPON_FLASHLIGHT", "flashlight"},
    {"WEAPON_SWITCHBLADE", "switchblade"}, {"WEAPON_POOLCUE", "pool_cue"}, {"WEAPON_WRENCH", "wrench"}, {"WEAPON_BATTLEAXE", "battle_axe"},
    {"WEAPON_STONE_HATCHET", "hatchet"},
    {"WEAPON_PETROLCAN", "jerry_can"}, {"WEAPON_HAZARDCAN", "jerry_can"}, {"WEAPON_FIREEXTINGUISHER", "fire_extinguisher"},
    {"GADGET_PARACHUTE", "parachute"},
};

const char* CategoryPicture(const std::string& category) {
    if (category == "Pistols") return "pistol";
    if (category == "SMGs") return "smg";
    if (category == "Shotguns") return "pump_shotgun";
    if (category == "Assault rifles") return "carbine";
    if (category == "Machine guns") return "machine_gun";
    if (category == "Sniper rifles") return "sniper";
    if (category == "Heavy weapons") return "rpg";
    if (category == "Throwables") return "grenade";
    if (category == "Melee") return "knife";
    if (category == "Ammo") return "bullets";
    if (category == "Snacks") return "candy";
    return "parachute";
}

const char* WeaponPicture(uint32_t h, const std::string& category) {
    static std::unordered_map<uint32_t, const char*> byHash;
    if (byHash.empty())
        for (const Picture& p : kPictures) byHash[Joaat(p.weapon)] = p.icon;
    auto it = byHash.find(h);
    return it != byHash.end() ? it->second : CategoryPicture(category);
}

const char* AmmoPicture(const std::string& type) {
    if (type == "AMMO_SHOTGUN") return "shells";
    if (type == "AMMO_SNIPER") return "sniper_round";
    if (type == "AMMO_GRENADELAUNCHER") return "launcher_round";
    if (type == "AMMO_RPG") return "rocket";
    return "bullets";
}

const char* SnackPicture(size_t i) {
    static const char* const pics[] = {"candy", "candy", "candy", "soda", "soda", "first_aid"};
    return i < std::size(pics) ? pics[i] : "candy";
}

void LinkIcons() {
    if (iconLinks.empty() || st.time < nextIconCheck) return;
    nextIconCheck = st.time + 2.0;
    WithModel([](core::Model& m) {
        if (!m.iconTexture || m.icons.empty()) return;
        if (m.icons.count(iconLinks.front().first)) return;
        int linked = 0;
        for (const auto& [item, icon] : iconLinks) {
            auto it = m.icons.find(icon);
            if (it == m.icons.end()) continue;
            m.icons[item] = it->second;
            ++linked;
        }
        LOG("item icons: %d items got a picture", linked);
    });
}

std::string Text(const char* label) {
    if (!label || !*label) return {};
    if (!n::DOES_TEXT_LABEL_EXIST(label)) return {};
    const char* t = n::GET_FILENAME_FOR_AUDIO_CONVERSATION(label);
    if (!t || !*t || std::string(t) == "NULL") return {};
    return t;
}

const char* Category(uint32_t group) {
    static const uint32_t pistol = Joaat("GROUP_PISTOL"), stun = Joaat("GROUP_STUNGUN"), smg = Joaat("GROUP_SMG"),
                          shotgun = Joaat("GROUP_SHOTGUN"), rifle = Joaat("GROUP_RIFLE"), mg = Joaat("GROUP_MG"),
                          sniper = Joaat("GROUP_SNIPER"), heavy = Joaat("GROUP_HEAVY"), thrown = Joaat("GROUP_THROWN"),
                          melee = Joaat("GROUP_MELEE"), petrol = Joaat("GROUP_PETROLCAN"), fire = Joaat("GROUP_FIREEXTINGUISHER"),
                          chute = Joaat("GROUP_PARACHUTE");
    if (group == pistol || group == stun) return "Pistols";
    if (group == smg) return "SMGs";
    if (group == shotgun) return "Shotguns";
    if (group == rifle) return "Assault rifles";
    if (group == mg) return "Machine guns";
    if (group == sniper) return "Sniper rifles";
    if (group == heavy) return "Heavy weapons";
    if (group == thrown) return "Throwables";
    if (group == melee) return "Melee";
    if (group == petrol || group == fire || group == chute) return "Armor and items";
    return nullptr;
}

void BuildList() {
    std::vector<core::Item> items;
    std::unordered_set<uint32_t> seen;
    for (size_t i = 0; i < lists::kWeaponCount; ++i) {
        const lists::Weapon& w = lists::kWeapons[i];
        uint32_t h = Joaat(w.model);
        if (!n::IS_WEAPON_VALID(h) || !seen.insert(h).second) continue;
        known.push_back(h);
        weaponNames[h] = w.name;
        items.push_back({"w:" + std::to_string(h), w.name, w.category});
    }
    int dlc = n::GET_NUM_DLC_WEAPONS_SP();
    int added = 0;
    for (int i = 0; i < dlc && i < 1024; ++i) {
        alignas(8) uint8_t data[512] = {};
        if (!n::GET_DLC_WEAPON_DATA_SP(i, data)) continue;
        uint32_t h = 0;
        std::memcpy(&h, data + 8, 4);
        if (!h || !n::IS_WEAPON_VALID(h) || !seen.insert(h).second) continue;
        char label[65] = {};
        std::memcpy(label, data + 56, 64);
        std::string name = Text(label);
        const char* cat = Category(n::GET_WEAPONTYPE_GROUP(h));
        if (name.empty() || !cat) continue;
        known.push_back(h);
        weaponNames[h] = name;
        items.push_back({"w:" + std::to_string(h), name, cat});
        ++added;
    }
    for (size_t i = 0; i < lists::kAmmoCount; ++i) items.push_back({std::string("ammo:") + lists::kAmmo[i].type, lists::kAmmo[i].name, "Ammo"});
    for (size_t i = 0; i < lists::kArmorCount; ++i)
        items.push_back({"armor:" + std::to_string(lists::kArmor[i].amount), lists::kArmor[i].name, "Armor and items"});
    for (size_t i = 0; i < lists::kSnackCount; ++i) items.push_back({"snack:" + std::to_string(i), lists::kSnacks[i].name, "Snacks"});
    iconLinks.clear();
    for (const core::Item& it : items) {
        const char* pic = nullptr;
        if (it.id.rfind("w:", 0) == 0) pic = WeaponPicture((uint32_t)std::stoul(it.id.substr(2)), it.category);
        else if (it.id.rfind("ammo:", 0) == 0) pic = AmmoPicture(it.id.substr(5));
        else if (it.id.rfind("armor:", 0) == 0) pic = "armor";
        else if (it.id.rfind("snack:", 0) == 0) pic = SnackPicture((size_t)std::stoul(it.id.substr(6)));
        if (pic) iconLinks.push_back({it.id, pic});
    }
    LOG("item list: %zu items, %d weapons from add-on packs", items.size(), added);
    WithModel([&](core::Model& m) {
        m.items = std::move(items);
        m.categories = {"Pistols", "SMGs", "Shotguns", "Assault rifles", "Machine guns", "Sniper rifles", "Heavy weapons", "Throwables",
                        "Melee", "Ammo", "Armor and items", "Snacks"};
        m.itemNote = false;
        m.itemIds = false;
        m.duplicateButton = false;
        m.itemMax = 25;
    });
}

void GiveWeapon(uint32_t h, int count) {
    static const uint32_t thrown = Joaat("GROUP_THROWN");
    bool throwable = n::GET_WEAPONTYPE_GROUP(h) == thrown;
    bool had = n::HAS_PED_GOT_WEAPON(st.ped, h, 0) != 0;
    if (!had) n::GIVE_WEAPON_TO_PED(st.ped, h, throwable ? count : 9999, 0, 0);
    int max = 0;
    if (throwable) {
        if (had) n::ADD_AMMO_TO_PED(st.ped, h, count);
    } else if (n::GET_MAX_AMMO(st.ped, h, &max) && max > 0) {
        n::SET_PED_AMMO(st.ped, h, max, 0);
    }
    if (!n::HAS_PED_GOT_WEAPON(st.ped, h, 0)) {
        Note("The game did not give " + weaponNames[h]);
        return;
    }
    std::string name = weaponNames.count(h) ? weaponNames[h] : std::string("weapon");
    Note(throwable ? "Added " + std::to_string(count) + " x " + name : "Added " + name + " with full ammo");
}

void Give(const std::string& id, int count) {
    if (!st.ped || !st.alive) {
        Note("Items can be added when your character is alive");
        return;
    }
    count = std::clamp(count, 1, 25);
    try {
        if (id.rfind("w:", 0) == 0) {
            GiveWeapon((uint32_t)std::stoul(id.substr(2)), count);
        } else if (id.rfind("ammo:", 0) == 0) {
            std::string type = id.substr(5);
            for (size_t i = 0; i < lists::kAmmoCount; ++i) {
                if (type != lists::kAmmo[i].type) continue;
                n::ADD_PED_AMMO_BY_TYPE(st.ped, Joaat(lists::kAmmo[i].type), lists::kAmmo[i].rounds * count);
                Note("Added " + std::to_string(count) + " x " + lists::kAmmo[i].name);
            }
        } else if (id.rfind("armor:", 0) == 0) {
            int amount = std::clamp(std::stoi(id.substr(6)), 0, 100);
            int cap = n::GET_PLAYER_MAX_ARMOUR(st.player);
            if (cap > 0) amount = std::min(amount, cap);
            int now = n::GET_PED_ARMOUR(st.ped);
            n::SET_PED_ARMOUR(st.ped, std::max(now, amount));
            Note("Armor set to " + std::to_string(std::max(now, amount)));
        } else if (id.rfind("snack:", 0) == 0) {
            size_t i = (size_t)std::stoul(id.substr(6));
            if (i >= lists::kSnackCount) return;
            int hp = n::GET_ENTITY_HEALTH(st.ped), max = n::GET_ENTITY_MAX_HEALTH(st.ped);
            int room = std::max(0, max - 100);
            int heal = room * lists::kSnacks[i].percent * count / 100;
            n::SET_ENTITY_HEALTH(st.ped, std::min(max, hp + std::max(1, heal)), 0, 0);
            Note(std::string("You ate ") + lists::kSnacks[i].name + (count > 1 ? " x" + std::to_string(count) : std::string()));
        }
    } catch (...) {
        LOG("bad item id %s", id.c_str());
    }
}

}

const std::vector<uint32_t>& KnownWeapons() { return known; }

bool IsGun(uint32_t w) {
    if (!w) return false;
    auto it = gunCache.find(w);
    if (it != gunCache.end()) return it->second;
    static const uint32_t pistol = Joaat("GROUP_PISTOL"), stun = Joaat("GROUP_STUNGUN"), smg = Joaat("GROUP_SMG"),
                          shotgun = Joaat("GROUP_SHOTGUN"), rifle = Joaat("GROUP_RIFLE"), mg = Joaat("GROUP_MG"),
                          sniper = Joaat("GROUP_SNIPER"), heavy = Joaat("GROUP_HEAVY");
    uint32_t g = n::GET_WEAPONTYPE_GROUP(w);
    bool gun = g == pistol || g == stun || g == smg || g == shotgun || g == rifle || g == mg || g == sniper || g == heavy;
    gunCache[w] = gun;
    return gun;
}

void GiverInit(core::Model&) {
    BuildList();
    WithModel([](core::Model& m) {
        m.spawn = [](const core::Item& it, int count) {
            std::string id = it.id;
            Post([id, count] { Give(id, count); });
        };
    });
    Ready("item_giver", true);
}

void GiverTick() { LinkIcons(); }

void GiverOff() {}

}
