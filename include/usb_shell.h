#ifndef USB_SHELL_H
#define USB_SHELL_H

#include <stdint.h>
#include <stddef.h>

/* Dusuk seviye USB CDC/Serial koprusu (polling veya IRQ ring-buffer ile saglanir) */
int  usb_rx_byte(uint8_t *out, uint32_t timeout_ms);
void usb_tx_buf(const void *data, size_t len);

/* FreeRTOS gorevi olarak baslatilir */
void vTaskUsbShell(void *pvParameters);

#endif /* USB_SHELL_H */
