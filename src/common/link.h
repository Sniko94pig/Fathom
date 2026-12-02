#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace flink {

uint64_t Now();
bool AppRunning();
bool InsideDll();
unsigned long FindProcess(const wchar_t* exe);

class Host {
public:
    Host() = default;
    ~Host();
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    bool Start();
    bool Ready() const { return view != nullptr; }
    bool Swap(std::string& commands, const std::string* state, std::deque<std::string>& events);
    uint64_t AppBeat() const { return appBeat; }

private:
    void Close();
    void* map = nullptr;
    void* view = nullptr;
    void* lock = nullptr;
    uint64_t appBeat = 0;
};

class Client {
public:
    Client() = default;
    ~Client();
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    bool Connect(unsigned long pid);
    void Close();
    bool Connected() const { return view != nullptr; }
    unsigned long Pid() const { return pid; }
    int Swap(std::deque<std::string>& outbox, std::string& state, bool& fresh, std::vector<std::string>& events, uint64_t& beat);

private:
    void* map = nullptr;
    void* view = nullptr;
    void* lock = nullptr;
    unsigned long pid = 0;
    uint32_t seen = 0;
};

}
