#include "SessionManager.hpp"
#include "RuntimeState.hpp"
#include <Geode/utils/web.hpp>
#include <Geode/loader/Mod.hpp>

using namespace geode::prelude;

/*
    This code manages authentication with the server.
    It exchanges the persistent client token for a temporary session token, which is used to authenticate all gameplay requests.
*/

namespace SessionManager {

    std::string sessionToken;

    void fetchSessionToken(std::string const& streamer) {
        std::string clientToken = Mod::get()->getSavedValue<std::string>("clientToken");
        try {
            // request a temporary session token from the server
            auto res = web::WebRequest().header("client", clientToken).postSync("http://79.72.19.222:3000/session/" + streamer);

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

            // after all validation checks pass, store the session token
            sessionToken = tokenOpt.unwrap();
            RuntimeState::connected = true;
        }
        catch (...) {
            RuntimeState::connected = false;
            log::warn("Session request failed (exception)");
        }
    }
}
