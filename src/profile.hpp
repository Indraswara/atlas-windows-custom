#pragma once
#include "protocol.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>

namespace atlas {
inline std::string serialize(const Profile& p) {
    validate(p);
    std::ostringstream out;
    out << "ATLAS-WINDOWS-PROFILE 1\n";
    out << "active " << p.active << "\nangle " << p.angle << "\nripple " << p.ripple << '\n';
    out << "polling " << p.polling << "\nlightMode " << p.lightMode << "\nbrightness " << p.brightness;
    out << "\nspeed " << p.speed << "\nlightParameter " << p.lightParameter << "\nlightExtra " << p.lightExtra;
    out << "\nlightLevel " << p.lightLevel << "\nlightColor " << p.lightColor << '\n';
    for (size_t i = 0; i < 8; ++i) {
        out << "dpi" << i << ' ' << p.dpi[i] << "\nenabled" << i << ' ' << p.enabled[i];
        out << "\ncolor" << i << ' ' << p.colors[i] << '\n';
    }
    for (size_t i = 0; i < 18; ++i) out << "button" << i << ' ' << p.buttons[i] << '\n';
    return out.str();
}
inline Profile deserialize(const std::string& text) {
    if (text.size() > 65536) throw std::runtime_error("Profile is too large.");
    std::istringstream in(text);
    std::string header;
    std::getline(in, header);
    if (!header.empty() && header.back() == '\r') header.pop_back();
    if (header != "ATLAS-WINDOWS-PROFILE 1") throw std::runtime_error("Unsupported profile format.");
    std::map<std::string, int> values;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        std::string key, extra;
        int value;
        if (line == "" || line == "\r") continue;
        if (!(row >> key >> value) || (row >> extra) || !values.emplace(key, value).second)
            throw std::runtime_error("Malformed or duplicate profile field.");
    }
    auto get = [&](const std::string& key) {
        auto entry = values.find(key);
        if (entry == values.end()) throw std::runtime_error("Missing profile field: " + key);
        int value = entry->second; values.erase(entry); return value;
    };
    auto boolean = [&](const std::string& key) {
        int value = get(key);
        if (value != 0 && value != 1) throw std::runtime_error("Boolean field must be 0 or 1.");
        return value != 0;
    };
    Profile p;
    p.active = get("active"); p.angle = boolean("angle"); p.ripple = boolean("ripple");
    p.polling = get("polling"); p.lightMode = get("lightMode"); p.brightness = get("brightness");
    p.speed = get("speed"); p.lightParameter = get("lightParameter"); p.lightExtra = get("lightExtra");
    p.lightLevel = get("lightLevel"); p.lightColor = static_cast<uint32_t>(get("lightColor"));
    for (size_t i = 0; i < 8; ++i) {
        auto suffix = std::to_string(i);
        p.dpi[i] = get("dpi" + suffix); p.enabled[i] = boolean("enabled" + suffix);
        p.colors[i] = static_cast<uint32_t>(get("color" + suffix));
    }
    for (size_t i = 0; i < 18; ++i) p.buttons[i] = get("button" + std::to_string(i));
    if (!values.empty()) throw std::runtime_error("Unknown profile fields.");
    validate(p);
    return p;
}
inline Profile loadProfile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("Cannot open profile.");
    std::string text(65537, '\0');
    stream.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(stream.gcount()));
    if (stream.bad()) throw std::runtime_error("Failed reading profile.");
    return deserialize(text);
}
}
