#pragma once
#include <cstdint>
namespace device_settings {
enum class ConnectionOutcome { Connected, Failed, Superseded };
// Saving can wait for the GUI lock; the network may change during that wait.
// Both save() and disconnectIfCurrent() recheck the token under NetGuard.
template<class Network, class Save>
ConnectionOutcome finishConnection(Network &net, uint32_t token, bool gotIp, Save save) {
    if (!net.isCurrentRequest(token)) return ConnectionOutcome::Superseded;
    if (gotIp && save()) return ConnectionOutcome::Connected;
    if (!net.disconnectIfCurrent(token)) return ConnectionOutcome::Superseded;
    return ConnectionOutcome::Failed;
}
}
