#include "settings_backend.hpp"
#include <algorithm>
#include <cstdio>
namespace device_settings {
static int light=80,sound=70;static bool on=true,automatic=true,online=false,pending=false,done=false;
static Result result;
void initialize(){}
int brightness(){return light;}
bool brightness(int value,bool){light=std::clamp(value,10,100);return true;}
int volume(){return sound;}
void volume(int value,bool){sound=std::clamp(value,0,100);}
bool wifiEnabled(){return on;}
bool autoConnect(){return automatic;}
void autoConnect(bool v){automatic=v;}
bool connected(){return online;}
std::string savedNetwork(){return "Demo network";}
bool sdReady(){return true;}
bool busy(){return pending;}
bool request(Operation op,const char *,const char *){if(pending)return false;pending=true;done=true;result={};result.operation=op;result.ok=true;
    if(op==Operation::Scan){result.count=3;std::snprintf(result.networks[0].name,33,"Demo network");result.networks[0].secure=true;result.networks[0].signal=-42;std::snprintf(result.networks[1].name,33,"Study room");result.networks[1].secure=true;result.networks[1].signal=-60;std::snprintf(result.networks[2].name,33,"Open network");result.networks[2].signal=-71;}
    if(op==Operation::Enable)on=true;if(op==Operation::Disable){on=false;online=false;}if(op==Operation::Connect)online=true;if(op==Operation::Disconnect){online=false;automatic=false;}return true;}
bool takeResult(Result &r){if(!done)return false;r=result;done=false;pending=false;return true;}
}
