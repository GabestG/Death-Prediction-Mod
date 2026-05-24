#pragma once
#include <string>

namespace SessionManager {
    void fetchSessionToken(std::string const& streamer);
    extern std::string sessionToken;
}