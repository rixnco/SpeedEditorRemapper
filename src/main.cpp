#include <Arduino.h>


#include "Adafruit_TinyUSB.h"
#include <bluefruit.h>
#include "HardwareSerial.h"
#include "BLEClientHIDReportCharacteristic.h"

#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>

using namespace Adafruit_LittleFS_Namespace;


#include "config.h"
#include "debug.h"

#include "hid_key.h"
#include "sed_key.h"
#include "sed_hid_desc.h"
#include "config_hid_desc.h"
#include "remap_config.h"
#include "remap_engine.h"
#include "led_overlay.h"
#include "stats.h"
#include "watchdog.h"
#include "DavinciResolve_USBD_Vendor.h"
#include "sed_auth.h"

#if APP_CLI_ENABLED
#include "Cli.h"
#include "CliCommands.h"
#include "config_cli.h"

const char* banner =
"/  ___|                   | |  ___|  | (_) |            \r\n"
"\\ `--. _ __   ___  ___  __| | |__  __| |_| |_ ___  _ __ \r\n"
" `--. \\ '_ \\ / _ \\/ _ \\/ _` |  __|/ _` | | __/ _ \\| '__|\r\n"
"/\\__/ / |_) |  __/  __/ (_| | |__| (_| | | || (_) | |   \r\n"
"\\____/| .__/ \\___|\\___|\\__,_\\____/\\__,_|_|\\__\\___/|_|   \r\n"
"      | |                                               \r\n"
"      |_|                                               \r\n"
" _   _       _                _              _          \r\n"
"| | | |     | |              | |            | |         \r\n"
"| | | |_ __ | | ___  __ _ ___| |__   ___  __| |         \r\n"
"| | | | '_ \\| |/ _ \\/ _` / __| '_ \\ / _ \\/ _` |         \r\n"
"| |_| | | | | |  __/ (_| \\__ \\ | | |  __/ (_| |         \r\n"
" \\___/|_| |_|_|\\___|\\__,_|___/_| |_|\\___|\\__,_|         \r\n"
"\r\n";
#endif // APP_CLI_ENABLED




typedef struct {
  uint32_t tap_hold_threshold_ms;
} settings_t;


typedef struct {
  uint32_t input;
  uint32_t output;
  uint16_t layers;
  uint16_t flags;
} mapping_t;

typedef struct {
  uint32_t MAGIC;
  uint16_t crc;
  uint16_t version;
  uint32_t len;
} config_t;




#define SETTINGS_FILE "/settings.cfg"
File settings(InternalFS);


// HID report descriptor using TinyUSB's template
// Blackmagic Speed Editor Keyboard
uint8_t const desc_hid_report[] =
{
  TUD_HID_REPORT_DESC_SPEED_EDITOR()
};

// USB HID object. For ESP32 these values cannot be changed after this declaration
// desc report, desc len, protocol, interval, use out endpoint
Adafruit_USBD_HID usb_se(desc_hid_report, sizeof(desc_hid_report), HID_ITF_PROTOCOL_NONE, CFG_SE_POLL_INTERVAL, true);
DavinciResolve_USBD_Vendor usb_vendor;


// HID report descriptor of the keyboard interface:
//   - keyboard, report ID 1 (boot protocol capable: the report is then
//     sent without ID, see kbd_send_report());
//   - mouse (ID 2) and consumer control (ID 3), see config_hid_desc.h;
//   - config (feature, ID 100) and monitor (input, ID 101) vendor
//     collections, see config_hid_desc.h.
uint8_t const desc_kbd_report[] =
{
  TUD_HID_REPORT_DESC_KEYBOARD( HID_REPORT_ID(REPORT_ID_KEYBOARD) ),
  TUD_HID_REPORT_DESC_MOUSE( HID_REPORT_ID(REPORT_ID_MOUSE) ),
  TUD_HID_REPORT_DESC_CONSUMER_2KEYS(),
  TUD_HID_REPORT_DESC_CONFIG_MONITOR()
};

// USB HID object. For ESP32 these values cannot be changed after this declaration
// desc report, desc len, protocol, interval, use out endpoint
Adafruit_USBD_HID usb_kbd(desc_kbd_report, sizeof(desc_kbd_report), HID_ITF_PROTOCOL_KEYBOARD, 2, false);

// TinyUSB HID instance number of usb_kbd, set when it is declared in setup().
static uint8_t kbd_hid_instance = Adafruit_USBD_HID::INVALID_INSTANCE;

// Config channel of the feature report 100 (the CLI has its own).
static config_channel_t usb_config_channel = CONFIG_CHANNEL_INIT;

uint16_t usb_kbd_get_report_callback(uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen);
void usb_kbd_set_report_callback(uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize);





uint16_t usb_get_report_callback (uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen);
void usb_set_report_callback(uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize);



//--------------------------------------------------------
// BLEClientDevise
//--------------------------------------------------------


BLEClientBas  clientBas;  // battery client
BLEClientDis  clientDis;  // device information client
BLEClientService clientHid(UUID16_SVC_HUMAN_INTERFACE_DEVICE);
BLEClientCharacteristic hidInfo(UUID16_CHR_HID_INFORMATION);
BLEClientCharacteristic reportMap(UUID16_CHR_REPORT_MAP);
BLEClientHIDReportCharacteristic chr1;
BLEClientHIDReportCharacteristic chr2;
BLEClientHIDReportCharacteristic chr3;
BLEClientHIDReportCharacteristic chr4;
BLEClientHIDReportCharacteristic chr5;
BLEClientHIDReportCharacteristic chr6;
BLEClientHIDReportCharacteristic chr7;
BLEClientHIDReportCharacteristic chr8;
BLEClientHIDReportCharacteristic chr9;
BLEClientHIDReportCharacteristic chr10;
BLEClientHIDReportCharacteristic chr11;

BLEClientHIDReportCharacteristic* identity_feature_report = nullptr;
BLEClientHIDReportCharacteristic* leds_output_report = nullptr;
BLEClientHIDReportCharacteristic* jog_input_report = nullptr;
BLEClientHIDReportCharacteristic* jog_mode_output_report = nullptr;
BLEClientHIDReportCharacteristic* jog_led_output_report = nullptr;
BLEClientHIDReportCharacteristic* key_input_report = nullptr;
BLEClientHIDReportCharacteristic* unknown_feature_report = nullptr;
BLEClientHIDReportCharacteristic* auth_feature_report = nullptr;
BLEClientHIDReportCharacteristic* batt_input_report = nullptr;
BLEClientHIDReportCharacteristic* batt_feature_report = nullptr;
BLEClientHIDReportCharacteristic* serial_feature_report = nullptr;

BLEClientCharacteristic *chrs[] = {
  &chr1,
  &chr2,
  &chr3,
  &chr4,
  &chr5,
  &chr6,
  &chr7,
  &chr8,
  &chr9,
  &chr10,
  &chr11,
  &reportMap,
  &hidInfo
};

BLEClientHIDReportCharacteristic* report_chrs[] ={
  &chr1,
  &chr2,
  &chr3,
  &chr4,
  &chr5,
  &chr6,
  &chr7,
  &chr8,
  &chr9,
  &chr10,
  &chr11
};

void ble_scan_callback(ble_gap_evt_adv_report_t* report);
void ble_connect_callback(uint16_t conn_handle);
void ble_pairing_complete_callback(uint16_t conn_handle, uint8_t auth_status);
void ble_connection_secured_callback(uint16_t conn_handle);
void ble_disconnect_callback(uint16_t conn_handle, uint8_t reason);
void ble_discovery(uint16_t conn_handle);

void ble_reportCallback(BLEClientCharacteristic* chr, uint8_t* data, uint16_t len);

// Only the DaVinci Resolve Speed Editor is accepted as peripheral.
#define SED_VID 0x1EDB
#define SED_PID 0xDA0E
// A read that failed during the discovery is tried again for this long:
// after a timeout the SoftDevice refuses any other read until the late
// response has come.
#define READ_RETRY_MAX_MS     3000
#define READ_RETRY_DELAY_MS   50
#define READ_SLOW_MS          100    // traced above this

// Peers the scanner must not connect to: for good (until the next MCU
// reset) when they are not a Speed Editor, for PEER_RETRY_DELAY_MS when
// they could not be identified (it may be the Speed Editor with a bad
// link); other peers get their chance meanwhile.
// Only used from the Bluefruit callback task.
#define MAX_REJECTED_PEERS   8
#define PEER_RETRY_DELAY_MS  5000
typedef struct {
  uint8_t  addr[BLE_GAP_ADDR_LEN];
  bool     for_good;
  uint32_t since;                  // ms
} rejected_peer_t;
static rejected_peer_t rejected_peers[MAX_REJECTED_PEERS];
static uint8_t rejected_peers_count = 0;
static uint8_t rejected_peers_next = 0;
static volatile bool rejecting_peer = false;

// The link with the Speed Editor is lost: set by the Bluefruit callback
// task, handled by the loop (link_lost_task()), which is the only one to
// change the state then. The scanner is stopped meanwhile.
static volatile bool link_lost = false;
// The USB task is in usb_get_report_callback(), which may be waiting for
// the Speed Editor.
static volatile bool get_report_busy = false;
// Longest wait for it once the link is lost, before resetting the MCU.
#define GET_REPORT_WAIT_MS   5000

