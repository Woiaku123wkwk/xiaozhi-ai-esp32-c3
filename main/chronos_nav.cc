#include "chronos_nav.h"
#include "esp_log.h"

static const char* TAG = "CHRONOS_NAV";
static ChronosNavData g_nav_data = {};

void chronos_nav_init(const char* device_name) {
    (void)device_name;
    ESP_LOGI(TAG, "Chronos BLE dinonaktifkan untuk menghemat RAM & mempercepat Xiaozhi AI");
}

ChronosNavData chronos_nav_get_data(void) {
    return g_nav_data;
}
