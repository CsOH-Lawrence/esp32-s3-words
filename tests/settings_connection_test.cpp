#include "settings_connection.hpp"
#include "net_request.hpp"
#include <cassert>
#include <cstdio>
struct MockNet {
    vocab::RequestGeneration requests;
    bool online=false;
    int disconnects=0,saves=0;
    uint32_t connect(){online=true;return requests.next();}
    bool isCurrentRequest(uint32_t token){return requests.current(token);}
    bool disconnectIfCurrent(uint32_t token){if(!requests.current(token))return false;requests.next();online=false;++disconnects;return true;}
    bool save(uint32_t token){if(!requests.current(token))return false;++saves;return true;}
};
int main(){
    using device_settings::ConnectionOutcome;using device_settings::finishConnection;
    MockNet net;
    auto settings=net.connect();auto words=net.connect();
    // Settings times out or receives Words' GOT_IP after leaving its page.
    assert(finishConnection(net,settings,false,[&](){return net.save(settings);})==ConnectionOutcome::Superseded);
    assert(finishConnection(net,settings,true,[&](){return net.save(settings);})==ConnectionOutcome::Superseded);
    assert(net.online&&net.isCurrentRequest(words)&&net.disconnects==0&&net.saves==0);
    // A newer request starts while the old completion waits for the GUI lock.
    settings=net.connect();
    assert(finishConnection(net,settings,true,[&](){words=net.connect();return net.save(settings);})==ConnectionOutcome::Superseded);
    assert(net.online&&net.isCurrentRequest(words)&&net.disconnects==0&&net.saves==0);
    // An ordinary successful request saves once; a current failure may cancel.
    settings=net.connect();assert(finishConnection(net,settings,true,[&](){return net.save(settings);})==ConnectionOutcome::Connected);
    assert(net.saves==1&&net.disconnects==0);
    settings=net.connect();assert(finishConnection(net,settings,false,[&](){return net.save(settings);})==ConnectionOutcome::Failed);
    assert(!net.online&&net.disconnects==1);
    // Explicit disable/disconnect invalidates old completions too.
    settings=net.connect();net.requests.next();net.online=false;
    assert(finishConnection(net,settings,true,[&](){return net.save(settings);})==ConnectionOutcome::Superseded);
    assert(!net.online&&net.disconnects==1&&net.saves==1);
    std::puts("PASS: stale Settings completions cannot save or disconnect newer Words connections; GUI-wait race, success/failure and cancellation covered");
}
