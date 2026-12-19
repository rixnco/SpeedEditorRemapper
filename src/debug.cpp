#include "debug.h"

#if APP_DEBUG_PORT == DEBUG_PORT_SERIAL1 || APP_DEBUG_PORT == DEBUG_PORT_SERIAL

DebugBuffer DbgBuffer;

// FreeRTOS critical sections are only valid once the scheduler runs:
// traces can be emitted before that (global constructors, or a core where
// setup() runs before vTaskStartScheduler()). Nothing can preempt us then,
// so no protection is needed.
static inline bool dbg_lock(void)
{
  if(xTaskGetSchedulerState() != taskSCHEDULER_RUNNING) return false;
  taskENTER_CRITICAL();
  return true;
}

static inline void dbg_unlock(bool locked)
{
  if(locked) taskEXIT_CRITICAL();
}

#if APP_DEBUG_PORT == DEBUG_PORT_SERIAL1
static void dbg_uart_wake(void);
#else
static inline void dbg_uart_wake(void) {}
#endif

// Called from any task (loop, USB, BLE callbacks): keep the critical
// section short, just a copy into the ring buffer.
size_t DebugBuffer::write(const uint8_t *buffer, size_t size)
{
  const uint32_t cap = APP_DEBUG_BUFFER_SIZE;
  const size_t written = size;
  uint32_t skipped = 0;
  if(size >= cap) {
    // Keep only the end of a huge write.
    skipped = size - (cap - 1);
    buffer += skipped;
    size = cap - 1;
  }

  bool locked = dbg_lock();
  _lost += skipped;
  uint32_t used = (_head - _tail + cap) % cap;
  uint32_t free = cap - 1 - used;
  if(size > free) {
    // Drop the oldest bytes to make room.
    uint32_t drop = size - free;
    _tail = (_tail + drop) % cap;
    _lost += drop;
  }
  uint32_t first = min((uint32_t)size, cap - _head);
  memcpy(_buf + _head, buffer, first);
  memcpy(_buf, buffer + first, size - first);
  _head = (_head + size) % cap;
  dbg_unlock(locked);
  dbg_uart_wake();
  return written;
}

uint32_t DebugBuffer::take(uint8_t *out, uint32_t max)
{
  const uint32_t cap = APP_DEBUG_BUFFER_SIZE;
  bool locked = dbg_lock();
  uint32_t len = min(max, (_head - _tail + cap) % cap);
  uint32_t first = min(len, cap - _tail);
  memcpy(out, _buf + _tail, first);
  memcpy(out + first, _buf, len - first);
  _tail = (_tail + len) % cap;
  dbg_unlock(locked);
  return len;
}

int DebugBuffer::lost_message(char *out, size_t size)
{
  if(_lost == 0) return 0;
  bool locked = dbg_lock();
  uint32_t lost = _lost;
  _lost = 0;
  dbg_unlock(locked);
  return snprintf(out, size, "\r\n[DBG] %lu bytes lost\r\n", (unsigned long)lost);
}

uint32_t DebugBuffer::crash_take(const uint8_t **data)
{
  const uint32_t cap = APP_DEBUG_BUFFER_SIZE;
  uint32_t head = _head, tail = _tail;
  if(head >= cap || tail >= cap) return 0;     // overwritten by the crash
  uint32_t len = (head >= tail) ? head - tail : cap - tail;
  *data = _buf + tail;
  _tail = (tail + len) % cap;
  return len;
}

#endif

#if APP_DEBUG_PORT == DEBUG_PORT_SERIAL1

#define DBG_BAUDRATE          115200
#define DBG_FLUSH_TIMEOUT_MS  2000
#define DBG_TASK_STACK        384      // words

static TaskHandle_t uart_task = nullptr;
static uint8_t chunk[64];              // being sent: the size of Serial1's buffer
static volatile uint32_t chunk_len = 0;

static void dbg_uart_wake(void)
{
  if(uart_task) xTaskNotifyGive(uart_task);
}

// Same priority as the loop, which never sleeps: a lower one would never
// run. It waits for the UART without using the CPU.
static void dbg_uart_task(void*)
{
  while(true)
  {
    char msg[48];
    int lost = DbgBuffer.lost_message(msg, sizeof(msg));
    if(lost > 0) Serial1.write((const uint8_t*)msg, lost);

    // Non zero before the bytes leave the buffer, so that
    // dbg_uart_flush() never sees both empty.
    chunk_len = sizeof(chunk);
    uint32_t len = DbgBuffer.take(chunk, sizeof(chunk));
    chunk_len = len;
    if(len)
    {
      Serial1.write(chunk, len);
      chunk_len = 0;
    }
    else
    {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    }
  }
}

void dbg_uart_begin(void)
{
  Serial1.begin(DBG_BAUDRATE);
  if(!uart_task) xTaskCreate(dbg_uart_task, "dbg", DBG_TASK_STACK, NULL, TASK_PRIO_LOW, &uart_task);
}

void dbg_uart_flush(void)
{
  if(!uart_task) return;
  uint32_t start = millis();
  while((!DbgBuffer.empty() || chunk_len) && millis() - start < DBG_FLUSH_TIMEOUT_MS) delay(1);
  Serial1.flush();
}

// Polls the UART: neither interrupts nor RTOS.
static void crash_send(const uint8_t* data, uint32_t len)
{
  if(len == 0) return;
  NRF_UARTE0->EVENTS_ENDTX = 0;
  NRF_UARTE0->TXD.PTR = (uint32_t)data;
  NRF_UARTE0->TXD.MAXCNT = len;
  NRF_UARTE0->TASKS_STARTTX = 1;
  // About 87 us per byte
  for(uint32_t t=0; t<1000 + len*10 && !NRF_UARTE0->EVENTS_ENDTX; ++t) delayMicroseconds(10);
}

void dbg_uart_crash(const char* msg, uint32_t len)
{
  if(!NRF_UARTE0->ENABLE) return;
  delayMicroseconds(10000);            // end of the transfer in progress
  // The chunk the task had taken. It may have just been sent: better twice
  // than lost.
  crash_send(chunk, min(chunk_len, (uint32_t)sizeof(chunk)));
  const uint8_t* data;
  uint32_t n;
  for(int t=0; t<2 && (n = DbgBuffer.crash_take(&data)) != 0; ++t) crash_send(data, n);
  crash_send((const uint8_t*)msg, len);
  delayMicroseconds(500);              // last byte
}

#elif APP_DEBUG_PORT == DEBUG_PORT_SERIAL

#include <Adafruit_TinyUSB.h>

// Called from loop() only: sends as many traces as Serial can take without
// blocking.
void dbg_usb_drain(void)
{
  // Keep the traces until a terminal is listening.
  if(!Serial || !Serial.dtr()) return;

  char msg[48];
  int lost = DbgBuffer.lost_message(msg, sizeof(msg));
  if(lost > 0) Serial.write((const uint8_t*)msg, lost);

  while(true) {
    int room = Serial.availableForWrite();
    if(room <= 0) return;
    uint8_t chunk[64];
    uint32_t len = DbgBuffer.take(chunk, min((uint32_t)room, (uint32_t)sizeof(chunk)));
    if(len == 0) return;
    Serial.write(chunk, len);
  }
}

#endif
