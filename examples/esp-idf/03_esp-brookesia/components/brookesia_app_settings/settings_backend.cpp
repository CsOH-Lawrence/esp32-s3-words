#include "settings_backend.hpp"
#include "settings_connection.hpp"
#include "vocab_store.hpp"
#include "vocab_net.hpp"
#include "vocab_audio.hpp"
#include "device_resources.hpp"
#include "bsp/esp-bsp.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <new>

namespace device_settings {
namespace {
int light = 80;
std::atomic<bool> working{false}, complete{false};
Result result;
struct Job { Operation operation; char name[33]; char password[65]; };
bool enabledPreference() {return !(vocab::Store::get().settings().reserved & vocab::WifiDisabled);}
void worker(void *arg) {
    auto *job = static_cast<Job *>(arg);
    auto &net = vocab::Net::get();
    result = {};
    result.operation = job->operation;
    switch (job->operation) {
    case Operation::Enable: result.ok = net.setEnabled(true) == ESP_OK; break;
    case Operation::Disable: result.ok = net.setEnabled(false) == ESP_OK; break;
    case Operation::Disconnect: net.disconnect(); result.ok = true; break;
    case Operation::Scan: {
        if (net.begin(true) == ESP_OK && net.setEnabled(true) == ESP_OK) {
            vocab::ApInfo aps[24]{};
            const int scanned = net.scan(aps, 24);
            result.count = std::clamp(scanned,0,24);
            result.ok = scanned >= 0;
            for (int i=0; i<result.count; ++i) {
                std::snprintf(result.networks[i].name,sizeof(result.networks[i].name),"%.32s",aps[i].ssid);
                result.networks[i].signal=aps[i].rssi;
                result.networks[i].secure=aps[i].secure;
            }
        }
        break;
    }
    case Operation::Connect: {
        uint32_t token=0;
        if (net.setEnabled(true) == ESP_OK && net.connect(job->name,job->password,&token)) {
            const bool gotIp=net.waitForIp(15000);
            const auto outcome=finishConnection(net,token,gotIp,[&](){
                // Lock order is GUI -> NetGuard. Net never waits for the GUI.
                // The token is rechecked after waiting so a newer Words
                // connection cannot be overwritten by this old Settings job.
                if (bsp_display_lock(-1) != ESP_OK) return false;
                const bool saved=net.saveCredentialsIfCurrent(token,job->name,job->password);
                bsp_display_unlock();
                return saved;
            });
            result.ok=outcome==ConnectionOutcome::Connected;
            result.superseded=outcome==ConnectionOutcome::Superseded;
            if(result.ok)net.sntpStart();
        }
        break;
    }
    }
    std::memset(job->password,0,sizeof(job->password));
    delete job;
    complete.store(true,std::memory_order_release);
    vTaskDelete(nullptr);
}
}
void initialize() {
    vocab::Store::get().begin();
    nvs_handle_t h;
    if(nvs_open("device",NVS_READONLY,&h)==ESP_OK) {
        uint8_t v=80;
        if(nvs_get_u8(h,"brightness",&v)==ESP_OK) light=std::clamp(int(v),10,100);
        nvs_close(h);
    }
    bsp_display_brightness_set(light);
}
int brightness(){return light;}
bool brightness(int v,bool save) {
    v=std::clamp(v,10,100);
    if(bsp_display_brightness_set(v)!=ESP_OK)return false;
    light=v;
    if(save) {nvs_handle_t h;if(nvs_open("device",NVS_READWRITE,&h)==ESP_OK){nvs_set_u8(h,"brightness",v);nvs_commit(h);nvs_close(h);}}
    return true;
}
int volume(){return vocab::Store::get().settings().volume;}
void volume(int v,bool save) {
    v=std::clamp(v,0,100);
    auto &store=vocab::Store::get();store.settings().volume=v;
    // The switch in Words remains a per-app pronunciation preference.
    vocab::Speaker::get().setVolume(v);
    if(save)store.saveSettings();
}
bool wifiEnabled(){return enabledPreference();}
bool autoConnect(){return !(vocab::Store::get().settings().reserved & vocab::WifiAutoDisabled);}
void autoConnect(bool value){auto &s=vocab::Store::get();if(value)s.settings().reserved&=~vocab::WifiAutoDisabled;else s.settings().reserved|=vocab::WifiAutoDisabled;s.saveSettings();}
bool connected(){return vocab::Net::get().connected();}
std::string savedNetwork(){return vocab::Store::get().settings().ssid;}
bool sdReady(){return device_resources::sdReady();}
bool busy(){return working.load(std::memory_order_acquire);}
bool request(Operation op,const char *name,const char *password) {
    if(working.exchange(true))return false;
    auto *job=new(std::nothrow) Job{};
    if(!job){working=false;return false;}
    job->operation=op;
    std::snprintf(job->name,sizeof(job->name),"%.32s",name);
    std::snprintf(job->password,sizeof(job->password),"%.64s",password);
    complete=false;
    if(xTaskCreate(worker,"settings_net",6144,job,3,nullptr)!=pdPASS){delete job;working=false;return false;}
    // Commands can now finish even if the user leaves this screen.
    auto &store=vocab::Store::get();
    if(op==Operation::Enable)store.settings().reserved&=~vocab::WifiDisabled;
    if(op==Operation::Disable)store.settings().reserved|=vocab::WifiDisabled;
    if(op==Operation::Disconnect)store.settings().reserved|=vocab::WifiAutoDisabled;
    if(op==Operation::Enable||op==Operation::Disable||op==Operation::Disconnect)store.saveSettings();
    return true;
}
bool takeResult(Result &out) {
    if(!complete.load(std::memory_order_acquire))return false;
    out=result;
    complete=false;working=false;
    if(!out.ok && (out.operation==Operation::Enable || out.operation==Operation::Disable)) {
        auto &s=vocab::Store::get();
        if(vocab::Net::get().enabled())s.settings().reserved&=~vocab::WifiDisabled;else s.settings().reserved|=vocab::WifiDisabled;
        s.saveSettings();
    }
    return true;
}
}
