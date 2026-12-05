#include "core/thrillofthefight_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace thrillofthefight {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Fight = Tab::Survival;
const Tab Defense = Tab::Crafting;
const Tab Spam = Tab::Biomods;
const Tab World = Tab::World;

Feature& Add(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint) {
    Feature f;
    f.tab = tab;
    f.group = group;
    f.id = id;
    f.label = label;
    f.hint = hint;
    m.features.push_back(std::move(f));
    return m.features.back();
}

void Option(Model& m, const char* id, const char* label, const char* hint) {
    Feature& f = Add(m, Tab::Settings, "VR menu", id, label, hint);
    f.counts = false;
    f.on = true;
}

void Toggle(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint) {
    Add(m, tab, group, id, label, hint);
}

void Slider(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, float mn, float mx,
            float def, float step, const char* fmt) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Slider;
    f.min = mn;
    f.max = mx;
    f.def = def;
    f.value = def;
    f.step = step;
    f.fmt = fmt;
}

void Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(21);
    m.tabs = {Fight, Defense, Spam, World, Tab::Settings};
    m.plainTabs = {Spam};
    m.tabLabels = {{Fight, "Fight", ICON_ZAP},
                   {Defense, "Defense", ICON_SHIELD},
                   {Spam, "Hit spam", ICON_ACTIVITY},
                   {World, "World", ICON_GLOBE}};

    Toggle(m, Fight, "Knockout", "instant_ko", "Instant knockout", "Any punch that lands knocks them out");
    Action(m, Fight, "Knockout", "knockout", "Knock out", "Knocks the opponent out right now", "Apply");
    Slider(m, Fight, "Punches", "damage_mult", "Damage multiplier", "How much damage every hit does", 1.0f, 10.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Fight, "Punches", "weak_points", "Always hit weak points", "Every hit counts as a weak spot hit");
    Toggle(m, Fight, "Punches", "hit_aura", "Hit aura", "Hits the opponent when they get close");
    Slider(m, Fight, "Punches", "hit_aura_range", "Hit aura range", "How close they have to be for Hit aura", 0.3f, 2.0f, 0.8f, 0.1f, "%.1f m");
    Slider(m, Fight, "Punches", "arm_extender", "Arm extender", "How far your arms reach", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");

    Toggle(m, Defense, "Defense", "block_all", "Block every hit", "The opponent's punches never hurt you");
    Toggle(m, Defense, "Defense", "freeze_opponent", "Freeze opponent", "The opponent stops moving and punching");

    Toggle(m, Spam, "Hit spam", "hit_spam", "Hit spam", "Your gloves fly into them and keep hitting");
    Slider(m, Spam, "Hit spam", "spam_damage", "Spam damage", "How hard every spam hit lands", 0.1f, 10.0f, 1.0f, 0.1f, "%.1fx");
    Slider(m, Spam, "Hit spam", "spam_speed", "Spam speed", "How many hits every second", 1.0f, 20.0f, 6.0f, 1.0f, "%.0f a second");
    Toggle(m, Spam, "Hit spam", "spam_head", "Aim at the head", "On hits the face, off hits the body");
    Toggle(m, Spam, "Hit spam", "spam_block", "Block while spamming", "Their punches can't hurt you meanwhile");

    Slider(m, World, "World", "game_speed", "Game speed", "Slower or faster fights", 0.1f, 2.0f, 1.0f, 0.05f, "%.2fx");
    Slider(m, World, "World", "height", "Height", "Makes you taller or smaller", 0.5f, 2.0f, 1.0f, 0.05f, "%.2fx");
    Toggle(m, World, "World", "mute_crowd", "Mute crowd", "The crowd goes silent");

    Option(m, "vr_sounds", "Press sound", "A click when you press a button");
    Option(m, "vr_haptics", "Press buzz", "A small buzz when you press a button");
    Option(m, "vr_ray", "Hand pointer", "Point your right glove, then pull the right trigger");

    m.gameName = "The Thrill of the Fight";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
