#ifndef CHRONOS_NAV_H
#define CHRONOS_NAV_H

#include <string>
#include <cstdint>

struct ChronosNavData {
    bool active = false;
    bool connected = false;
    bool hasIcon = false;
    std::string distance;
    std::string eta;
    std::string directions;
    std::string title;
    uint8_t icon[288]; // Buffer ikon 48x48 piksel
};

void chronos_nav_init(const char* device_name);
ChronosNavData chronos_nav_get_data();

#endif // CHRONOS_NAV_H
