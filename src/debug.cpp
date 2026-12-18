#include "debug.h"

#if CFG_DEBUG_PORT == DEBUG_PORT_SERIAL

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

// Called from any task (loop, USB, BLE callbacks): keep the critical
// section short, just a copy into the ring buffer.
size_t DebugBuffer::write(const uint8_t *buffer, size_t size)
{
  const uint32_t cap = CFG_DEBUG_BUFFER_SIZE;
  if(size >= cap) {
    // Keep only the end of a huge write.
    _lost += size - (cap - 1);
    buffer += size - (cap - 1);
    size = cap - 1;
  }

  bool locked = dbg_lock();
  uint32_t used = (_head - _tail + cap) % cap;
  uint32_t free = cap - 1 - used;
  if(size > free) {
    // Drop the oldest bytes to make room.
    uint32_t drop = size - free;
    _tail = (_tail + drop) % cap;
    _lost += drop;
  }
  for(size_t t=0; t<size; ++t) {
    _buf[_head] = buffer[t];
    _head = (_head + 1) % cap;
  }
  dbg_unlock(locked);
  return size;
}

// Called from loop() only.
void DebugBuffer::drain(Adafruit_USBD_CDC &out)
{
  const uint32_t cap = CFG_DEBUG_BUFFER_SIZE;

  // Keep the traces until a terminal is listening.
  if(!out || !out.dtr()) return;

  if(_lost) {
    char msg[48];
    bool locked = dbg_lock();
    uint32_t lost = _lost;
    _lost = 0;
    dbg_unlock(locked);
    int len = snprintf(msg, sizeof(msg), "\r\n[DBG] %lu bytes lost\r\n", (unsigned long)lost);
    out.write((const uint8_t*)msg, len);
  }

  while(true) {
    int room = out.availableForWrite();
    if(room <= 0) return;

    uint8_t chunk[64];
    uint32_t len = 0;
    bool locked = dbg_lock();
    while(len < sizeof(chunk) && len < (uint32_t)room && _tail != _head) {
      chunk[len++] = _buf[_tail];
      _tail = (_tail + 1) % cap;
    }
    dbg_unlock(locked);

    if(len == 0) return;
    out.write(chunk, len);
  }
}

#endif
