#pragma once
#include <string>

namespace device_settings {
struct Network { char name[33]{}; int signal = 0; bool secure = false; };
enum class Operation { Scan, Connect, Enable, Disable, Disconnect };
struct Result {
    Operation operation{};
    bool ok = false;
    bool superseded = false;
    int count = 0;
    Network networks[24]{};
};
void initialize();
int brightness();
bool brightness(int value, bool save);
int volume();
void volume(int value, bool save);
bool wifiEnabled();
bool autoConnect();
void autoConnect(bool value);
bool connected();
std::string savedNetwork();
bool sdReady();
bool busy();
bool request(Operation op, const char *name = "", const char *password = "");
bool takeResult(Result &result);
}