// Address of the last peer we tried to connect to: still known when the
// link is lost before the peer is rejected.
static uint8_t current_peer[BLE_GAP_ADDR_LEN];

// A connection attempt is given up after this time (10 ms units), in case
// the peer stopped advertising.
#define CONNECT_TIMEOUT  500

static bool is_rejected_peer(const uint8_t* addr);
static void reject_peer(uint16_t conn_handle, bool for_good);
static bool read_retry_wait(uint16_t conn_handle, uint32_t since_ms);
static void ble_event_callback(ble_evt_t* evt);

// For the traces
#define ADDR_FMT      "%02X:%02X:%02X:%02X:%02X:%02X"
#define ADDR_ARGS(a)  (a)[5], (a)[4], (a)[3], (a)[2], (a)[1], (a)[0]

typedef struct __attribute__((__packed__)) {
  uint8_t mod;
  uint8_t reserved;
  uint8_t key[6];
} hid_kbd_report_t;

// Sends a keyboard report with report ID 1, or without ID when the
// host selected the boot protocol (BIOS, UEFI...), where the report
// descriptor is ignored and the 8-byte boot report is expected.
static bool kbd_boot_protocol(void)
{
  return (kbd_hid_instance != Adafruit_USBD_HID::INVALID_INSTANCE) &&
         (tud_hid_n_get_protocol(kbd_hid_instance) == HID_PROTOCOL_BOOT);
}

static bool kbd_send_report(const hid_kbd_report_t* report)
{
  return usb_kbd.sendReport(kbd_boot_protocol() ? 0 : REPORT_ID_KEYBOARD, report, sizeof(hid_kbd_report_t));
}

#define MAX_REPORT_PAYLOAD 32
typedef struct {
  uint8_t id;
  uint8_t type;
  uint8_t len;
  uint8_t payload[MAX_REPORT_PAYLOAD];
  uint32_t received_us;      // micros() at the notification (stats)
} hid_report_t;


#define MAX_QUEUE_MESSAGE 80
QueueHandle_t msg_queue;

// Resolve's output and feature reports for the Speed Editor (other
// than the LEDs): queued by the USB callback, written over BLE by the
// loop task (set_report_task()), so the USB task never waits for the
// BLE link.
#define SET_REPORT_MAX_LEN   64
#define SET_REPORT_QUEUE_LEN 8
#define SET_REPORT_SPACING_MS 15     // between two writes, as before
typedef struct {
  uint8_t  chr;                      // index in report_chrs
  uint8_t  len;
  uint8_t  data[SET_REPORT_MAX_LEN];
} set_report_t;
static QueueHandle_t set_report_queue;

// GATT client operations on the Speed Editor (one at a time per
// connection in the SoftDevice): the USB task forwards Resolve's
// reports, the loop task writes the LEDs (led_overlay).
static SemaphoreHandle_t ble_gatt_mutex;
#define BLE_GATT_LOCK_TIMEOUT_MS 500

#define SERIAL_NUMBER_LEN 32
uint8_t SERIAL_NUMBER[SERIAL_NUMBER_LEN+1]={0};

typedef enum {
  UNKNOWN = 0,
  SCANNING,
  DISCONNECTED,
  CONNECTING,
  CONNECTED,
  SECURED,
  READY,
  ATTACHING,
  ATTACHED,
  AUTHENTICATED,
  RUNNING
} state_t;


#if defined(BOARD_ADAFRUIT_FEATHER_NRF52840)
#define LED_STATE_OFF (!LED_STATE_ON)
#elif defined(BOARD_MDK_NRF52840_DONGLE)

#else
#error Unsupported board
#endif



#if APP_CLI_ENABLED
// Commands are registered in setup(); "help" is built in.
CliCommands cli_commands;

Cli cli(6,CLI_LINE_MAX_LEN,&cli_commands, "$ ",banner);
#endif // APP_CLI_ENABLED


void reset_mcu(uint32_t gpregret=0);
void task_running(void);
static void link_lost_task(void);
static void trace_state(void);
static void set_report_task(uint32_t now);
static void set_report_flush(void);
static void ble_check_interval(uint32_t now);

// BLE connection interval requested from the Speed Editor, in units of
// 1.25 ms: 6 = 7.5 ms, the shortest allowed. The peripheral may refuse
// or pick a longer one: ble_check_interval() logs what was negotiated
// and asks once more after the authentication.
#define BLE_CONN_INTERVAL          6
#define BLE_INTERVAL_RETRY_MS      3000   // after entering RUNNING
#define BLE_INTERVAL_MAX_REQUESTS  2
static bool led_write(uint8_t report_id, const uint8_t* data, uint16_t len);


#define MAX_AUTHENTICATION_RETRY       (3u)
#define AUTHENTICATION_RETRY_DELAY_MS  (5000u)

static bool sed_authentication(void);
bool authenticated;

state_t state;

void setup() {
  // Configure GPIOs
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LED_STATE_ON);
  pinMode(PIN_BUTTON1, INPUT_PULLUP);

  // Start Debug Serial Interface
  DBG_INIT();
  DBG_INFO(APP, "SpeedEditor Unleashed\n");
  watchdog_report();

  // Initialize Internal File System
  InternalFS.begin();

  settings.open(SETTINGS_FILE, FILE_O_READ);
  // file existed
  if ( settings )
  {
    DBG_DEBUG(APP, "Settings found\n");
    
    // uint32_t readlen;
    // char buffer[64] = { 0 };
    // readlen = settings.read(buffer, sizeof(buffer));

    // buffer[readlen] = 0;

    settings.close();
  }else
  {
    DBG_DEBUG(APP, "Settings not found, using defaults\n");

    if( settings.open(SETTINGS_FILE, FILE_O_WRITE) )
    {
      // settings.write(SETTINGS_FILE, strlen(SETTINGS_FILE));
      settings.close();
    }else
    {
      DBG_ERROR(APP, "Cannot create %s\n", SETTINGS_FILE);
    }
  }


  DBG_DEBUG(APP, "Initialization...\n");
  state = UNKNOWN;

  // Remapping: usage lists, built-in default config, engine
  config_init();
  engine_init();
  led_init();
  ble_gatt_mutex = xSemaphoreCreateMutex();
  authenticated= false;

  //TODO Check creation...
  msg_queue= xQueueCreate(MAX_QUEUE_MESSAGE, sizeof(hid_report_t));
  set_report_queue = xQueueCreate(SET_REPORT_QUEUE_LEN, sizeof(set_report_t));

  DBG_DEBUG(BLE, "Checking bonds\n");
  bond_init();


  // clear bonds if BUTTON A is pressed
  uint32_t time= millis();
  while(millis()-time<2000)
  {
    if (0 == digitalRead(PIN_BUTTON1))
    {
      DBG_INFO(BLE, "Clearing bonds\n");
      Bluefruit.Central.clearBonds();
      for(int t=0; t<4; ++t)
      {
        digitalWrite(LED_BUILTIN, LED_STATE_OFF);
        delay(250);
        digitalWrite(LED_BUILTIN, LED_STATE_ON);
        delay(250);
      }
      break;
    }
    yield();
    if (serialEvent && serialEventRun) serialEventRun();
  }
  digitalWrite(LED_BUILTIN, LED_STATE_OFF);

  //********************************
  // Configure USB stuff
  //********************************
  
  TinyUSBDevice.begin();

  // TinyUSBDevice.setVersion(0x0102);  
  TinyUSBDevice.setDeviceVersion(0x0102);
  //TinyUSBDevice.setLanguageDescriptor();
  // USB layout, identical to a genuine Speed Editor for interfaces 0..2:
  //   itf 0: vendor FF/03 (no endpoint)  \ grouped by an IAD
  //   itf 1: DFU runtime                 /
  //   itf 2: HID Speed Editor (EP 0x81 IN / 0x01 OUT, 10 ms)
  // followed by our own additions:
  //   itf 3  : HID keyboard (remapped keys, report ID 1) + config
  //            (feature 100) and monitor (input 101) collections
  //   itf 4-5: CDC Serial (if APP_USB_CDC_ENABLED)
  // The order of the begin() calls below defines the interface numbers.

  // Declare SpeedEditor Private Interfaces (itf 0 and 1)
  usb_vendor.begin();

  // Declare SpeedEditor HID interface
  usb_se.enableOutEndpoint(true);
  usb_se.setPollInterval(CFG_SE_POLL_INTERVAL);
  usb_se.setReportDescriptor(desc_hid_report, sizeof(desc_hid_report));
  usb_se.setReportCallback(usb_get_report_callback, usb_set_report_callback);
  usb_se.begin();

  // Declare HID Keyboard (+ config/monitor collections)
  usb_kbd.setStringDescriptor("Speed Editor Remapper");   // shown by Windows / Chrome (WebHID)
  usb_kbd.setReportCallback(usb_kbd_get_report_callback, usb_kbd_set_report_callback);
  kbd_hid_instance = Adafruit_USBD_HID::getInstanceCount();
  usb_kbd.begin();

#if APP_USB_CDC_ENABLED
  // Declare Serial (CDC)
  Serial.begin(115200);
