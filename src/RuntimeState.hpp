#pragma once

struct RuntimeState {
    inline static bool serverOnline = false;
    inline static bool connected = false;
    inline static std::string activeStreamer;
};