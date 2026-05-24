#include "SessionManager.hpp"
#include "RuntimeState.hpp"
#include <Geode/utils/web.hpp>
#include <Geode/loader/Mod.hpp>

using namespace geode::prelude;

namespace SessionManager {

    std::string sessionToken;

void fetchSessionToken(std::string const& streamer) {
    try {
        auto res = web::WebRequest()
            .postSync("http://127.0.0.1:3000/session/" + streamer);

        if (!res.ok()) {
            log::warn("Session request failed: HTTP {}", res.code());
            RuntimeState::connected = false;
            return;
        }

        auto jsonRes = res.json();
        if (!jsonRes) {
            log::warn("Session response is not JSON");
            RuntimeState::connected = false;
            return;
        }

        auto json = jsonRes.unwrap();

        auto tokenOpt = json["token"].asString();
        if (!tokenOpt) {
            log::warn("No token in response");
            RuntimeState::connected = false;
            return;
        }

        sessionToken = tokenOpt.unwrap();
        RuntimeState::connected = true;

        log::info("Session token received: {}", sessionToken);
    }
    catch (...) {
        RuntimeState::connected = false;
        log::warn("Session request failed (exception)");
    }
}
}
