#pragma once
#include <string>
#include <vector>

namespace bridge {

enum class Status { Sent, Idle, Busy, NoPage, NoHelper, Failed, Broken };

struct Reply {
    Status status = Status::Failed;
    std::vector<std::string> replies;
    std::string error;
    bool hadCode = false;
};

bool Install(std::string& err, bool& broken);
Reply Push(const std::string& pageCode);
void Remove();

}
