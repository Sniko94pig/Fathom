#include "game/internal.h"
#include "game/mem.h"
#include "game/shv.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace gtav {

namespace {

const V3 kClub{116.0f, -1292.0f, 29.0f};
const int kBlock = 0x40000;
const int kPage = 0x4000;
const int32_t kFull = 7500;
const double kStep = 0.5;
const float kPerSecond = 30.0f;

struct Candidate {
    int id = 0;
    int32_t last = 0;
};

struct Liking {
    int phase = 0;
    bool done = false;
    double next = 0;
    double taken = 0;
    uint64_t takenTick = 0;
    int rounds = 0;
    int slots = 0;
    int tries = 0;
    std::vector<int32_t> snap;
    std::vector<Candidate> cands;
} like;

std::vector<uint64_t> page;

bool InClub() {
    static const uint32_t script = Joaat("stripclub");
    if (!st.ped || !st.alive || st.vehicle) return false;
    if (Dist(st.pos, kClub) > 45.0f) return false;
    if (!n::GET_INTERIOR_FROM_ENTITY(st.ped)) return false;
    return n::GET_NUMBER_OF_THREADS_RUNNING_THE_SCRIPT_WITH_THIS_HASH(script) > 0;
}

void BouncerTick() {
    if (!On("club_touch") || !InClub()) return;
    static const uint32_t bouncer = Joaat("s_m_m_bouncer_01");
    int interior = n::GET_INTERIOR_FROM_ENTITY(st.ped);
    for (int ped : AllPeds()) {
        if (!ped || ped == st.ped || !n::DOES_ENTITY_EXIST(ped)) continue;
        if ((uint32_t)n::GET_ENTITY_MODEL(ped) != bouncer || n::IS_PED_DEAD_OR_DYING(ped, 1)) continue;
        if (n::GET_INTERIOR_FROM_ENTITY(ped) != interior) continue;
        V3 bp = n::GET_ENTITY_COORDS(ped, false);
        if (Dist(bp, st.pos) > 30.0f) continue;
        if (!n::IS_PED_FACING_PED(ped, st.ped, 80.0f)) continue;
        float toPlayer = n::GET_HEADING_FROM_VECTOR_2D(st.pos.x - bp.x, st.pos.y - bp.y);
        n::SET_ENTITY_HEADING(ped, std::fmod(toPlayer + 180.0f, 360.0f));
    }
}

int ReadableSlots(uint64_t* base) {
    int slots = 0;
    while (slots < kBlock && mem::Readable(base + slots, (size_t)kPage * sizeof(uint64_t))) slots += kPage;
    return slots;
}

bool ReadPage(uint64_t* base, int at) {
    page.resize(kPage);
    return mem::Copy(page.data(), base + at, (size_t)kPage * sizeof(uint64_t));
}

int32_t Low(uint64_t v) { return (int32_t)(uint32_t)(v & 0xFFFFFFFFull); }

void Restart() {
    like.phase = 0;
    like.rounds = 0;
    like.snap.clear();
    like.snap.shrink_to_fit();
    like.cands.clear();
}

bool Grew(int32_t before, int32_t now, double seconds, uint64_t frames) {
    float expect = kPerSecond * (float)seconds;
    int32_t d = now - before;
    if (now <= 0 || now > kFull || d < std::max(3, (int)(expect * 0.45f)) || d > (int)(expect * 1.4f) + 2) return false;
    bool fast = frames > 0 && seconds / (double)frames < 0.031;
    return !(fast && std::llabs((long long)d - (long long)frames) <= 1);
}

void Mark() {
    like.taken = st.time;
    like.takenTick = st.tick;
}

void TakeSnapshot() {
    uint64_t* base = shv::Global(0);
    like.slots = base ? ReadableSlots(base) : 0;
    if (!like.slots) {
        static bool told = false;
        if (!told) LOG("liking: the game's script values could not be read");
        told = true;
        like.done = true;
        return;
    }
    if (++like.tries == 1) LOG("liking: looking for the like meter in %d script values", like.slots);
    like.snap.assign((size_t)like.slots, INT32_MIN);
    for (int at = 0; at < like.slots; at += kPage) {
        if (!ReadPage(base, at)) continue;
        for (int k = 0; k < kPage; ++k) like.snap[(size_t)at + k] = Low(page[k]);
    }
    Mark();
    like.phase = 1;
}

void FirstCompare() {
    double seconds = st.time - like.taken;
    uint64_t frames = st.tick - like.takenTick;
    uint64_t* base = shv::Global(0);
    like.cands.clear();
    for (int at = 0; base && at < like.slots && like.cands.size() <= 64; at += kPage) {
        if (!ReadPage(base, at)) continue;
        for (int k = 0; k < kPage; ++k) {
            int32_t before = like.snap[(size_t)at + k];
            if (before < 0) continue;
            int32_t now = Low(page[k]);
            if (Grew(before, now, seconds, frames)) like.cands.push_back({at + k, now});
        }
    }
    like.snap.clear();
    like.snap.shrink_to_fit();
    Mark();
    if (like.cands.empty() || like.cands.size() > 64) {
        Restart();
        return;
    }
    like.phase = 2;
    like.rounds = 0;
}

void Fill() {
    if (!BackupOnce()) {
        TurnOff("club_like", "Your saves could not be backed up, so her like meter was not changed");
        return;
    }
    int filled = 0;
    for (const Candidate& c : like.cands) {
        uint64_t* p = shv::Global(c.id);
        int32_t now = 0;
        if (!p || c.id >= like.slots || !mem::Read((uintptr_t)p, now) || now != c.last) continue;
        if (mem::Write((uintptr_t)p, kFull)) {
            ++filled;
            LOG("liking: meter found at script value %d (was %d), set to full", c.id, now);
        }
    }
    like.done = true;
    if (filled) Note("Her like meter is full");
}

void Confirm() {
    double seconds = st.time - like.taken;
    uint64_t frames = st.tick - like.takenTick;
    std::vector<Candidate> keep;
    for (const Candidate& c : like.cands) {
        uint64_t* p = shv::Global(c.id);
        int32_t now = 0;
        if (!p || !mem::Read((uintptr_t)p, now) || !Grew(c.last, now, seconds, frames)) continue;
        keep.push_back({c.id, now});
    }
    like.cands.swap(keep);
    Mark();
    ++like.rounds;
    if (like.cands.empty() || like.rounds > 6) {
        Restart();
        return;
    }
    if (like.rounds >= 2 && like.cands.size() <= 2) Fill();
}

void LikeTick() {
    bool dancing = On("club_like") && InClub() && n::GET_RENDERING_CAM() != -1;
    if (!dancing) {
        if (like.phase || like.done) {
            Restart();
            like.done = false;
        }
        return;
    }
    if (like.done || st.time < like.next) return;
    like.next = st.time + kStep;
    if (like.phase == 0) TakeSnapshot();
    else if (like.phase == 1) FirstCompare();
    else Confirm();
}

}

void ClubInit() {
    Ready("club_touch", true);
    Ready("club_like", shv::Global(0) != nullptr, "Script Hook V can't read the game's script values");
}

void ClubTick() {
    BouncerTick();
    LikeTick();
}

void ClubOff() {
    like = Liking{};
    page.clear();
    page.shrink_to_fit();
}

}
