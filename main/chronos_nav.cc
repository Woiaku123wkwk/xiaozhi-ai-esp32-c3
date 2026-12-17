#include "chronos_nav.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include <cstring>

static const char* TAG = "CHRONOS_NAV";
static ChronosNavData g_nav_data;

void chronos_nav_init(const char* device_name) {
    ESP_LOGI(TAG, "Inisialisasi modul Chronos BLE: %s", device_name);
    g_nav_data.connected = false;
    g_nav_data.active = false;
    g_nav_data.hasIcon = false;
    g_nav_data.distance = "0 m";
    g_nav_data.eta = "--:--";
    g_nav_data.directions = "Menunggu GPS...";
    g_nav_data.title = "ESP32-Nav";
    std::memset(g_nav_data.icon, 0, sizeof(g_nav_data.icon));
}

ChronosNavData chronos_nav_get_data() {
    return g_nav_data;
}
