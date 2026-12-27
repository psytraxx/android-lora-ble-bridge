#include "common/MessageBuffer.h"
#include <nvs.h>
#include <nvs_flash.h>

static constexpr const char *KEY = "messages";
static nvs_handle_t handle = 0;

bool BufferStorage::begin()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    return err == ESP_OK && nvs_open("msg_buffer", NVS_READWRITE, &handle) == ESP_OK;
}

size_t BufferStorage::load(uint8_t *data, size_t maxLen)
{
    size_t len = maxLen;
    return nvs_get_blob(handle, KEY, data, &len) == ESP_OK ? len : 0;
}

bool BufferStorage::save(const uint8_t *data, size_t len)
{
    const esp_err_t err = len > 0 ? nvs_set_blob(handle, KEY, data, len) : nvs_erase_key(handle, KEY);
    return (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(handle) == ESP_OK;
}
