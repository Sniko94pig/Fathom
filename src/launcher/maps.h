#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace launcher::maps {

enum Game { Subnautica = 0, Subnautica2 = 1, SonsOfTheForest = 2, Borderlands3 = 3, GrandTheftAutoV = 4, ScheduleI = 5, TheForest = 6, Fortnite = 7, Count = 8 };

struct Kind {
    const char* name;
    const char* icon;
    uint8_t r, g, b;
};

struct Place {
    int kind;
    const char* name;
    const char* note;
    float x, y, z;
};

struct Area {
    const char* name;
    float x, z, reach;
};

struct Sheet {
    const char* file;
    const char* name;
    const char* note;
    bool dlc;
};

struct LivePlace {
    int kind = 0;
    std::string name;
    float x = 0, y = 0, z = 0;
};

struct Image {
    int game = 0;
    int sheet = 0;
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    std::string note;
    bool partial = false;
    std::vector<LivePlace> places;
    long long stamp = 0;
};

struct Request {
    std::wstring folder[Count];
    bool found[Count] = {};
    int only = -1;
};

const char* Title(int game);
const Kind* Kinds(int game, int& count);
const Sheet* Sheets(int game, int& count);
const Place* Places(int game, int& count);
const Place* SheetPlaces(int game, int sheet, int& count);
const Area* Areas(int game, int& count);
bool World(int game, float& x0, float& z0, float& x1, float& z1);
bool Flat(int game);
void SetWorld(int game, float x0, float z0, float x1, float z1);
void SetPlaces(int game, const std::vector<LivePlace>& list);
long long Stamp(int game, const std::wstring& folder);
const char* Axis(int game);

void Clear(Image& img);
void Start(const Request& r);
bool Take(Image& out);
std::string Status(int game);
bool Busy();
void Stop();

}
