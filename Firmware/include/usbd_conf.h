#ifndef USBD_CONF_H
#define USBD_CONF_H

#include <stddef.h>
#include <string.h>
#include "stm32h7xx_hal.h"

#define USBD_MAX_NUM_INTERFACES 1U
#define USBD_MAX_NUM_CONFIGURATION 1U
#define USBD_MAX_STR_DESC_SIZ 96U
#define USBD_SELF_POWERED 0U
#define USBD_MAX_POWER 0x64U
#define USBD_DEBUG_LEVEL 0U
#define USBD_LPM_ENABLED 0U
#define USBD_SUPPORT_USER_STRING_DESC 0U
#define USBD_malloc usb_class_alloc
#define USBD_free usb_class_free
#define USBD_memset memset
#define USBD_memcpy memcpy
#define USBD_Delay HAL_Delay

void *usb_class_alloc(size_t bytes);
void usb_class_free(void *memory);

#endif
