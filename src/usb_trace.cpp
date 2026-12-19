//--------------------------------------------------------
// USB tracing
//
// Traces what the host (DaVinci Resolve) does on USB beyond the HID
// get/set report requests, which are already traced in main.cpp:
// - USB bus events (mount, unmount, suspend, resume), to see the device
//   being reset or re-enumerated, e.g. during a firmware update;
// - data received on the vendor interface OUT endpoint.
//
// These are TinyUSB weak callbacks: defining them changes nothing to the
// USB behaviour, they only log.
//--------------------------------------------------------
#include <Adafruit_TinyUSB.h>
#include "debug.h"

extern "C" {

void tud_mount_cb(void)
{
  DBG_INFO(USB, "Mounted (configured by host)\n");
}

void tud_umount_cb(void)
{
  DBG_INFO(USB, "Unmounted\n");
}

void tud_suspend_cb(bool remote_wakeup_en)
{
  DBG_INFO(USB, "Suspended (remote wakeup %s)\n", remote_wakeup_en ? "enabled" : "disabled");
}

void tud_resume_cb(void)
{
  DBG_INFO(USB, "Resumed\n");
}

// Vendor-type control requests are handled (and traced) by
// tud_vendor_control_xfer_cb() in DavinciResolve_USBD_Vendor.cpp.

// Invoked when data is received on the vendor interface OUT endpoint.
void tud_vendor_rx_cb(uint8_t itf)
{
  uint8_t buf[64];
  uint32_t count;
  while((count = tud_vendor_n_read(itf, buf, sizeof(buf))) > 0)
  {
    DBG_TRACE(USB_VND, "itf%u OUT (%lu):", itf, (unsigned long)count);
    for(uint32_t t=0; t<count; ++t) DBG_MORE(TRACE, USB_VND, " %02X", buf[t]);
    DBG_MORE(TRACE, USB_VND, "\n");
  }
}

}
