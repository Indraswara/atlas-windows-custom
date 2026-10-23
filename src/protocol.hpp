#pragma once
#include "tables.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace atlas {
using Packet = std::vector<uint8_t>;
struct Profile {
    std::array<int, 8> dpi = {400, 800, 1600, 3200, 6400, 12000, 0, 0};
    std::array<bool, 8> enabled = {true, true, true, true, true, true, false, false};
    std::array<uint32_t, 8> colors = {0xffff00, 0xff0000, 0x00ff00, 0x0000ff,
                                     0x00ffff, 0xff00ff, 0xff4000, 0xffffff};
    int active = 1;
    bool angle = false, ripple = true;
    int polling = 1000, lightMode = 7, brightness = 8, speed = 6;
    int lightParameter = 10, lightExtra = 1, lightLevel = 4;
    uint32_t lightColor = 0x0000ff;
    std::array<int, 18> buttons = defaultButtons;
};

inline int dpiIndex(int dpi) {
    if (dpi == 0) return 0;
    if (dpi < 50 || dpi > 24000 || dpi % (dpi <= 10000 ? 50 : 100))
        throw std::runtime_error("DPI: 50..10000 in steps of 50; 10100..24000 in steps of 100.");
    return dpi <= 10000 ? dpi / 50 : 200 + (dpi - 10000) / 100;
}
inline const ButtonEncoding& buttonEncoding(int code) {
    for (const auto& row : buttonTable) if (row.code == code) return row;
    throw std::runtime_error("Unknown button assignment.");
}
inline void validate(const Profile& p) {
    if (p.active < 0 || p.active > 7 || !p.enabled[p.active])
        throw std::runtime_error("Active DPI stage must be enabled.");
    if (std::none_of(p.enabled.begin(), p.enabled.end(), [](bool b) {return b;}))
        throw std::runtime_error("Enable at least one DPI stage.");
    for (size_t i = 0; i < 8; ++i) {
        dpiIndex(p.dpi[i]);
        if (p.enabled[i] && p.dpi[i] == 0) throw std::runtime_error("Enabled DPI stages cannot be zero.");
        if (p.colors[i] > 0xffffff) throw std::runtime_error("Invalid RGB color.");
    }
    if (p.polling != 125 && p.polling != 250 && p.polling != 500 && p.polling != 1000)
        throw std::runtime_error("Polling rate must be 125, 250, 500 or 1000 Hz.");
    if (p.lightMode < 0 || p.lightMode > 11 || p.brightness < 1 || p.brightness > 8 ||
        p.speed < 1 || p.speed > 8 || p.lightParameter < 0 || p.lightParameter > 15 ||
        p.lightExtra < 0 || p.lightExtra > 255 || p.lightLevel < 0 || p.lightLevel > 255 ||
        p.lightColor > 0xffffff) throw std::runtime_error("Invalid lighting settings.");
    for (int code : p.buttons) {
        buttonEncoding(code);
        if (code == 16 || code == 17) throw std::runtime_error("Custom shortcuts and macros are not implemented in this Windows build.");
    }
    if (std::find(p.buttons.begin(), p.buttons.end(), 1) == p.buttons.end())
        throw std::runtime_error("Keep at least one button assigned to left click.");
}
inline void putColor(Packet& p, size_t offset, uint32_t color) {
    p.at(offset) = static_cast<uint8_t>(color >> 16);
    p.at(offset + 1) = static_cast<uint8_t>(color >> 8);
    p.at(offset + 2) = static_cast<uint8_t>(color);
}
inline void checksum(Packet& p, size_t offset) {
    unsigned sum = 0;
    for (size_t i = 3; i < offset; ++i) sum += p.at(i);
    p.at(offset) = static_cast<uint8_t>(sum >> 8);
    p.at(offset + 1) = static_cast<uint8_t>(sum);
}
inline Packet dpiPacket(const Profile& p) {
    Packet result(56, 0);
    result[0] = 4; result[1] = 56; result[2] = 1;
    result[3] = p.angle; result[4] = p.ripple;
    for (size_t i = 0; i < 8; ++i) {
        int index = dpiIndex(p.dpi[i]);
        result[5] |= static_cast<uint8_t>(p.enabled[i] ? 1u << i : 0);
        result[6] |= static_cast<uint8_t>(index >= 221 ? 1u << i : 0);
        result[8 + i] = dpiTable.at(static_cast<size_t>(index));
        result[16 + i] = (index >= 201 && index <= 220) || index >= 301;
        putColor(result, 25 + i * 3, p.colors[i]);
    }
    result[7] = result[6]; result[24] = static_cast<uint8_t>(p.active + 1); result[49] = 1;
    checksum(result, 50);
    return result;
}
inline Packet pollingPacket(const Profile& p) {
    uint8_t divisor = p.polling == 125 ? 8 : p.polling == 250 ? 4 : p.polling == 500 ? 2 : 1;
    return {6, 9, 1, divisor, static_cast<uint8_t>(divisor ^ 255), 0, 0, 0, 0};
}
inline Packet lightPacket(const Profile& p) {
    Packet result(15, 0);
    result[0] = 5; result[1] = 15; result[2] = 1;
    result[3] = static_cast<uint8_t>(p.lightMode << 4);
    result[4] = static_cast<uint8_t>((p.lightParameter & 0xf0) | (9 - p.speed));
    result[5] = static_cast<uint8_t>((p.lightParameter << 4) |
                     ((p.lightMode == 1 || p.lightMode == 9) ? p.brightness : 8));
    putColor(result, 6, p.lightColor);
    result[9] = static_cast<uint8_t>(p.lightExtra); result[10] = static_cast<uint8_t>(p.lightLevel);
    checksum(result, 11);
    return result;
}
inline Packet buttonsPacket(const Profile& p) {
    Packet result(59, 0);
    result[0] = 8; result[1] = 59; result[2] = 1;
    for (size_t i = 0; i < 18; ++i) {
        const auto& row = buttonEncoding(p.buttons[i]).bytes;
        std::copy(row.begin(), row.end(), result.begin() + 3 + i * 3);
    }
    checksum(result, 57);
    return result;
}
inline Packet packet(const Profile& p, int section) {
    validate(p);
    switch (section) {
        case 0: return dpiPacket(p);
        case 1: return pollingPacket(p);
        case 2: return lightPacket(p);
        case 3: return buttonsPacket(p);
        default: throw std::runtime_error("Select a feature tab first.");
    }
}
inline std::string hex(const Packet& p) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    for (auto b : p) {
        if (!result.empty()) result += ' ';
        result += digits[b >> 4]; result += digits[b & 15];
    }
    return result;
}
}