#endif


  //********************************
  // Configure BLE stuff
  //********************************

  Bluefruit.configCentralBandwidth(BANDWIDTH_MAX);

  Bluefruit.Security.setIOCaps(false,false,false);
  // // Bluefruit.Security.setMITM(true);
  // Bluefruit.Security.setPairPasskeyCallback(pair_passkey_callback);
  // Set complete callback to print the pairing result
  Bluefruit.Security.setPairCompleteCallback(ble_pairing_complete_callback);
  // Set connection secured callback, invoked when connection is encrypted
  Bluefruit.Security.setSecuredCallback(ble_connection_secured_callback);
  // Callbacks for Central
  Bluefruit.Central.setConnectCallback(ble_connect_callback);
  Bluefruit.Central.setDisconnectCallback(ble_disconnect_callback);


  Bluefruit.begin(0, 1);
  
  Bluefruit.setName("SpeedEditorRemapper");

  // Configure Battery client
  clientBas.begin();  

  // Configure DIS client
  clientDis.begin();

  clientHid.begin();
  chr1.begin(&clientHid);
  chr2.begin(&clientHid);
  chr3.begin(&clientHid);
  chr4.begin(&clientHid);
  chr5.begin(&clientHid);
  chr6.begin(&clientHid);
  chr7.begin(&clientHid);
  chr8.begin(&clientHid);
  chr9.begin(&clientHid);
  chr10.begin(&clientHid);
  chr11.begin(&clientHid);
  reportMap.begin(&clientHid);
  hidInfo.begin(&clientHid);

  /* Start Central Scanning
   * - No auto scan when disconnected: what is left of the connection
   *   must be cleared first, see link_lost_task()
   * - Interval = 100 ms, window = 80 ms
   * - Don't use active scan
   * - Start(timeout) with timeout = 0 will scan forever (until connected)
   */
  Bluefruit.setEventCallback(ble_event_callback);      // connection attempt timeout
  Bluefruit.Scanner.setRxCallback(ble_scan_callback);
  Bluefruit.Scanner.restartOnDisconnect(false);
  Bluefruit.Scanner.setInterval(160, 80); // in unit of 0.625 ms
  Bluefruit.Scanner.filterUuid(BLEUuid(0x1812));   // only report HID service  
  Bluefruit.Scanner.useActiveScan(false);
  
  state = SCANNING;

  Bluefruit.Scanner.start(0);                   // // 0 = Don't stop scanning after n seconds
  DBG_INFO(BLE, "Scanning...\n");


#if APP_CLI_ENABLED
  //********************************
  // Start cli
  //********************************
  config_cli_register(cli_commands);
  stats_cli_register(cli_commands);
  cli.begin(&Serial);
#endif

  watchdog_begin();
  DBG_DEBUG(APP, "Initialization...DONE\n");
}

static bool led_state = LED_STATE_OFF;
static uint32_t last_heartbeat_time=0;
void loop()
{
  watchdog_task();
  DBG_TASK();

  trace_state();
  if(link_lost) link_lost_task();

  // The nRF USB driver enables the D+ pull-up by itself as soon as VBUS is
  // detected (USB_EVT_READY), i.e. right after boot, whatever we do in
  // setup(). The host must not see the device before the Speed Editor is
  // connected, authenticated and its serial number copied (READY state),
  // otherwise it talks to a bridge that ignores every report and the USB
  // serial number is the nRF chip id. Keep the device detached until then.
  if(state < READY && NRF_USBD->USBPULLUP)
  {
    TinyUSBDevice.detach();
    DBG_DEBUG(USB, "Detached until the Speed Editor is ready\n");
  }

#if APP_CLI_ENABLED
  if(Serial.dtr()) {
    cli.update();
  } else {
    cli.reset();
  }
#endif

  // PERSIST_CONFIG requested over USB: flash write, from this task
  config_task();

  uint32_t now= millis();
  ble_check_interval(now);
  stats_log(now);

  // LEDs: Resolve's state with the mapping overlay, written over BLE
  // from this task (paced, coalesced).
  if(state == ATTACHED || state == AUTHENTICATED || state == RUNNING)
  {
    led_task(now, led_write);
  }
  if(state >= READY) set_report_task(now);
  if((state >= READY) && (now-last_heartbeat_time > 250))
  {
    last_heartbeat_time=now;
    led_state=!led_state;
    digitalWrite(LED_BUILTIN, led_state);
  }

  switch(state)
  {
  case SCANNING:
    break;
  case READY:
  {
    // Also the shortest time the device stays detached after a lost link:
    // the host must see it leave.
    delay(500);

    // Resetting msg queue;
    xQueueReset(msg_queue);

    // Trying to authenticate SpeedEditor
    DBG_INFO(BLE_SED, "SpeedEditor Authentication...\n");

    uint8_t retry=MAX_AUTHENTICATION_RETRY;
    do
    {
      if(retry<MAX_AUTHENTICATION_RETRY)
      {
        DBG_INFO(BLE_SED, "Retrying...\n");
        delay(AUTHENTICATION_RETRY_DELAY_MS);
      }
      --retry;
      authenticated = sed_authentication();
      if(authenticated){
        DBG_INFO(BLE_SED, "Authentication...OK\n");
      } else {
        DBG_ERROR(BLE_SED, "Authentication...FAILED\n");
      }
    } while(retry>0 && !authenticated && !link_lost);
    if(link_lost) break;
        
    if(serial_feature_report && serial_feature_report->read(SERIAL_NUMBER, SERIAL_NUMBER_LEN)==SERIAL_NUMBER_LEN) {
      DBG_INFO(BLE_SED, "SERIAL: %s\n", SERIAL_NUMBER);
      TinyUSBDevice.setSerialDescriptor((const char*)SERIAL_NUMBER);
    } else {
      TinyUSBDevice.setSerialDescriptor(nullptr);
    }

    // Feature report 1: firmware of the Speed Editor. According to its
    // report descriptor (Generic Device Controls page): software version
    // (0x2A, 4 bytes), then major, minor and revision (0x2D..0x2F). The
    // software version is the build, little-endian, that Resolve also
    // asks for as "BuildId" on the vendor interface.
    if(identity_feature_report) {
      uint8_t id[16] = {0};
      uint16_t len = 0;
      for(int t=0; t<3 && len != 7; ++t) {
        if(t) delay(100);
        len = identity_feature_report->read(id, sizeof(id));
      }
      if(len == 7) {
        uint32_t build;
        memcpy(&build, id, sizeof(build));
        sed_set_build_id(build);
        DBG_INFO(BLE_SED, "Firmware: %u.%u.%u, build %08lx\n", id[4], id[5], id[6], (unsigned long) build);
        DBG_DEBUG(BLE_SED, "Report 1-3: %02X %02X %02X %02X %02X %02X %02X\n", id[0], id[1], id[2], id[3], id[4], id[5], id[6]);
      } else {
        DBG_ERROR(BLE_SED, "Report 1-3 not read (%u bytes instead of 7), default BuildId used\n", len);
      }
    }
#if APP_SED_FW_BUILD
    sed_set_build_id(APP_SED_FW_BUILD);
    DBG_INFO(USB, "Build reported to the host: %08lx\n", (unsigned long) APP_SED_FW_BUILD);
#endif
#if APP_SED_FW_VERSION
    DBG_INFO(USB, "Firmware version reported to the host: %u.%u.%u\n", (APP_SED_FW_VERSION >> 16) & 0xFF,
             (APP_SED_FW_VERSION >> 8) & 0xFF, APP_SED_FW_VERSION & 0xFF);
#endif

    // Initial battery status, later updated by report 7 notifications.
    if(batt_input_report) {
      uint8_t batt[2];
      if(batt_input_report->read(batt, sizeof(batt)) == sizeof(batt)) {
        sed_set_battery(batt[0], batt[1]);
        DBG_INFO(BLE_SED, "Battery: %u%%%s\n", batt[1], batt[0] ? " (charging)" : "");
      }
    }

    if(link_lost) break;       // nothing to show to the host
    if(TinyUSBDevice.attach()) {
      DBG_INFO(USB, "Attaching...OK\n");
    }
    else
    {
      DBG_ERROR(USB, "Attaching...FAILED - resetting MCU\n");
      reset_mcu();
    }
    state = ATTACHING;
    break;
  }
  case ATTACHING:
  {
    if(TinyUSBDevice.mounted()) {
      DBG_INFO(USB, "Enumerated...\n");
      state = ATTACHED;
    }
    break;
  }
  case ATTACHED:
    if(authenticated) {
      state = AUTHENTICATED;
    }
    break;
  case AUTHENTICATED:
  {
    if(key_input_report && key_input_report->canNotify()) {
      key_input_report->setNotifyCallback(ble_reportCallback, false);
      DBG_DEBUG(BLE, "Enabling Key notifications (report %d-%d)\n", key_input_report->reportId(), key_input_report->reportType());
      key_input_report->enableNotify();
      delay(30);
    }
    if(jog_input_report && jog_input_report->canNotify()) {
      jog_input_report->setNotifyCallback(ble_reportCallback, false);
      DBG_DEBUG(BLE, "Enabling Jog notifications (report %d-%d)\n", jog_input_report->reportId(), jog_input_report->reportType());
      jog_input_report->enableNotify();
      delay(30);
    }
    if(batt_input_report && batt_input_report->canNotify()) {
      batt_input_report->setNotifyCallback(ble_reportCallback, false);
      DBG_DEBUG(BLE, "Enabling Batt notifications (report %d-%d)\n", batt_input_report->reportId(), batt_input_report->reportType());
      batt_input_report->enableNotify();
      delay(30);
    }
    {
      static bool was_running = false;
      if(was_running) g_stats.ble_reconnections++;
      was_running = true;
    }
    DBG_INFO(APP, "All set - ready to go !!\n");
    delay(100);
    state = RUNNING;
    break;
  }
  case RUNNING:
  {
    task_running();
    break;
  }
  default:
    break;
  }
  yield();
}



