#pragma once
#include "profile.hpp"
#include <functional>

namespace atlas {
inline int selfTest() {
    int count = 0;
    auto check = [&](bool result) { if (!result) throw std::runtime_error("Self-test assertion " + std::to_string(count + 1) + " failed."); ++count; };
    auto reject = [&](const std::function<void()>& action) {
        bool rejected = false;
        try {action();} catch (const std::exception&) {rejected = true;}
        check(rejected);
    };
    Profile p;
    validate(p);
    auto dpi = dpiPacket(p);
    check(dpi.size() == 56);
    check(Packet(dpi.begin(), dpi.begin() + 8) == Packet({4, 56, 1, 0, 1, 63, 0, 0}));
    check(Packet(dpi.begin() + 8, dpi.begin() + 16) == Packet({9, 18, 37, 75, 150, 141, 0, 0}));
    check(dpi[50] == 15 && dpi[51] == 37 && dpi[55] == 0);
    check(hex(pollingPacket(p)) == "06 09 01 01 fe 00 00 00 00");
    for (auto pair : {std::pair<int, int>{125, 8}, {250, 4}, {500, 2}, {1000, 1}}) {
        p.polling = pair.first;
        auto bytes = pollingPacket(p);
        check(bytes[3] == pair.second && (bytes[3] ^ bytes[4]) == 255);
    }
    check(hex(lightPacket(p)) == "05 0f 01 70 03 a8 00 00 ff 01 04 02 1f 00 00");
    auto buttons = buttonsPacket(p);
    check(buttons.size() == 59 && buttons[3] == 2 && buttons[54] == 9 && buttons[58] == 52);
    check(dpiIndex(10000) == 200 && dpiIndex(10100) == 201 && dpiIndex(24000) == 340);
    reject([] {dpiIndex(10050);});
    reject([] {dpiIndex(-1);});
    auto text = serialize(p);
    check(serialize(deserialize(text)) == text);
    reject([&] {deserialize(text + "active 1\n");});
    reject([&] {deserialize(text + "unknown 1\n");});
    reject([] {deserialize("ATLAS-WINDOWS-PROFILE 1\n");});
    reject([&] {auto bad = p; bad.dpi[0] = 0; validate(bad);});
    reject([&] {auto bad = p; bad.buttons.fill(0); validate(bad);});
    reject([&] {auto bad = p; bad.buttons[1] = 17; validate(bad);});
    reject([&] {auto bad = p; bad.active = 7; validate(bad);});
    return count;
}
}
