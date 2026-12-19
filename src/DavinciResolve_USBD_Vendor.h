#ifndef __DAVINCIRRESOLVE_USBD_VENDOR__
#define __DAVINCIRRESOLVE_USBD_VENDOR__

#include <Adafruit_TinyUSB.h>

//--------------------------------------------------------
// Speed Editor private function
//
// Reproduces the first two interfaces of the original device, as
// captured on a genuine Speed Editor:
//
//   IAD   first=itf, count=2, class FF/03/00, iFunction=2 (product)
//   itf   vendor FF/03/00, no endpoint
//         + 10-byte class specific descriptor (type 0x21)
//   itf+1 DFU runtime FE/01/01
//         + DFU functional descriptor: bmAttributes=0x01 (can download),
//           wDetachTimeOut=1000 ms, wTransferSize=512, bcdDFU=1.01
//
// Must be the first interface added, so the HID interface that follows
// gets number 2 like on the original device.
//
// Both interfaces are served by an application class driver
// (usbd_app_driver_get_cb) which traces every request. DFU runtime
// requests are answered like a device in appIDLE state; DFU_DETACH is
// acknowledged and traced but the bridge does NOT reboot into a
// bootloader (the Speed Editor firmware cannot be flashed over BLE).
//--------------------------------------------------------
class DavinciResolve_USBD_Vendor : public Adafruit_USBD_Interface
{
public:
  void begin();

  DavinciResolve_USBD_Vendor(void) { _instance = INVALID_INSTANCE; }
  // Get Interface Descriptor
  // Fill the descriptor (if buf is not NULL) and return its length
  virtual uint16_t getInterfaceDescriptor(uint8_t itfnum, uint8_t *buf, uint16_t bufsize);
private:
  enum { INVALID_INSTANCE = 0xffu };
  static uint8_t _instance_count;

  uint8_t _instance;

  bool isValid(void) { return _instance != INVALID_INSTANCE; }
};

// Battery status of the Speed Editor, as received over BLE (HID report 7:
// byte 0 = charging flag, byte 1 = level in %). Returned to the host by the
// vendor request C0/08, like the genuine device does.
void sed_set_battery(uint8_t charging, uint8_t level);

// Firmware build answered to Resolve's "BuildId" request, 8 hexadecimal
// digits. To be called before the USB device is attached.
void sed_set_build_id(uint32_t build);

// Back to the state after power on. To be called with the USB device
// detached.
void sed_reset(void);

#endif // __DAVINCIRRESOLVE_USBD_VENDOR__