// Last reports actually sent: a report is only sent when it changes,
// and retried on the next tick when the endpoint was busy.
static uint16_t          sent_se_keys[ENGINE_MAX_KEYS] = {0};
static hid_kbd_report_t  sent_kbd_report = {0};
static uint8_t           sent_mouse_buttons = 0;
static uint16_t          sent_consumer[CONSUMER_MAX_KEYS] = {0};
static uint32_t          last_engine_run_ms = 0;
// micros() at the key notification whose effect has not reached USB
// yet (0: none), for the latency stats.
static uint32_t          pending_key_us = 0;

static void key_report_sent(void)
{
  if(pending_key_us == 0) return;
  stats_latency(micros() - pending_key_us);
  pending_key_us = 0;
}

hid_report_t report;

static void comm_led_blink(void)
{
  led_state = !led_state;
  digitalWrite(LED_BUILTIN, led_state);
  last_heartbeat_time = millis()-50;
}

// Report forwarded to Resolve as is (jog, battery...), kept while the
// Speed Editor endpoint is busy instead of being dropped.
static hid_report_t fwd_pending;
static bool         fwd_has_pending = false;
static bool         fwd_delayed = false;      // counted in fwd_retries
static uint32_t     fwd_since_ms = 0;
// Given up after this long (host asleep, interface not polled), so the
// queue keeps moving.
#define FWD_TIMEOUT_MS 100

// Jog report (ID 3): mode (0, 2: relative; 1, 3: absolute), signed
// 32-bit value, one more byte.
#define JOG_REPORT_ID 3
static bool jog_relative(uint8_t mode) { return mode == 0 || mode == 2; }

//--------------------------------------------------------
// Traces of the keys and of the jog wheel (level DEBUG), light enough to
// be left on: written from the loop task, each line in a single printf().
//--------------------------------------------------------
#define JOG_TRACE_PERIOD_MS 500

// "kbd:04+1E kbd:04+1F": the codes that are not 0, each with its type
// (usage_text()), or "kbd: -". base: usage page, and modifiers.
static const char* trace_usages(const char* type, uint32_t base, const uint16_t* codes, uint8_t count)
{
  static char text[ENGINE_MAX_KEYS * USAGE_TEXT_LEN];     // loop task only
  size_t len = 0;
  for(uint8_t t=0; t<count; ++t)
  {
    if(codes[t] == 0 || len + USAGE_TEXT_LEN >= sizeof(text)) continue;
    if(len) text[len++] = ' ';
    usage_text(base | codes[t], text + len, USAGE_TEXT_LEN);
    len += strlen(text + len);
  }
  if(len == 0)
  {
    if(base & 0xFFFF) usage_text(base, text, sizeof(text));     // modifiers alone
    else              snprintf(text, sizeof(text), "%s: -", type);
  }
  return text;
}

// Jog movement since the last line
static bool     jog_trace_pending = false;
static uint32_t jog_trace_since_ms = 0;
static uint8_t  jog_trace_mode = 0;
static int32_t  jog_trace_value = 0;

static void trace_jog_flush(void)
{
  if(!jog_trace_pending) return;
  DBG_DEBUG(BLE_SED, "jog mode %u: %s%ld\n", jog_trace_mode,
            jog_relative(jog_trace_mode) ? (jog_trace_value > 0 ? "+" : "") : "at ",
            (long) jog_trace_value);
  jog_trace_pending = false;
}

static uint16_t trace_last_keys[ENGINE_MAX_KEYS] = {0};

// Report of the Speed Editor, once, when it leaves the queue
static void trace_input(const hid_report_t* r)
{
  if(APP_DEBUG_LEVEL_BLE_SED < DEBUG_LEVEL_DEBUG || r->type != 1) return;
  if(r->id == 4)
  {
    uint16_t keys[ENGINE_MAX_KEYS] = {0};
    memcpy(keys, r->payload, min((size_t)r->len, sizeof(keys)));
    if(memcmp(keys, trace_last_keys, sizeof(keys)) == 0) return;
    memcpy(trace_last_keys, keys, sizeof(keys));
    DBG_DEBUG(BLE_SED, "%s\n", trace_usages("sed", USAGE_PAGE_SE_KEY, keys, ENGINE_MAX_KEYS));
  }
  else if(r->id == JOG_REPORT_ID && r->len >= 5)
  {
    int32_t value;
    memcpy(&value, r->payload + 1, sizeof(value));
    // Nothing to say while the wheel does not move
    if(jog_relative(r->payload[0]) ? value == 0
                                   : (r->payload[0] == jog_trace_mode && value == jog_trace_value)) return;
    if(jog_trace_pending && r->payload[0] != jog_trace_mode) trace_jog_flush();
    if(!jog_trace_pending)
    {
      jog_trace_mode = r->payload[0];
      jog_trace_value = 0;
      jog_trace_since_ms = millis();
    }
    jog_trace_value = jog_relative(jog_trace_mode) ? jog_trace_value + value : value;
    jog_trace_pending = true;
  }
}

// Merges a jog report into the pending one, when it waits for the
// endpoint: relative moves are added, an absolute position replaces the
// older one. Not when the mode changed.
static bool fwd_merge(const hid_report_t* r)
{
  if(!fwd_has_pending || r->id != JOG_REPORT_ID || fwd_pending.id != JOG_REPORT_ID) return false;
  if(r->type != fwd_pending.type || r->len != fwd_pending.len || r->len < 5) return false;
  if(r->payload[0] != fwd_pending.payload[0]) return false;
  if(jog_relative(r->payload[0]))
  {
    int32_t total, delta;
    memcpy(&total, fwd_pending.payload + 1, sizeof(total));
    memcpy(&delta, r->payload + 1, sizeof(delta));
    total += delta;
    memcpy(fwd_pending.payload + 1, &total, sizeof(total));
  }
  else
  {
    memcpy(fwd_pending.payload, r->payload, r->len);
  }
  g_stats.fwd_merged++;
  return true;
}

static void fwd_flush(void)
{
  if(!fwd_has_pending) return;
  if(millis() - fwd_since_ms > FWD_TIMEOUT_MS)
  {
    fwd_has_pending = false;
    fwd_delayed = false;
    g_stats.fwd_dropped++;
    return;
  }
  if(usb_se.ready() && usb_se.sendReport(fwd_pending.id, fwd_pending.payload, fwd_pending.len))
  {
    fwd_has_pending = false;
    fwd_delayed = false;
    g_stats.fwd_sent++;
    comm_led_blink();
  }
  else if(!fwd_delayed)
  {
    fwd_delayed = true;
    g_stats.fwd_retries++;
  }
}

// Returns true when every report that changed has been sent.
static bool send_engine_outputs(const engine_output_t* out)
{
  bool delivered = true;
  // SpeedEditor key report forwarded to Resolve (report 4)
  if(memcmp(out->se_keys, sent_se_keys, sizeof(sent_se_keys))!=0 && usb_se.ready())
  {
    if(usb_se.sendReport(4, out->se_keys, sizeof(sent_se_keys)))
    {
      memcpy(sent_se_keys, out->se_keys, sizeof(sent_se_keys));
      key_report_sent();
      comm_led_blink();
      DBG_DEBUG(USB_HID, "%s\n", trace_usages("sed", USAGE_PAGE_SE_KEY, sent_se_keys, ENGINE_MAX_KEYS));
    }
  }
  if(memcmp(out->se_keys, sent_se_keys, sizeof(sent_se_keys))!=0) delivered = false;

  // Keyboard report
  hid_kbd_report_t kbd_report = {0};
  kbd_report.mod = out->kbd_mod;
  memcpy(kbd_report.key, out->kbd_keys, sizeof(kbd_report.key));
  if(memcmp(&kbd_report, &sent_kbd_report, sizeof(kbd_report))!=0 && usb_kbd.ready())
  {
    if(kbd_send_report(&kbd_report))
    {
      sent_kbd_report = kbd_report;
      key_report_sent();
      comm_led_blink();
      if(APP_DEBUG_LEVEL_USB_HID >= DEBUG_LEVEL_DEBUG)
      {
        uint16_t keys[6];
        for(int t=0; t<6; ++t) keys[t] = kbd_report.key[t];
        DBG_DEBUG(USB_HID, "%s (layers %03X)\n", trace_usages("kbd", USAGE_PAGE_KEYBOARD | ((uint32_t) kbd_report.mod << 8), keys, 6), out->layer_mask);
      }
    }
  }
  if(memcmp(&kbd_report, &sent_kbd_report, sizeof(kbd_report))!=0) delivered = false;

  // Mouse and consumer reports, on the keyboard interface. In boot
  // protocol only the keyboard report exists: they are dropped.
  bool boot = kbd_boot_protocol();
  bool moving = out->mouse_move[0] || out->mouse_move[1] || out->mouse_move[2] || out->mouse_move[3];
  if(boot)
  {
    sent_mouse_buttons = out->mouse_buttons;
    if(moving) engine_mouse_sent(out->mouse_move);
    memcpy(sent_consumer, out->consumer, sizeof(sent_consumer));
  }
  if((out->mouse_buttons != sent_mouse_buttons || moving) && usb_kbd.ready())
  {
    hid_mouse_report_t m;
    m.buttons = out->mouse_buttons;
    m.x = out->mouse_move[0];
    m.y = out->mouse_move[1];
    m.wheel = out->mouse_move[2];
    m.pan = out->mouse_move[3];
    if(usb_kbd.sendReport(REPORT_ID_MOUSE, &m, sizeof(m)))
    {
      if(m.buttons != sent_mouse_buttons)
      {
        key_report_sent();
        uint16_t buttons[MOUSE_BUTTON_COUNT];
        for(int t=0; t<MOUSE_BUTTON_COUNT; ++t) buttons[t] = (m.buttons & (1 << t)) ? t+1 : 0;
        DBG_DEBUG(USB_HID, "%s\n", trace_usages("mouse", USAGE_PAGE_BUTTON, buttons, MOUSE_BUTTON_COUNT));
      }
      sent_mouse_buttons = m.buttons;
      engine_mouse_sent(out->mouse_move);
      comm_led_blink();
    }
  }
  if(out->mouse_buttons != sent_mouse_buttons) delivered = false;

  if(memcmp(out->consumer, sent_consumer, sizeof(sent_consumer))!=0 && usb_kbd.ready())
  {
    if(usb_kbd.sendReport(REPORT_ID_CONSUMER, out->consumer, sizeof(sent_consumer)))
    {
      memcpy(sent_consumer, out->consumer, sizeof(sent_consumer));
      key_report_sent();
      comm_led_blink();
      DBG_DEBUG(USB_HID, "%s\n", trace_usages("media", USAGE_PAGE_CONSUMER, sent_consumer, CONSUMER_MAX_KEYS));
    }
  }
  if(memcmp(out->consumer, sent_consumer, sizeof(sent_consumer))!=0) delivered = false;
  return delivered;
}

