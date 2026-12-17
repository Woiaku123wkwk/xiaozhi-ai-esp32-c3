#include <esp_log.h>
#include <esp_err.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <driver/gpio.h>
#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "application.h"
#include "system_info.h"
#include "chronos_nav.h"

#define TAG "main"

// Task terpisah untuk menyalakan BLE 30 detik setelah AI & Wi-Fi siap
static void delayed_ble_init_task(void* arg) {
    vTaskDelay(pdMS_TO_TICKS(30000));
    chronos_nav_init("ESP32-Nav");
    vTaskDelete(NULL);
}

extern "C" void app_main(void)
{
    // Initialize NVS flash for WiFi configuration
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "Erasing NVS flash to fix corruption");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize and run the application
    auto& app = Application::GetInstance();
    app.Initialize();

    // Jalankan BLE di background dengan jeda 30 detik dan stack hemat RAM (2048)
    xTaskCreate(delayed_ble_init_task, "ble_init", 2048, NULL, 1, NULL);

    app.Run(); // This function runs the main event loop and never returns
}
