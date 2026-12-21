#include "interrupt.h"
#include "pic_header.h"

/* ************************************************************************** */

static unsigned char criticalDepth;
static unsigned char savedGIE;

void begin_critical_section(void) {
    // XC8 2.45 can overlay a local copy of GIE with the live argument
    // of an indirect caller (UARTx_tx_char). Branch before masking instead.
    if (INTCON0bits.GIE) {
        INTCON0bits.GIE = 0;
        if (criticalDepth == 0) {
            savedGIE = 1;
        }
    } else if (criticalDepth == 0) {
        savedGIE = 0;
    }
    criticalDepth++;
}

void end_critical_section(void) {
    if (criticalDepth && --criticalDepth == 0) {
        INTCON0bits.GIE = savedGIE;
    }
}

/* ************************************************************************** */

void interrupt_init(void) {
    INTCON0bits.GIE = 0;
    INTCON0bits.IPEN = 0; // Disable priority levels on interrupts

    // Disable every source. Leave pending flags to the peripheral drivers.
    PIE0 = 0x0;
    PIE1 = 0x0;
    PIE2 = 0x0;
    PIE3 = 0x0;
    PIE4 = 0x0;
    PIE5 = 0x0;
    PIE6 = 0x0;
    PIE7 = 0x0;
    PIE8 = 0x0;
    PIE9 = 0x0;
    PIE10 = 0x0;
#ifdef PIE11
    PIE11 = 0x0;
    PIE12 = 0x0;
    PIE13 = 0x0;
    PIE14 = 0x0;
    PIE15 = 0x0;
#endif

    INTCON0bits.GIE = 1;
}

// Providing this function prevents the compiler from complaining about
// "unused reset vectors"
void __interrupt(irq(default), high_priority) default_ISR(void) {
    //
}