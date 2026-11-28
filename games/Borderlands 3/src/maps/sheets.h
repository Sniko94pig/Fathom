#pragma once

namespace bl3map {

struct SheetInfo {
    const char* file;
    const char* name;
    const char* note;
    bool dlc;
    int resource;
};

inline constexpr SheetInfo kSheets[] = {
    {"pandora.png", "Pandora", "", false, 301},
    {"sanctuary.png", "Sanctuary III", "", false, 302},
    {"promethea.png", "Promethea", "", false, 303},
    {"athenas.png", "Athenas", "", false, 304},
    {"eden6.png", "Eden-6", "", false, 305},
    {"nekrotafeyo.png", "Nekrotafeyo", "", false, 306},
    {"dlc_moxxis_heist.png", "Moxxi's Heist of the Handsome Jackpot",
     "Also shows Midnight's Cairn from the free Takedown at the Maliwan Blacksite", true, 307},
    {"dlc_guns_love_and_tentacles.png", "Guns, Love, and Tentacles", "", true, 308},
    {"dlc_bounty_of_blood.png", "Bounty of Blood", "", true, 309},
    {"dlc_psycho_krieg.png", "Psycho Krieg and the Fantastic Fustercluck", "", true, 310},
    {"dlc_guardian_breach_and_villa_ultraviolet.png", "Takedown at the Guardian Breach, Villa Ultraviolet and The Heck Hole",
     "Free updates and events, not paid DLC", true, 311},
};

}
