#ifndef USB_MOUSE_H
#define USB_MOUSE_H

#include "mouse_logic.h"

bool usb_mouse_init(void);
bool usb_mouse_connected(void);
bool usb_mouse_send(MouseReport report);

#endif
