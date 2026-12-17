#include "chronos_nav.h"
#include "esp_log.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include <cstring>

static const char* TAG = "CHRONOS_NAV";
static ChronosNavData g_nav_data;
static uint8_t g_own_addr_type;
static uint16_t g_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t g_tx_val_handle;
static const char* g_device_name = "ESP32-Nav";

// UUID standar Nordic UART Service (NUS) yang digunakan ChronosESP32
static const ble_uuid128_t g_nus_svc_uuid = BLE_UUID128_INIT(
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
    0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e
);

// RX Characteristic (HP -> ESP32)
static const ble_uuid128_t g_nus_rx_uuid = BLE_UUID128_INIT(
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
    0x93, 0xf3, 0xa3, 0xb5, 0x02, 0x00, 0x40, 0x6e
);

// TX Characteristic (ESP32 -> HP)
static const ble_uuid128_t g_nus_tx_uuid = BLE_UUID128_INIT(
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
    0x93, 0xf3, 0xa3, 0xb5, 0x03, 0x00, 0x40, 0x6e
);

static void ble_app_advertise(void);

static int gatt_svr_chr_access(uint16_t conn_handle, uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
        uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
        if (len > 0) {
            uint8_t buf[256];
            uint16_t copy_len = (len > sizeof(buf)) ? sizeof(buf) : len;
            ble_hs_mbuf_to_flat(ctxt->om, buf, copy_len, NULL);
            ESP_LOGI(TAG, "Data Chronos diterima (%d byte), header: 0x%02X", copy_len, buf[0]);

            // Parsing dasar paket navigasi Chronos
            g_nav_data.active = true;
            if (buf[0] == 0xAB && copy_len > 6) {
                // Tandai ada paket navigasi aktif dari aplikasi Chronos
                ESP_LOGI(TAG, "Paket navigasi Chronos terdeteksi");
            }
        }
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def gatt_svr_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &g_nus_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &g_nus_rx_uuid.u,
                .access_cb = gatt_svr_chr_access,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
            },
            {
                .uuid = &g_nus_tx_uuid.u,
                .access_cb = gatt_svr_chr_access,
                .flags = BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &g_tx_val_handle,
            },
            { 0 }
        },
    },
    { 0 }
};

static int ble_gap_event(struct ble_gap_event *event, void *arg) {
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                g_conn_handle = event->connect.conn_handle;
                g_nav_data.connected = true;
                ESP_LOGI(TAG, "Terhubung ke HP via BLE (Chronos)");
            } else {
                ble_app_advertise();
            }
            break;
        case BLE_GAP_EVENT_DISCONNECT:
            g_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            g_nav_data.connected = false;
            g_nav_data.active = false;
            ESP_LOGI(TAG, "Koneksi BLE terputus, memulai ulang advertising...");
            ble_app_advertise();
            break;
        case BLE_GAP_EVENT_ADV_COMPLETE:
            ble_app_advertise();
            break;
    }
    return 0;
}

static void ble_app_advertise(void) {
    struct ble_gap_adv_params adv_params;
    struct ble_hs_adv_fields fields;
    std::memset(&fields, 0, sizeof(fields));

    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (uint8_t *)g_device_name;
    fields.name_len = strlen(g_device_name);
    fields.name_is_complete = 1;

    ble_gap_adv_set_fields(&fields);

    std::memset(&adv_params, 0, sizeof(adv_params));
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    ble_gap_adv_start(g_own_addr_type, NULL, BLE_HS_FOREVER, &adv_params, ble_gap_event, NULL);
    ESP_LOGI(TAG, "Advertising BLE aktif sebagai: %s", g_device_name);
}

static void ble_on_sync(void) {
    ble_hs_id_infer_auto(0, &g_own_addr_type);
    ble_app_advertise();
}

static void host_task(void *param) {
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void chronos_nav_init(const char* device_name) {
    if (device_name != nullptr) {
        g_device_name = device_name;
    }
    g_nav_data.connected = false;
    g_nav_data.active = false;
    g_nav_data.hasIcon = false;
    g_nav_data.distance = "0 m";
    g_nav_data.eta = "--:--";
    g_nav_data.directions = "Menunggu GPS...";
    g_nav_data.title = g_device_name;
    std::memset(g_nav_data.icon, 0, sizeof(g_nav_data.icon));

    ESP_LOGI(TAG, "Memulai NimBLE GATT Server: %s", g_device_name);
    nimble_port_init();
    ble_svc_gap_device_name_set(g_device_name);
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_gatts_count_cfg(gatt_svr_svcs);
    ble_gatts_add_svcs(gatt_svr_svcs);

    ble_hs_cfg.sync_cb = ble_on_sync;
    nimble_port_freertos_init(host_task);
}

ChronosNavData chronos_nav_get_data() {
    return g_nav_data;
}
