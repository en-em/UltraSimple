#include <iostream>

#include "core/version.hpp"

int main() {
    std::cout << "UltraSimple " << ultrasimple::version_string() << '\n';
    return 0;
}
