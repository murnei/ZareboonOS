#include "lib/stdio.h"
#include "drivers/mouse.h"
#include "io.h"

static uint8_t packet[3];
static uint8_t packet_index = 0;
static mouse_event_t mouse_event;
static volatile bool _is_event_mouse = false;

static bool wait_write(void) {
    for (int i = 0; i < 100; i++)
        if (!(inb(0x64) & 0x02)) return true;

    return false;
}

static bool wait_read(void) {
    for (int i = 0; i < 100; i++)
        if (inb(0x64) & 0x01) return true;

    return false;
}

void mouse_init(void) {
    if (!wait_write()) return;
    outb(0x64, 0xA8);

    if (!wait_write()) return;
    outb(0x64, 0x20);

    if (!wait_read()) return;
    uint8_t config = inb(0x60);

    config |=  (1 << 1);
    config &= ~(1 << 5);

    if (!wait_write()) return;
    outb(0x64, 0x60);

    if (!wait_write()) return;
    outb(0x60, config);

    if (!wait_write()) return;
    outb(0x64, 0xD4);

    if (!wait_write()) return;
    outb(0x60, 0xF4);

    if (!wait_read()) return;
    uint8_t response = inb(0x60);

    if (response != 0xFA) {
        return;
    }
}

void mouse_handler(void) {
    uint8_t data = inb(0x60);

    if (packet_index == 0 && !(data & 0x08))
        return;

    packet[packet_index++] = data;

    if (packet_index == 3) {
        packet_index = 0;
        mouse_event.button = packet[0] & 0x07;
        mouse_event.dx = (int8_t)packet[1];
        mouse_event.dy = -(int8_t)packet[2];

        _is_event_mouse = true;
    }
}

bool is_mouse_event(void) {
    return _is_event_mouse;
}

void get_mouse_event(mouse_event_t* event) {
    if (!event || !_is_event_mouse)
        return;

    cli();
    *event = mouse_event;
    _is_event_mouse = false;
    sti();
    hlt();
}
