#include "hlvd.h"
#include "pic_header.h"

/* ************************************************************************** */

// Turn the HLVD module on or off
void hlvd_enable(void) { HLVDCON0bits.EN = 1; }
void hlvd_disable(void) { HLVDCON0bits.EN = 0; }

/* -------------------------------------------------------------------------- */

// Turn the HLVD interrupt source on or off
void hlvd_interrupt_enable(void) { PIE0bits.HLVDIE = 1; }
void hlvd_interrupt_disable(void) { PIE0bits.HLVDIE = 0; }

// Clear the HLVD interrupt flag
void hlvd_interrupt_clear(void) { PIR0bits.HLVDIF = 0; }

/* -------------------------------------------------------------------------- */

void hlvd_set_trigger_direction(trigger_direction_t direction) {
    // Changing INTH, INTL or SEL while enabled can generate false events.
    unsigned char enabled = HLVDCON0bits.EN;
    hlvd_disable();
    switch (direction) {
    case OFF:
        HLVDCON0bits.INTH = 0;
        HLVDCON0bits.INTL = 0;
        break;
    case WHEN_ABOVE:
        HLVDCON0bits.INTH = 1;
        HLVDCON0bits.INTL = 0;
        break;
    case WHEN_BELOW:
        HLVDCON0bits.INTH = 0;
        HLVDCON0bits.INTL = 1;
        break;
    case BOTH:
        HLVDCON0bits.INTH = 1;
        HLVDCON0bits.INTL = 1;
        break;
    }
    if (enabled) {
        hlvd_enable();
    }
}

/* -------------------------------------------------------------------------- */

void hlvd_set_trip_point(trip_point_t voltage) {
    unsigned char enabled = HLVDCON0bits.EN;
    hlvd_disable();
    HLVDCON1bits.SEL = voltage;

    // During initial setup the reference is off and RDY cannot be expected.
    if (enabled) {
        hlvd_enable();
        while (!HLVDCON0bits.RDY) {
            // Wait for the new threshold to stabilize.
        }
    }
}