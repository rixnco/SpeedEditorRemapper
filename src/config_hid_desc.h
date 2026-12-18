#ifndef __CONFIG_HID_DESC_H__
#define __CONFIG_HID_DESC_H__

//--------------------------------------------------------
// Report IDs and descriptor of the HID interface carrying
// the remapped keyboard and the configuration channel.
//
// The keyboard interface holds these top-level collections:
//   - the keyboard itself, report ID 1 (report ID omitted in
//     boot protocol);
//   - a mouse, report ID 2: 5 buttons, X, Y, wheel, AC Pan
//     (TinyUSB's hid_mouse_report_t);
//   - consumer control (media keys), report ID 3: two 16-bit
//     consumer usages pressed at once;
//   - "config", vendor page 0xFF00 usage 0x30: 32-byte feature
//     report, ID 100, same packet format as hid-remapper;
//   - "monitor", vendor page 0xFF00 usage 0x31: 63-byte input
//     report, ID 101 (declared, not used yet).
//
// The layout of the config/monitor collections follows
// hid-remapper's config_report_descriptor, with usages 0x30/0x31
// instead of 0x20/0x21 so that the original hid-remapper tools do
// not pick this device up by mistake.
//--------------------------------------------------------

#define REPORT_ID_KEYBOARD    1
#define REPORT_ID_MOUSE       2
#define REPORT_ID_CONSUMER    3
#define REPORT_ID_CONFIG      100
#define REPORT_ID_MONITOR     101

#define CONFIG_SIZE           32
#define MONITOR_SIZE          63

#define CONFIG_USAGE_PAGE     0xFF00
#define CONFIG_USAGE          0x30
#define MONITOR_USAGE         0x31


#define TUD_HID_REPORT_DESC_CONFIG_MONITOR() \
    0x06, 0x00, 0xFF,         /* Usage Page (Vendor Defined 0xFF00)                    */ \
    0x09, CONFIG_USAGE,       /* Usage (0x30)                                          */ \
    0xA1, 0x01,               /* Collection (Application)                              */ \
    0x09, CONFIG_USAGE,       /*   Usage (0x30)                                        */ \
    0x85, REPORT_ID_CONFIG,   /*   Report ID (100)                                     */ \
    0x15, 0x00,               /*   Logical Minimum (0)                                 */ \
    0x26, 0xFF, 0x00,         /*   Logical Maximum (255)                               */ \
    0x75, 0x08,               /*   Report Size (8)                                     */ \
    0x95, CONFIG_SIZE,        /*   Report Count (32)                                   */ \
    0xB1, 0x02,               /*   Feature (Data,Var,Abs)                              */ \
    0xC0,                     /* End Collection                                        */ \
    0x09, MONITOR_USAGE,      /* Usage (0x31)                                          */ \
    0xA1, 0x01,               /* Collection (Application)                              */ \
    0x09, MONITOR_USAGE,      /*   Usage (0x31)                                        */ \
    0x85, REPORT_ID_MONITOR,  /*   Report ID (101)                                     */ \
    0x15, 0x00,               /*   Logical Minimum (0)                                 */ \
    0x26, 0xFF, 0x00,         /*   Logical Maximum (255)                               */ \
    0x75, 0x08,               /*   Report Size (8)                                     */ \
    0x95, MONITOR_SIZE,       /*   Report Count (63)                                   */ \
    0x81, 0x02,               /*   Input (Data,Var,Abs)                                */ \
    0xC0                      /* End Collection                                        */


// Consumer control, array of two 16-bit usages (0 = none).
#define TUD_HID_REPORT_DESC_CONSUMER_2KEYS() \
    0x05, 0x0C,               /* Usage Page (Consumer)                                 */ \
    0x09, 0x01,               /* Usage (Consumer Control)                              */ \
    0xA1, 0x01,               /* Collection (Application)                              */ \
    0x85, REPORT_ID_CONSUMER, /*   Report ID (3)                                       */ \
    0x15, 0x00,               /*   Logical Minimum (0)                                 */ \
    0x26, 0xFF, 0x03,         /*   Logical Maximum (0x3FF)                             */ \
    0x19, 0x00,               /*   Usage Minimum (0)                                   */ \
    0x2A, 0xFF, 0x03,         /*   Usage Maximum (0x3FF)                               */ \
    0x75, 0x10,               /*   Report Size (16)                                    */ \
    0x95, 0x02,               /*   Report Count (2)                                    */ \
    0x81, 0x00,               /*   Input (Data,Array,Abs)                              */ \
    0xC0                      /* End Collection                                        */


#endif