void task_running(void)
{
  bool run = false;

  fwd_flush();
  if(jog_trace_pending && millis() - jog_trace_since_ms >= JOG_TRACE_PERIOD_MS) trace_jog_flush();

  // Messages from the BLE callback, in order. A key report goes to the
  // engine, which runs right after it (one key report per run, so that
  // a short press is never hidden by the release that follows). Other
  // reports (jog: ID 3, battery: ID 7) are forwarded as is; while one
  // waits for the endpoint the next ones wait in the queue, except jog
  // reports that can be merged into it. A jog report goes to the engine
  // instead when a jog mapping applies (engine_jog()).
  while(xQueuePeek(msg_queue, &report, 0) == pdTRUE)
  {
    if(report.id==4 && report.type==1 && report.len!=0)
    {
      // Key report: payload = 6*uint16_t key codes (little-endian).
      xQueueReceive(msg_queue, &report, 0);
      trace_input(&report);
      uint16_t keys[ENGINE_MAX_KEYS] = {0};
      memcpy(keys, report.payload, min((size_t)report.len, sizeof(keys)));
      engine_set_keys(keys);
      pending_key_us = report.received_us ? report.received_us : 1;
      run = true;
      break;
    }
    if(report.id==JOG_REPORT_ID && report.type==1 && report.len>=5)
    {
      int32_t value;
      memcpy(&value, report.payload + 1, sizeof(value));
      if(!engine_jog(report.payload[0], value))
      {
        xQueueReceive(msg_queue, &report, 0);   // used by the mappings
        trace_input(&report);
        run = true;
        continue;
      }
    }
    if(fwd_merge(&report))
    {
      xQueueReceive(msg_queue, &report, 0);
      trace_input(&report);
      continue;
    }
    if(fwd_has_pending) break;          // endpoint still busy
    xQueueReceive(msg_queue, &fwd_pending, 0);
    trace_input(&fwd_pending);
    fwd_has_pending = true;
    fwd_since_ms = millis();
    fwd_flush();
  }

  // Engine tick, every millisecond
  uint32_t now = millis();
  if(now != last_engine_run_ms) run = true;
  if(!run) return;
  last_engine_run_ms = now;

  engine_output_t out;
  engine_run(now, &out);
  engine_delivered(send_engine_outputs(&out));
  led_set_overlay(out.led_mask, out.led_value, out.jog_led_mask, out.jog_led_value, out.layer_mask);
}

// Traces the changes of state. Loop task: the state is also changed by the
// BLE and USB callbacks.
static void trace_state(void)
{
  static const char* const names[] = { "UNKNOWN", "SCANNING", "DISCONNECTED", "CONNECTING", "CONNECTED",
                                       "SECURED", "READY", "ATTACHING", "ATTACHED", "AUTHENTICATED", "RUNNING" };
  static_assert(sizeof(names)/sizeof(names[0]) == RUNNING + 1, "one name per state_t");
  static state_t traced = UNKNOWN;
  state_t now = state;
  if(now == traced) return;
  DBG_DEBUG(APP, "State: %s -> %s\n", names[traced], names[now]);
  traced = now;
}

// Loop task, once the link with the Speed Editor is lost: detaches the USB
// device, forgets everything about the connection and scans again. The
// config, the stats and the rejected peers are kept. Resets the MCU when
// this cannot be done properly.
static void link_lost_task(void)
{
  // From now on the USB callbacks do not use the Speed Editor any more.
  state = DISCONNECTED;
  trace_state();
  authenticated = false;
  DBG_INFO(USB, "Detaching...\n");
  TinyUSBDevice.detach();

  // ... but one may be in progress
  uint32_t start = millis();
  while(get_report_busy)
  {
    if(millis() - start >= GET_REPORT_WAIT_MS)
    {
      DBG_ERROR(APP, "BLE request stuck - resetting MCU\n");
      reset_mcu();
    }
    delay(1);
  }

  // Speed Editor
  identity_feature_report = nullptr;
  leds_output_report = nullptr;
  jog_input_report = nullptr;
  jog_mode_output_report = nullptr;
  jog_led_output_report = nullptr;
  key_input_report = nullptr;
  unknown_feature_report = nullptr;
  auth_feature_report = nullptr;
  batt_input_report = nullptr;
  batt_feature_report = nullptr;
  serial_feature_report = nullptr;
  for(auto chr : report_chrs) chr->forgetReportRef();
  memset(SERIAL_NUMBER, 0, sizeof(SERIAL_NUMBER));
  sed_reset();
  g_stats.ble_interval = 0;             // connection state, not counters
  g_stats.ble_interval_requests = 0;

  // Reports on their way, in both directions
  xQueueReset(msg_queue);
  xQueueReset(set_report_queue);
  fwd_has_pending = false;
  fwd_delayed = false;
  jog_trace_pending = false;
  memset(trace_last_keys, 0, sizeof(trace_last_keys));

  // Mappings: nothing held, no sticky, base layer. The host forgets what
  // was pressed when the device leaves.
  if(config_abort_write()) DBG_INFO(APP_CFG, "Config write interrupted, saved config loaded\n");
  engine_init();
  led_init();
  memset(sent_se_keys, 0, sizeof(sent_se_keys));
  memset(&sent_kbd_report, 0, sizeof(sent_kbd_report));
  sent_mouse_buttons = 0;
  memset(sent_consumer, 0, sizeof(sent_consumer));
  pending_key_us = 0;

  led_state = LED_STATE_OFF;
  digitalWrite(LED_BUILTIN, led_state);

  // Before the scan: a new connection may come, and be lost, at once.
  link_lost = false;
  state = SCANNING;
  if(!Bluefruit.Scanner.start(0))
  {
    DBG_ERROR(BLE, "Scan not started - resetting MCU\n");
    reset_mcu();
  }
  DBG_INFO(BLE, "Scanning...\n");
}

// Writes one queued set report, the GATT lock held. Returns false when
// the queue is empty.
static bool set_report_write_one(TickType_t lock_wait)
{
  if(xSemaphoreTake(ble_gatt_mutex, lock_wait) != pdTRUE) return true;   // retried later
  set_report_t r;
  bool got = xQueueReceive(set_report_queue, &r, 0) == pdTRUE;
  if(got)
  {
    report_chrs[r.chr]->write_resp(r.data, r.len);
    g_stats.set_report_written++;
  }
  xSemaphoreGive(ble_gatt_mutex);
  return got;
}

// Loop task: writes the queued set reports, one per
// SET_REPORT_SPACING_MS (the old code waited that long before each).
static void set_report_task(uint32_t now)
{
  static uint32_t last_write_ms = 0;
  if(uxQueueMessagesWaiting(set_report_queue) == 0) return;
  if(now - last_write_ms < SET_REPORT_SPACING_MS) return;
  if(set_report_write_one(0)) last_write_ms = now;
}

// USB task, before a GET_REPORT: writes what is still queued, in order.
static void set_report_flush(void)
{
  for(int t = 0; t <= SET_REPORT_QUEUE_LEN && uxQueueMessagesWaiting(set_report_queue) != 0; t++)
  {
    delay(SET_REPORT_SPACING_MS);
    if(!set_report_write_one(pdMS_TO_TICKS(BLE_GATT_LOCK_TIMEOUT_MS))) break;
  }
}

