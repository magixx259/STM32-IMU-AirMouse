#include "usbd_core.h"
#include "usbd_ctlreq.h"

/* ST HID example identifier for this local prototype. */
static uint8_t device[] = {
    18, USB_DESC_TYPE_DEVICE, 0x00, 0x02,
    0, 0, 0, 64,
    0x83, 0x04, 0x10, 0x57,
    0x00, 0x01, USBD_IDX_MFC_STR, USBD_IDX_PRODUCT_STR,
    USBD_IDX_SERIAL_STR, 1,
};
static uint8_t language[] = {4, USB_DESC_TYPE_STRING, 0x09, 0x04};
static uint8_t strings[USBD_MAX_STR_DESC_SIZ];
static uint8_t serial_string[2 + 2 * 24];

static uint8_t *device_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    (void)speed;
    *length = sizeof(device);
    return device;
}

static uint8_t *language_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    (void)speed;
    *length = sizeof(language);
    return language;
}

static uint8_t *manufacturer_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    (void)speed;
    USBD_GetString((uint8_t *)"MC02 Prototype", strings, length);
    return strings;
}

static uint8_t *product_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    (void)speed;
    USBD_GetString((uint8_t *)"MC02 USB Air Mouse", strings, length);
    return strings;
}

static uint8_t *serial_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    (void)speed;
    const uint32_t uid[] = {HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2()};
    static const char hex[] = "0123456789ABCDEF";
    serial_string[0] = sizeof(serial_string);
    serial_string[1] = USB_DESC_TYPE_STRING;
    for (unsigned i = 0; i < 24; ++i) {
        serial_string[2U + 2U * i] = (uint8_t)hex[(uid[i / 8U] >> (28U - 4U * (i % 8U))) & 0xFU];
    }
    *length = sizeof(serial_string);
    return serial_string;
}

USBD_DescriptorsTypeDef mouse_descriptors = {
    .GetDeviceDescriptor = device_descriptor,
    .GetLangIDStrDescriptor = language_descriptor,
    .GetManufacturerStrDescriptor = manufacturer_descriptor,
    .GetProductStrDescriptor = product_descriptor,
    .GetSerialStrDescriptor = serial_descriptor,
    .GetConfigurationStrDescriptor = product_descriptor,
    .GetInterfaceStrDescriptor = product_descriptor,
};
