#pragma once
#include <cstdint>
#include <string>

namespace fusion {

enum Fn { Loop, CounterSet, NextFrame, Jump, ForceAnim, PlaySample, Grow, Hide, Show, AnimUpdate, FnCount };

bool Check(std::string& err, bool& wrongGame);
void* Address(Fn f);
void UseOriginal(Fn f, void* original);

uint8_t* RunHeader();
int Quit();
int Loops();

int IndexOf(int oi);
int OiAt(int index);
uint8_t* First(int oi);
uint8_t* Next(uint8_t* obj);
int OiOf(uint8_t* obj);

int Counter(uint8_t* obj);
bool SetCounter(uint8_t* obj, int v);
int Alt(uint8_t* obj, int i);
bool SetAlt(uint8_t* obj, int i, int v);
int X(uint8_t* obj);
int Y(uint8_t* obj);
bool Move(uint8_t* obj, int x, int y);
bool Visible(uint8_t* obj);
void SetVisible(uint8_t* obj, bool on);
int Anim(uint8_t* obj);
int Forced(uint8_t* obj);
void Force(uint8_t* obj, int forced);

}