// Follows the connection parameters negotiated with the Speed Editor
// (stats, traces) and, once running, asks again for the short interval
// if the first request was not granted.
static void ble_check_interval(uint32_t now)
{
  static uint32_t last_check_ms = 0;
  static uint32_t running_since_ms = 0;
  if(state != RUNNING)
  {
    running_since_ms = 0;
    return;
  }
  if(running_since_ms == 0) running_since_ms = now ? now : 1;
  if(now - last_check_ms < 1000) return;
  last_check_ms = now;

  BLEConnection* conn = Bluefruit.Connection(clientHid.connHandle());
  if(!conn) return;
  uint16_t interval = conn->getConnectionInterval();
  if(interval != g_stats.ble_interval)
  {
    g_stats.ble_interval = interval;
    g_stats.ble_slave_latency = conn->getSlaveLatency();
    g_stats.ble_sup_timeout = conn->getSupervisionTimeout();
    DBG_INFO(BLE, "Connection interval %u.%02u ms, slave latency %u, timeout %u ms\n",
               (interval * 125) / 100, (interval * 125) % 100, g_stats.ble_slave_latency,
               g_stats.ble_sup_timeout * 10);
  }
  if(interval > BLE_CONN_INTERVAL && g_stats.ble_interval_requests < BLE_INTERVAL_MAX_REQUESTS &&
     now - running_since_ms >= BLE_INTERVAL_RETRY_MS)
  {
    g_stats.ble_interval_requests++;
    bool ok = conn->requestConnectionParameter(BLE_CONN_INTERVAL);
    if(ok) DBG_DEBUG(BLE, "Interval above 7.5 ms: new request sent\n");
    else   DBG_ERROR(BLE, "Interval above 7.5 ms: new request FAILED\n");
  }
}

// LED report write for led_task(). Never waits for the USB task: when
// it is using the connection, the write is retried at the next slot.
//
// A write request (write_resp) waits for the Speed Editor's response,
// one or two connection intervals during which the loop, and so the
// mapping engine, is stopped. When the characteristic allows it (as HID
// output reports usually do), the LEDs are written without response:
// the call only queues the packet. Writes are paced (one per
// LED_MIN_WRITE_INTERVAL_MS) and carry the whole LED state, so a lost
// one is corrected by the next change.
#define BLE_CHR_PROP_WRITE_WO_RESP  0x04   // ble_gatt_char_props_t bit
static bool led_write(uint8_t report_id, const uint8_t* data, uint16_t len)
{
  BLEClientHIDReportCharacteristic* chr =
    (report_id == SE_LED_REPORT_ID) ? leds_output_report : jog_led_output_report;
  if(!chr) return true;      // not discovered: nothing to do
  if(xSemaphoreTake(ble_gatt_mutex, 0) != pdTRUE) return false;
  bool no_response = (chr->properties() & BLE_CHR_PROP_WRITE_WO_RESP) != 0;
  uint16_t n = no_response ? chr->write(data, len) : chr->write_resp(data, len);
  xSemaphoreGive(ble_gatt_mutex);
  g_stats.led_write_no_response = no_response;
  if(n == len) g_stats.led_writes++;
  else         g_stats.led_write_failures++;
  return n == len;
}


// ble_discovery() may be triggered both by the pairing complete callback
// and by the connection secured callback (a first pairing with bonding
// fires both). Run it only once per connection.
static volatile bool discovery_started = false;

// To be called after a failed read: waits before the next attempt.
// Returns false to give up: since_ms (the first attempt) is too old or
// the link is lost.
static bool read_retry_wait(uint16_t conn_handle, uint32_t since_ms)
{
  if(millis() - since_ms >= READ_RETRY_MAX_MS) return false;
  delay(READ_RETRY_DELAY_MS);
  BLEConnection* conn = Bluefruit.Connection(conn_handle);
  return conn && conn->connected();
}

void ble_discovery(uint16_t conn_handle)
{
  if(discovery_started)
  {
    DBG_DEBUG(BLE, "Discovery already done for this connection\n");
    return;
  }
  discovery_started = true;

  DBG_DEBUG(BLE, "Discovery...\n");

  if ( clientDis.discover(conn_handle) )
  {
    DBG_DEBUG(BLE, "Device Information Service...FOUND\n");
    char buffer[64+1];
    
    uint16_t count;
    uint32_t since = millis();
    bool retried = false;
    while(true)
    {
      memset(buffer, 0, sizeof(buffer));
      count = clientDis.getChars(UUID16_CHR_PNP_ID, buffer, sizeof(buffer));
      if(count>=5 || !read_retry_wait(conn_handle, since)) break;
      retried = true;
    }
    if(count>=5 && retried)
    {
      DBG_INFO(BLE_DIS, "PNP_ID read after %lu ms\n", (unsigned long)(millis() - since));
    }
    if(count>=5)
    {
      DBG_DEBUG(BLE_DIS, "PNP_ID:\n");
      DBG_DEBUG(BLE_DIS, "  src: %d\n",   *(uint8_t*)(&buffer[0]));
      DBG_DEBUG(BLE_DIS, "  vid: %04X\n", *(uint16_t*)(&buffer[1]));
      DBG_DEBUG(BLE_DIS, "  pid: %04X\n", *(uint16_t*)(&buffer[3]));
      DBG_DEBUG(BLE_DIS, "  ver: %04X\n", *(uint16_t*)(&buffer[5]));
    }
    if(count < 5)
    {
      // Nothing read: the link is probably bad or lost. It says nothing
      // about the peer.
      DBG_ERROR(BLE_DIS, "PNP_ID of " ADDR_FMT " not read - disconnecting, ignored for %u s\n",
                ADDR_ARGS(current_peer), PEER_RETRY_DELAY_MS / 1000);
      reject_peer(conn_handle, false);
      return;
    }
    uint16_t vid, pid;
    memcpy(&vid, &buffer[1], sizeof(vid));
    memcpy(&pid, &buffer[3], sizeof(pid));
    if(vid != SED_VID || pid != SED_PID)
    {
      DBG_ERROR(BLE_DIS, ADDR_FMT " is not a Speed Editor (VID=%04X PID=%04X) - disconnecting, ignored until reset\n",
                ADDR_ARGS(current_peer), vid, pid);
      reject_peer(conn_handle, true);
      return;
    }

    // read and print out Manufacturer
    memset(buffer, 0, sizeof(buffer));
    if ( clientDis.getManufacturer(buffer, sizeof(buffer)) )
    {
      DBG_DEBUG(BLE_DIS, "Manufacturer: %s\n", buffer);
    }
    // read and print out Model Number
    memset(buffer, 0, sizeof(buffer));
    if ( clientDis.getModel(buffer, sizeof(buffer)) )
    {
      DBG_DEBUG(BLE_DIS, "Model: %s\n", buffer);
    }
  }else
  {
    // The Speed Editor exposes a Device Information Service, but the
    // discovery also fails when the link is bad.
    DBG_ERROR(BLE, "Device Information Service of " ADDR_FMT " NOT FOUND - disconnecting, ignored for %u s\n",
              ADDR_ARGS(current_peer), PEER_RETRY_DELAY_MS / 1000);
    reject_peer(conn_handle, false);
    return;
  }

  if ( clientHid.discover(conn_handle) )
  {
    DBG_DEBUG(BLE, "HID Service...FOUND\n");

    uint16_t count;

    count = Bluefruit.Discovery.discoverCharacteristic(conn_handle, chrs, sizeof(chrs)/sizeof(chrs[0]));
    DBG_DEBUG(BLE_HID, "Found %d characteristics\n", count);
    DBG_DEBUG(BLE_HID, "-HIDInfo\n");
    DBG_DEBUG(BLE_HID, "-HIDReportMap\n");
    uint32_t refs_since = millis();
    for(int t=0; t<11; ++t)
    {
      if(chrs[t]->discovered())
      {
        delay(10); // Needed to give some time to the stack to finilized its internal processing.
        BLEClientHIDReportCharacteristic* pchr= (BLEClientHIDReportCharacteristic*)chrs[t];
        if(pchr->hasReportRef())
        {
          uint32_t since = millis();
          bool ok;
          // The time limit is for all the reports together
          while(!(ok = pchr->readReportRef()) && read_retry_wait(conn_handle, refs_since)) {}
          uint32_t elapsed = millis() - since;
          if(!ok) DBG_ERROR(BLE_HID, "report [%d] not read in %lu ms\n", t, (unsigned long)elapsed);
          else if(elapsed > READ_SLOW_MS) DBG_INFO(BLE_HID, "report [%d] read after %lu ms\n", t, (unsigned long)elapsed);
        }
        else DBG_ERROR(BLE_HID, "report [%d]: no report reference found\n", t);
        DBG_DEBUG(BLE_HID, "-HIDReport[%d]: %d - %d\n", t, pchr->reportId(), pchr->reportType());
        if(pchr->reportId()==1 && pchr->reportType()==3) identity_feature_report= pchr;
        if(pchr->reportId()==2 && pchr->reportType()==2) leds_output_report= pchr;
        if(pchr->reportId()==3 && pchr->reportType()==1) jog_input_report= pchr;
        if(pchr->reportId()==3 && pchr->reportType()==2) jog_mode_output_report= pchr;
        if(pchr->reportId()==4 && pchr->reportType()==1) key_input_report= pchr;
        if(pchr->reportId()==4 && pchr->reportType()==2) jog_led_output_report= pchr;
        if(pchr->reportId()==5 && pchr->reportType()==3) unknown_feature_report= pchr;
        if(pchr->reportId()==6 && pchr->reportType()==3) auth_feature_report= pchr;
        if(pchr->reportId()==7 && pchr->reportType()==1) batt_input_report= pchr;
        if(pchr->reportId()==7 && pchr->reportType()==3) batt_feature_report= pchr;
        if(pchr->reportId()==8 && pchr->reportType()==3) serial_feature_report= pchr;
      }
    }
    delay(10); // Needed to give some time to the stack to finilized its internal processing.
  }else
  {
    DBG_ERROR(BLE, "HID Service...NOT FOUND\n");
  }

  // The bridge cannot work without these reports: they are dereferenced
  // unconditionally by the authentication and the running loop.
  if(!key_input_report || !jog_input_report || !auth_feature_report)
  {
    DBG_ERROR(BLE_HID, "Missing mandatory report(s): key=%d jog=%d auth=%d - disconnecting\n",
               key_input_report!=nullptr, jog_input_report!=nullptr, auth_feature_report!=nullptr);
    Bluefruit.disconnect(conn_handle);
    return;
  }
  

  if ( clientBas.discover(conn_handle) ) {
    DBG_DEBUG(BLE, "Battery Service...FOUND\n");
  } else {
    DBG_DEBUG(BLE, "Battery Service...NOT FOUND\n");
  }

  delay(100);
  BLEConnection* conn = Bluefruit.Connection( conn_handle );
  if(!conn) return;          // link lost: see ble_disconnect_callback()
  uint16_t mtu = Bluefruit.getMaxMtu(BLE_GAP_ROLE_CENTRAL);
  if(!conn->requestMtuExchange(mtu)) {
    DBG_ERROR(BLE, "Requesting MTU=%d...FAILED\n", mtu);
  } else {
    DBG_DEBUG(BLE, "Requesting MTU=%d...OK\n", mtu);
  }
  delay(100);
  g_stats.ble_interval_requests++;
  if(!conn->requestConnectionParameter(BLE_CONN_INTERVAL)) {
    DBG_ERROR(BLE, "Requesting Connection parameters update...FAILED\n");
  } else {
    DBG_DEBUG(BLE, "Requesting Connection parameters update...OK\n");
  }

  state = READY;
  DBG_INFO(BLE, "SpeedEditor Client configured\n");
}


