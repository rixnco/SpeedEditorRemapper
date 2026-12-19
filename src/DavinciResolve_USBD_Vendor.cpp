#include "DavinciResolve_USBD_Vendor.h"
#include "device/usbd_pvt.h"
#include "class/dfu/dfu.h"
#include "debug.h"

//-----------------------------------------------------------
// Descriptors (copied from a genuine Speed Editor)
//-----------------------------------------------------------

#define SED_IAD_STRING_INDEX      2       // product string

#define SED_DFU_ATTRIBUTES        0x01    // bitCanDnload
#define SED_DFU_DETACH_TIMEOUT    1000    // ms
#define SED_DFU_TRANSFER_SIZE     512
#define SED_DFU_VERSION           0x0101

#define SED_DESC_LEN (8 + 9 + 10 + 9 + 9)

#define TUD_SED_PRIVATE_DESCRIPTOR(_itf) \
  /* Interface Association */ \
  8, TUSB_DESC_INTERFACE_ASSOCIATION, _itf, 2, TUSB_CLASS_VENDOR_SPECIFIC, 0x03, 0x00, SED_IAD_STRING_INDEX, \
  /* Vendor interface, no endpoint */ \
  9, TUSB_DESC_INTERFACE, _itf, 0, 0, TUSB_CLASS_VENDOR_SPECIFIC, 0x03, 0x00, 0, \
  /* Class specific descriptor (content unknown, copied as is) */ \
  10, TUSB_DESC_FUNCTIONAL, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
  /* DFU runtime interface */ \
  9, TUSB_DESC_INTERFACE, (uint8_t)((_itf)+1), 0, 0, TUD_DFU_APP_CLASS, TUD_DFU_APP_SUBCLASS, DFU_PROTOCOL_RT, 0, \
  /* DFU functional descriptor */ \
  9, TUSB_DESC_FUNCTIONAL, SED_DFU_ATTRIBUTES, U16_TO_U8S_LE(SED_DFU_DETACH_TIMEOUT), U16_TO_U8S_LE(SED_DFU_TRANSFER_SIZE), U16_TO_U8S_LE(SED_DFU_VERSION)

//-----------------------------------------------------------
// DavinciResolve_USBD_Vendor class definition
//-----------------------------------------------------------

uint8_t DavinciResolve_USBD_Vendor::_instance_count = 0;

void DavinciResolve_USBD_Vendor::begin() {
  // already called begin()
  if (isValid()) {
    return;
  }

  // too many instances
  if (!(_instance_count < 1)) {
    return;
  }

  _instance = _instance_count++;
  // No string descriptor: the original interfaces have iInterface = 0.
  TinyUSBDevice.addInterface(*this);
}

uint16_t DavinciResolve_USBD_Vendor::getInterfaceDescriptor(uint8_t itfnum, uint8_t *buf, uint16_t bufsize)
{
  uint8_t desc[] = { TUD_SED_PRIVATE_DESCRIPTOR(itfnum) };
  static_assert(sizeof(desc) == SED_DESC_LEN, "Bad Speed Editor private descriptor length");
  uint16_t const len = sizeof(desc);

  if (!buf) {
    return len;
  }
  if (bufsize < len) {
    return 0;
  }

  memcpy(buf, desc, len);
  return len;
}

//-----------------------------------------------------------
// Application class driver for the vendor + DFU runtime interfaces
//-----------------------------------------------------------

// DFU class requests
enum {
  DFU_REQ_DETACH    = 0,
  DFU_REQ_DNLOAD    = 1,
  DFU_REQ_UPLOAD    = 2,
  DFU_REQ_GETSTATUS = 3,
  DFU_REQ_CLRSTATUS = 4,
  DFU_REQ_GETSTATE  = 5,
  DFU_REQ_ABORT     = 6,
};

static const char* const dfu_req_names[] = {
  "DETACH", "DNLOAD", "UPLOAD", "GETSTATUS", "CLRSTATUS", "GETSTATE", "ABORT"
};

static uint8_t _sed_itf_vendor = 0xFF;
static uint8_t _sed_itf_dfu    = 0xFF;

