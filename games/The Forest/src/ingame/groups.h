#pragma once
#include "ingame/cheats.h"
#include "ingame/log.h"
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#define TF_GROUP(ns)                                                         \
    namespace ns {                                                           \
    bool Resolve();                                                          \
    bool Supported(const std::string& id);                                   \
    bool HostOnly(const std::string& id);                                    \
    bool SoloOnly(const std::string& id);                                    \
    bool GameFlag(const std::string& id);                                    \
    void Tick(const tf::Ctx& c);                                             \
    void Release(const tf::Ctx& c);                                          \
    void Action(const std::string& id, const tf::Ctx& c);                    \
    }

TF_GROUP(tfplayer)
TF_GROUP(tfcombat)
TF_GROUP(tfbuild)
TF_GROUP(tfworld)
TF_GROUP(tfitems)
TF_GROUP(tfmore)
TF_GROUP(tfnpc)
TF_GROUP(tficons)

namespace tfitems {
void Wire(core::Model& m, std::mutex& lock);
void Publish(core::Model& m, const tf::World& w);
bool HudShown();
int PropRevision();
std::vector<std::pair<std::string, mono::Object*>> PropPictures();
}

namespace tfworld {
void Wire(core::Model& m, std::mutex& lock);
void Publish(core::Model& m, const tf::World& w);
}

namespace tfmore {
void Wire(core::Model& m, std::mutex& lock);
void Publish(core::Model& m, const tf::World& w);
}

namespace tfnpc {
void Wire(core::Model& m, std::mutex& lock);
void Publish(core::Model& m, const tf::World& w);
}