// Replaces the firmware version and build in a feature report 1, see
// APP_SED_FW_VERSION and APP_SED_FW_BUILD.
static void override_firmware(uint8_t* report, uint16_t len)
{
  if(len < 7) return;
#if APP_SED_FW_BUILD
  const uint32_t build = APP_SED_FW_BUILD;
  memcpy(report, &build, sizeof(build));      // little-endian
#endif
#if APP_SED_FW_VERSION
  report[4] = (APP_SED_FW_VERSION >> 16) & 0xFF;
  report[5] = (APP_SED_FW_VERSION >> 8) & 0xFF;
  report[6] = APP_SED_FW_VERSION & 0xFF;
#endif
}

// Invoked when received GET_REPORT control request
// Application must fill buffer report's content and return its length.
// Return zero will cause the stack to STALL request
static uint16_t get_report(uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen);
uint16_t usb_get_report_callback(uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
  get_report_busy = true;      // before the state is checked
  uint16_t len = get_report(report_id, report_type, buffer, reqlen);
  get_report_busy = false;
  return len;
}

static uint16_t get_report(uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{

  DBG_TRACE(USB_HID, "getReport: %u - %u - %u \n", report_id, report_type, reqlen);
  if(state < READY) {
    DBG_DEBUG(USB_HID, "getReport: %u - %u - %u - IGNORED\n", report_id, report_type, reqlen);
    return 0;
  }

  // A report Resolve set before this request must be written first
  // (e.g. the authentication: set, then get the answer).
  set_report_flush();

  uint16_t len=0;
  for(int t=0; t<11; ++t)
  {
    if(report_chrs[t]->reportId() == report_id && report_chrs[t]->reportType() == report_type )
    {
      bool locked = xSemaphoreTake(ble_gatt_mutex, pdMS_TO_TICKS(BLE_GATT_LOCK_TIMEOUT_MS)) == pdTRUE;
      delay(15);
      len = report_chrs[t]->read(buffer, reqlen);
      if(locked) xSemaphoreGive(ble_gatt_mutex);
      break;
    }
  }
  if(report_id==1 && report_type==HID_REPORT_TYPE_FEATURE) override_firmware(buffer, len);
  DBG_TRACE(USB_HID, "getReport: %d - %d: ", report_id, report_type);
  for(int t=0; t<len; ++t)
  {
    DBG_MORE(TRACE, USB_HID, "%02X ", buffer[t]);
  }
  DBG_MORE(TRACE, USB_HID, "\n");
 
  if(state>=READY && state!=RUNNING && len>=3 && report_id==6 && report_type==3 && buffer[0]==0x04 && buffer[1]==0x58 && buffer[2]==0x02)
  {
    state = AUTHENTICATED;
  }

  return len;
}

// Invoked when received SET_REPORT control request or
// received data on OUT endpoint ( Report ID = 0, Type = 0 )
void usb_set_report_callback(uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
  
  if(state < READY) 
  {
    DBG_DEBUG(USB_HID, "setReport: %u - %u - %u - IGNORED\n", report_id, report_type, bufsize);
    return;
  }

  if(report_id==0 && report_type==0)
  {
    report_id=buffer[0];
    report_type=HID_REPORT_TYPE_OUTPUT;
    ++buffer;
    --bufsize;
  }

  // LEDs (reports 2 and 4): kept, and written with the mapping overlay
  // from the loop task.
  if(report_type == HID_REPORT_TYPE_OUTPUT && led_set_resolve(report_id, buffer, bufsize))
  {
    DBG_TRACE(USB_HID, "setReport: %d - %d: LEDs\n", report_id, report_type);
    return;
  }

  for(int t=0; t<11; ++t)
  {
    if(report_chrs[t]->reportId() == report_id && report_chrs[t]->reportType() == report_type )
    {
      set_report_t r;
      r.chr = (uint8_t) t;
      r.len = (uint8_t) min((uint16_t) SET_REPORT_MAX_LEN, bufsize);
      memcpy(r.data, buffer, r.len);
      if(bufsize <= SET_REPORT_MAX_LEN && xQueueSend(set_report_queue, &r, 0) == pdTRUE)
      {
        g_stats.set_report_queued++;
      }
      else
      {
        g_stats.set_report_dropped++;
        DBG_ERROR(USB_HID, "setReport %u - %u: DROPPED (%s)\n", report_id, report_type,
                   bufsize > SET_REPORT_MAX_LEN ? "too long" : "queue full");
      }
      break;
    }
  }

  DBG_TRACE(USB_HID, "setReport: %d - %d: ", report_id, report_type);
  for(int t=0; t<bufsize; ++t) {
    DBG_MORE(TRACE, USB_HID, "%02X ", buffer[t]);
  }
  DBG_MORE(TRACE, USB_HID, "\n");
}


// GET_REPORT on the keyboard interface: only the config feature
// report (ID 100) is answered, everything else is STALLed.
uint16_t usb_kbd_get_report_callback(uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
  if(report_id == REPORT_ID_CONFIG && report_type == HID_REPORT_TYPE_FEATURE)
  {
    uint16_t len = config_handle_get(&usb_config_channel, buffer, reqlen);
    DBG_DEBUG(APP_CFG, "get: %u bytes\n", len);
    return len;
  }
  DBG_DEBUG(USB_HID, "kbd getReport: %u - %u - %u - IGNORED\n", report_id, report_type, reqlen);
  return 0;
}

// SET_REPORT on the keyboard interface: config feature report (ID 100).
// The keyboard LED output report (ID 1) is ignored.
void usb_kbd_set_report_callback(uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
  if(report_id == REPORT_ID_CONFIG && report_type == HID_REPORT_TYPE_FEATURE)
  {
    DBG_DEBUG(APP_CFG, "set: version %u command %u (%u bytes)\n",
               bufsize > 0 ? buffer[0] : 0, bufsize > 1 ? buffer[1] : 0, bufsize);
    config_handle_set(&usb_config_channel, buffer, bufsize);
  }
}




/**
 * Callback invoked when scanner pick up an advertising data
 * @param report Structural advertising data
 */
void ble_scan_callback(ble_gap_evt_adv_report_t* report)
{
  if(is_rejected_peer(report->peer_addr.addr))
  {
    // Ignored for now or for good: keep scanning.
    Bluefruit.Scanner.resume();
    return;
  }
  memcpy(current_peer, report->peer_addr.addr, BLE_GAP_ADDR_LEN);
  DBG_INFO(BLE, "Connecting to " ADDR_FMT "...\n", ADDR_ARGS(current_peer));

  // connect() uses the scan parameters, whose timeout is 0 (none): without
  // one, a peer that stopped advertising would be waited for forever.
  ble_gap_scan_params_t* params = Bluefruit.Scanner.getParams();
  params->timeout = CONNECT_TIMEOUT;
  bool ok = Bluefruit.Central.connect(report);
  params->timeout = 0;
  if(!ok)
  {
    DBG_ERROR(BLE, "Connection request refused, scanning again\n");
    Bluefruit.Scanner.resume();
  }
}

// Every BLE event, after Bluefruit has handled it (BLE task). Bluefruit
// ignores the timeout of a connection attempt, which leaves the scanner
// stopped.
static void ble_event_callback(ble_evt_t* evt)
{
  if(evt->header.evt_id == BLE_GAP_EVT_TIMEOUT &&
     evt->evt.gap_evt.params.timeout.src == BLE_GAP_TIMEOUT_SRC_CONN)
  {
    DBG_INFO(BLE, "No answer, scanning again\n");
    Bluefruit.Scanner.start(0);
  }
}

/**
 * Callback invoked when an connection is established
 * @param conn_handle
 */
void ble_connect_callback(uint16_t conn_handle)
{
  BLEConnection* conn = Bluefruit.Connection(conn_handle);

  DBG_INFO(BLE, "Connected to " ADDR_FMT "\n", ADDR_ARGS(current_peer));
  if(!conn) return;          // already lost

  // HID device mostly require pairing/bonding
  if(!conn->bonded()) {
    DBG_INFO(BLE, "Request pairing...\n");
    conn->requestPairing();
  }
  else
  {
    DBG_DEBUG(BLE, "Bonded...\n");
  }
}

/**
 * Callback invoked when a connection is dropped
 * @param conn_handle
 * @param reason is a BLE_HCI_STATUS_CODE which can be found in ble_hci.h
 */
void ble_disconnect_callback(uint16_t conn_handle, uint8_t reason)
{
  (void) conn_handle;
  (void) reason;
  DBG_INFO(BLE, "Disconnected, reason = 0x%02X\n",reason);
  discovery_started = false;
  if(rejecting_peer)
  {
    // Rejected before anything was used: just scan again.
    rejecting_peer = false;
    state = SCANNING;
    if(Bluefruit.Scanner.start(0)) return;
  }
  link_lost = true;            // see link_lost_task()
}


void ble_pairing_complete_callback(uint16_t conn_handle, uint8_t auth_status)
{
  BLEConnection* conn = Bluefruit.Connection(conn_handle);

  if (auth_status != BLE_GAP_SEC_STATUS_SUCCESS)
  {
    DBG_ERROR(BLE, "Pairing...FAILED\n");

    // disconnect
    if(conn) conn->disconnect();
    return;
  }

  DBG_INFO(BLE, "Pairing...OK\n");

  ble_discovery(conn_handle);
}



void ble_connection_secured_callback(uint16_t conn_handle)
{
  BLEConnection* conn = Bluefruit.Connection(conn_handle);
  if(!conn) return;          // already lost

  if ( !conn->secured() )
  {
    // It is possible that connection is still not secured by this time.
    // This happens (central only) when we try to encrypt connection using stored bond keys
    // but peer reject it (probably it remove its stored key).
    // Therefore we will request an pairing again --> callback again when encrypted
    DBG_INFO(BLE, "Not secured - request pairing\n");
    conn->requestPairing();
  }
  else
  {
    DBG_INFO(BLE, "Secured...\n");
    if(conn->bonded())
    {

      BLEConnection* conn = Bluefruit.Connection( conn_handle );
      bond_keys_t key;
      conn->loadBondKey(&key);

      uint8_t klen = key.own_enc.enc_info.ltk_len;
      uint8_t kauth= key.own_enc.enc_info.auth;
      uint8_t klesc= key.own_enc.enc_info.lesc;
      DBG_TRACE(BLE, "-LTK[%d:%d:%d]: 0x",klen,kauth,klesc);
      for(int t=klen-1; t>=0; --t)
      {
        DBG_MORE(TRACE, BLE, "%02X",key.own_enc.enc_info.ltk[t]);
      }
      DBG_MORE(TRACE, BLE, "\n");


      ble_discovery(conn_handle);
    }
  }
}



void ble_reportCallback(BLEClientCharacteristic* chr, uint8_t* data, uint16_t len)
{
  BLEClientHIDReportCharacteristic* report_chr= (BLEClientHIDReportCharacteristic*)chr;
  hid_report_t report;
  //TODO filter reports
  DBG_TRACE(BLE, "notif: %d - %d: ", report_chr->reportId(), report_chr->reportType());
  for(int t=0; t<len; ++t) DBG_MORE(TRACE, BLE, "%02X ", data[t]);
  DBG_MORE(TRACE, BLE, "\n");

  if(state!=RUNNING || len>=MAX_REPORT_PAYLOAD) {
    DBG_TRACE(BLE, "notif ignored\n");
    return;
  }

  report.id = report_chr->reportId();
  report.type = report_chr->reportType();
  report.len = len;
  report.received_us = micros();

  if(report.id == 7 && report.type == 1 && len >= 2) {
    sed_set_battery(data[0], data[1]);
  }
  memcpy(report.payload, data, len);
  xQueueSend(msg_queue, &report, 10*portTICK_PERIOD_MS);
}





static bool sed_authentication(void)
{
  challenge_t token;
  challenge_t challenge;

  // Clear challenge FSM
  
  token.id=0;
  token.value=0;
  DBG_DEBUG(BLE_SED, "Resetting Auth FSM   : %02X - %08lX%08lX\n", token.id, token.dwords[1], token.dwords[0]);
  delay(40);
  auth_feature_report->write_resp(&token, sizeof(challenge_t));

  
  delay(40);
  auth_feature_report->read(&challenge, sizeof(challenge_t));
  DBG_DEBUG(BLE_SED, "Reading kbd challenge: %02X - %08lX%08lX\n", challenge.id, challenge.dwords[1], challenge.dwords[0]);
  if(challenge.id!=0)
  {
    return false;
  }

  token.id= 1;
  token.value=0;
  DBG_DEBUG(BLE_SED, "Sending our challenge: %02X - %08lX%08lX\n", token.id, token.dwords[1], token.dwords[0]);
  delay(40);
  auth_feature_report->write_resp(&token, sizeof(challenge_t));

  
  delay(40);
  auth_feature_report->read(&token, sizeof(challenge_t));
  DBG_DEBUG(BLE_SED, "Reading kbd response : %02X - %08lX%08lX\n", token.id, token.dwords[1], token.dwords[0]);
  if(token.id!=2)
  {
    return false;
  }

  challenge.id = 3;
  challenge.value = compute_auth(challenge.value);
  DBG_DEBUG(BLE_SED, "Sending our response : %02X - %08lX%08lX\n", challenge.id, challenge.dwords[1], challenge.dwords[0]);
  delay(40);
  auth_feature_report->write_resp(&challenge, sizeof(challenge_t));

  delay(40);
  auth_feature_report->read(&token, sizeof(challenge_t));
  DBG_DEBUG(BLE_SED, "Reading Auth result  : %02X - %08lX%08lX\n", token.id, token.dwords[1], token.dwords[0]);
  if(token.id!=4)
  {
    return false;
  }
  return true;
}

void reset_mcu(uint32_t gpregret)
{
  DBG_FLUSH();

  // disable SD
  sd_softdevice_disable();

  // Disable all interrupts
  NVIC->ICER[0]=0xFFFFFFFF;
  NVIC->ICPR[0]=0xFFFFFFFF;
#if defined(__NRF_NVIC_ISER_COUNT) && __NRF_NVIC_ISER_COUNT == 2
  NVIC->ICER[1]=0xFFFFFFFF;
  NVIC->ICPR[1]=0xFFFFFFFF;
#endif

  NRF_POWER->GPREGRET = gpregret;

  NVIC_SystemReset();

  // maybe yield ?
  while(1) {}
}


// Note: printf() is retargeted by the Adafruit core (cores/nRF5/main.cpp),
// which defines _write() according to CFG_LOGGER (1 = Serial1, see
// platformio.ini). Do not define _write() here: it would clash at link time.




static bool is_rejected_peer(const uint8_t* addr)
{
  for(uint8_t t=0; t<rejected_peers_count; ++t)
  {
    const rejected_peer_t* p = &rejected_peers[t];
    if(memcmp(p->addr, addr, BLE_GAP_ADDR_LEN)==0)
    {
      return p->for_good || millis() - p->since < PEER_RETRY_DELAY_MS;
    }
  }
  return false;
}

// Disconnects the current peer and ignores it, for good or for
// PEER_RETRY_DELAY_MS.
static void reject_peer(uint16_t conn_handle, bool for_good)
{
  rejected_peer_t* p = nullptr;
  for(uint8_t t=0; t<rejected_peers_count; ++t)
  {
    if(memcmp(rejected_peers[t].addr, current_peer, BLE_GAP_ADDR_LEN)==0) p = &rejected_peers[t];
  }
  if(!p)
  {
    p = &rejected_peers[rejected_peers_next];      // the oldest one when full
    rejected_peers_next = (rejected_peers_next+1) % MAX_REJECTED_PEERS;
    if(rejected_peers_count < MAX_REJECTED_PEERS) ++rejected_peers_count;
    memcpy(p->addr, current_peer, BLE_GAP_ADDR_LEN);
  }
  p->for_good = for_good;
  p->since = millis();
  rejecting_peer = true;
  Bluefruit.disconnect(conn_handle);
}