//-----------------------------------------------------------
// Vendor interface protocol, as observed between DaVinci Resolve and a
// genuine Speed Editor (USB capture):
//
//   A1 00 wValue=0 wLength=1   -> 00            polled every ~second
//   A1 01 wValue=0 wLength=2   -> <handle LE16> new handle, incremented
//                                                at each call (04, 05, 06...)
//   21 02 wValue=<handle> data=<key>            select a property
//   A1 03 wValue=<handle> wLength=255 -> <value>
//   C0 08 (vendor, device) wLength=2 -> <level> <charging>   battery,
//                              polled every ~second (62 01 = 98 %, charging)
//
// Keys seen (USB capture):
//   "DeviceName" -> "DaVinci Keyboard"
//   "BuildId"    -> "b13612e5"   (if missing, Resolve starts a firmware
//                                 update: DFU GETSTATUS + DETACH)
//
// The meaning of request 00 is unknown: the captured answer is replayed.
//-----------------------------------------------------------

#define SED_REQ_STATUS        0x00
#define SED_REQ_NEW_HANDLE    0x01
#define SED_REQ_SET_KEY       0x02
#define SED_REQ_GET_VALUE     0x03
#define SED_VENDOR_REQ_BATTERY 0x08

typedef struct {
  const char* key;
  const char* value;
} sed_property_t;

// Firmware build of the Speed Editor: the one it reports over BLE, see
// sed_set_build_id(), else the one of the device the captures come from.
// Must match what DaVinci Resolve expects, otherwise it offers a firmware
// update.
#define SED_DEFAULT_BUILD_ID   0xb13612e5
#define SED_FIRST_HANDLE       0x0004   // first value seen on a genuine device
static char _sed_build_id[8+1] = "b13612e5";

static const sed_property_t sed_properties[] = {
  { "DeviceName", "DaVinci Keyboard" },
  { "BuildId",    _sed_build_id },
};

#define SED_KEY_MAX 64
static char _sed_key[SED_KEY_MAX+1];
static uint16_t _sed_next_handle = SED_FIRST_HANDLE;
static uint8_t _sed_key_buf[SED_KEY_MAX];

static volatile uint8_t _sed_batt_level    = 100;
static volatile uint8_t _sed_batt_charging = 0;

void sed_set_build_id(uint32_t build)
{
  snprintf(_sed_build_id, sizeof(_sed_build_id), "%08lx", (unsigned long) build);
}

void sed_reset(void)
{
  sed_set_build_id(SED_DEFAULT_BUILD_ID);
  sed_set_battery(0, 100);
  _sed_next_handle = SED_FIRST_HANDLE;
  _sed_key[0] = 0;
}

void sed_set_battery(uint8_t charging, uint8_t level)
{
  _sed_batt_charging = charging;
  _sed_batt_level    = level;
}

static void sed_trace_request(const char* who, tusb_control_request_t const *request)
{
  static const char* const types[] = { "STD", "CLASS", "VENDOR", "?" };
  DBG_DEBUG(USB, "%s %s %s: bmRequestType=%02X bRequest=%02X wValue=%04X wIndex=%04X wLength=%u\n",
             who,
             request->bmRequestType_bit.direction ? "IN " : "OUT",
             types[request->bmRequestType_bit.type & 3],
             request->bmRequestType, request->bRequest,
             request->wValue, request->wIndex, request->wLength);
}

static void sed_driver_init(void)
{
}

static void sed_driver_reset(uint8_t rhport)
{
  (void) rhport;
  _sed_itf_vendor = _sed_itf_dfu = 0xFF;
}

