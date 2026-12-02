#pragma once
#include <string>
#include <vector>

namespace esp {

struct Row {
    std::string name;
    std::string place;
    int level = 0;
};

struct Panel {
    bool on = false;
    std::vector<Row> rows;
    std::string warning;
};

void Publish(Panel&& p);
void Clear();
void Draw(float scale);

}
