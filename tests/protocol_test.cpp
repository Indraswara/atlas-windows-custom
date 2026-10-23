#include "selftest.hpp"
#include <iostream>
int main() {
    try { std::cout << "PASS: " << atlas::selfTest() << " protocol/profile assertions\n"; return 0; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
