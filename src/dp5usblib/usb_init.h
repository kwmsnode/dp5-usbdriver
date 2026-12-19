#ifndef DP5USBLIB_USB_INIT_H
#define DP5USBLIB_USB_INIT_H
#include <stdint.h>
#define USB_INIT_MODE_NORMAL 0u
#define USB_INIT_MODE_PRESERVE_OS 1u
extern uint32_t cpg_before[25];
extern uint32_t cpg_after[25];
uint8_t usb_init(uint8_t preserve_os_state);
#endif
