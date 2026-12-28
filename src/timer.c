/* Programmable Interval Timer: raises IRQ 0 a hundred times per second. */
#include "cpu.h"
#include "io.h"
#include "timer.h"

#define PIT_FREQUENCY 1193182

static volatile uint32_t ticks;

static void on_tick(void) { ticks++; }

void timer_init(void)
{
    uint16_t divisor = PIT_FREQUENCY / TIMER_HZ;
    outb(0x43, 0x36);               /* channel 0, low + high byte, mode 3 */
    outb(0x40, divisor & 0xFF);
    outb(0x40, divisor >> 8);
    irq_install(0, on_tick);
}

uint32_t timer_ticks(void) { return ticks; }