// Claims the vendor interface FF/03/00 and the DFU runtime interface that
// follows it (they are grouped by the IAD, so the stack binds both
// interface numbers to this driver).
static uint16_t sed_driver_open(uint8_t rhport, tusb_desc_interface_t const *desc_itf, uint16_t max_len)
{
  (void) rhport;
  TU_VERIFY(desc_itf->bInterfaceClass    == TUSB_CLASS_VENDOR_SPECIFIC &&
            desc_itf->bInterfaceSubClass == 0x03 &&
            desc_itf->bInterfaceProtocol == 0x00 &&
            desc_itf->bNumEndpoints      == 0, 0);

  uint8_t const *p_desc   = (uint8_t const*) desc_itf;
  uint8_t const *desc_end = p_desc + max_len;

  // Vendor interface + its class specific descriptor(s)
  p_desc = tu_desc_next(p_desc);
  while (p_desc < desc_end && tu_desc_type(p_desc) != TUSB_DESC_INTERFACE) p_desc = tu_desc_next(p_desc);

  // DFU runtime interface + functional descriptor
  TU_VERIFY(p_desc < desc_end, 0);
  tusb_desc_interface_t const *dfu_itf = (tusb_desc_interface_t const*) p_desc;
  TU_VERIFY(dfu_itf->bInterfaceClass    == TUD_DFU_APP_CLASS &&
            dfu_itf->bInterfaceSubClass == TUD_DFU_APP_SUBCLASS &&
            dfu_itf->bInterfaceProtocol == DFU_PROTOCOL_RT, 0);
  p_desc = tu_desc_next(p_desc);
  while (p_desc < desc_end && tu_desc_type(p_desc) != TUSB_DESC_INTERFACE &&
         tu_desc_type(p_desc) != TUSB_DESC_INTERFACE_ASSOCIATION) p_desc = tu_desc_next(p_desc);

  _sed_itf_vendor = desc_itf->bInterfaceNumber;
  _sed_itf_dfu    = dfu_itf->bInterfaceNumber;
  DBG_DEBUG(USB, "Speed Editor private function opened: vendor itf %u, DFU itf %u\n", _sed_itf_vendor, _sed_itf_dfu);

  return (uint16_t)(p_desc - (uint8_t const*) desc_itf);
}

static bool sed_dfu_request(uint8_t rhport, tusb_control_request_t const *request)
{
  const char* name = request->bRequest < TU_ARRAY_SIZE(dfu_req_names) ? dfu_req_names[request->bRequest] : "?";
  DBG_DEBUG(USB_DFU, "%s (wValue=%04X wLength=%u)\n", name, request->wValue, request->wLength);

  switch (request->bRequest)
  {
    case DFU_REQ_DETACH:
      // wValue = timeout (ms) before the host resets the bus.
      // A genuine Speed Editor would now reboot into its DFU bootloader.
      // We only acknowledge, to see what the host does next.
      DBG_DEBUG(USB_DFU, "Detach requested, timeout %u ms - acknowledged, NOT rebooting\n", request->wValue);
      return tud_control_status(rhport, request);

    case DFU_REQ_GETSTATUS:
    {
      // bStatus=OK, bwPollTimeout=0, bState=appIDLE, iString=0
      static uint8_t status[6] = { 0, 0, 0, 0, 0, 0 };
      return tud_control_xfer(rhport, request, status, sizeof(status));
    }

    case DFU_REQ_GETSTATE:
    {
      static uint8_t state = 0; // appIDLE
      return tud_control_xfer(rhport, request, &state, 1);
    }

    default:
      // DNLOAD/UPLOAD/CLRSTATUS/ABORT are not valid in runtime mode.
      DBG_DEBUG(USB_DFU, "%s not supported in runtime mode - STALL\n", name);
      return false;
  }
}

