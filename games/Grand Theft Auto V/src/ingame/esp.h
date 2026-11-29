#pragma once
#include <vector>

namespace esp {

enum Kind { Person, Enemy, Police, Friend };

struct Box {
    float cx = 0;
    float top = 0;
    float bottom = 0;
    float health = -1;
    float dist = 0;
    int kind = Person;
};

void Set(std::vector<Box>&& boxes);
void Clear();
void Draw();

}