static bool sed_vendor_class_request(uint8_t rhport, uint8_t stage, tusb_control_request_t const *request)
{
  switch (request->bRequest)
  {
    case SED_REQ_STATUS:
    {
      if (stage != CONTROL_STAGE_SETUP) return true;
      static uint8_t status = 0x00;
      return tud_control_xfer(rhport, request, &status, 1);
    }

    case SED_REQ_NEW_HANDLE:
    {
      if (stage != CONTROL_STAGE_SETUP) return true;
      static uint8_t handle[2];
      handle[0] = tu_u16_low(_sed_next_handle);
      handle[1] = tu_u16_high(_sed_next_handle);
      DBG_DEBUG(USB_VND, "NEW_HANDLE -> %04X\n", _sed_next_handle);
      ++_sed_next_handle;
      return tud_control_xfer(rhport, request, handle, sizeof(handle));
    }

    case SED_REQ_SET_KEY:
      if (stage == CONTROL_STAGE_SETUP)
      {
        TU_VERIFY(request->wLength <= SED_KEY_MAX);
        return tud_control_xfer(rhport, request, _sed_key_buf, request->wLength);
      }
      if (stage == CONTROL_STAGE_DATA)
      {
        memcpy(_sed_key, _sed_key_buf, request->wLength);
        _sed_key[request->wLength] = 0;
        DBG_DEBUG(USB_VND, "SET_KEY wValue=%04X '%s'\n", request->wValue, _sed_key);
      }
      return true;

    case SED_REQ_GET_VALUE:
    {
      if (stage != CONTROL_STAGE_SETUP) return true;
      for (size_t t=0; t<TU_ARRAY_SIZE(sed_properties); ++t)
      {
        if (strcmp(_sed_key, sed_properties[t].key) == 0)
        {
          const char* value = sed_properties[t].value;
          DBG_DEBUG(USB_VND, "GET_VALUE wValue=%04X '%s' -> '%s'\n", request->wValue, _sed_key, value);
          return tud_control_xfer(rhport, request, (void*) value, (uint16_t) strlen(value));
        }
      }
      DBG_DEBUG(USB_VND, "GET_VALUE wValue=%04X unknown key '%s' - STALL\n", request->wValue, _sed_key);
      return false;
    }

    default:
      if (stage != CONTROL_STAGE_SETUP) return true;
      sed_trace_request("Vendor itf", request);
      DBG_DEBUG(USB, "  -> unknown request - STALL\n");
      return false;
  }
}

static bool sed_driver_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const *request)
{
  uint8_t const itf = tu_u16_low(request->wIndex);

  if (itf == _sed_itf_vendor && request->bmRequestType_bit.type == TUSB_REQ_TYPE_CLASS)
  {
    return sed_vendor_class_request(rhport, stage, request);
  }

  if (stage != CONTROL_STAGE_SETUP) return true;

  if (request->bmRequestType_bit.recipient == TUSB_REQ_RCPT_INTERFACE &&
      request->bmRequestType_bit.type      == TUSB_REQ_TYPE_STANDARD &&
      request->bRequest                    == TUSB_REQ_SET_INTERFACE)
  {
    DBG_DEBUG(USB, "SET_INTERFACE itf %u alt %u\n", itf, request->wValue);
    return tud_control_status(rhport, request);
  }

  if (itf == _sed_itf_dfu && request->bmRequestType_bit.type == TUSB_REQ_TYPE_CLASS)
  {
    return sed_dfu_request(rhport, request);
  }

  sed_trace_request(itf == _sed_itf_dfu ? "DFU itf" : "Vendor itf", request);
  DBG_DEBUG(USB, "  -> not handled - STALL\n");
  return false;
}

static bool sed_driver_xfer_cb(uint8_t rhport, uint8_t ep_addr, xfer_result_t result, uint32_t xferred_bytes)
{
  // No endpoint on these interfaces.
  (void) rhport; (void) ep_addr; (void) result; (void) xferred_bytes;
  return true;
}

static usbd_class_driver_t const _sed_driver =
{
#if CFG_TUSB_DEBUG >= 2
  .name             = "SED-PRIVATE",
#endif
  .init             = sed_driver_init,
  .reset            = sed_driver_reset,
  .open             = sed_driver_open,
  .control_xfer_cb  = sed_driver_control_xfer_cb,
  .xfer_cb          = sed_driver_xfer_cb,
  .sof              = NULL
};

extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* driver_count)
{
  *driver_count = 1;
  return &_sed_driver;
}


//-----------------------------------------------------------
// Vendor-type control requests (any recipient)
//-----------------------------------------------------------
extern "C" bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const *request)
{
  if (stage != CONTROL_STAGE_SETUP) return true;

  if (request->bmRequestType == 0xC0 && request->bRequest == SED_VENDOR_REQ_BATTERY)
  {
    static uint8_t batt[2];
    batt[0] = _sed_batt_level;
    batt[1] = _sed_batt_charging;
    return tud_control_xfer(rhport, request, batt, sizeof(batt));
  }

  sed_trace_request("Vendor", request);
  DBG_DEBUG(USB, "  -> unknown request - STALL\n");
  return false;
}
