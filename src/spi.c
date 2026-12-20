#include "spi.h"
#include "os/system_time.h"
#include "pic_header.h"

/* ************************************************************************** */

void spi1_init(spi_config_t config) {
    SPI1CON0bits.BMODE = 1; // Bit-Length Mode Select

    SPI1CON1bits.CKE = 0;  // Output data changes on transition from
                           // idle to active clock state
    SPI1CON1bits.CKP = 1;  // Idle state for SCK is high level
    SPI1CON1bits.FST = 0;  // Delay to first SCK will be at least ½ baud period
    SPI1CON1bits.SSP = 1;  // SS is active-low
    SPI1CON1bits.SDOP = 0; // SDO is active-high

    SPI1CON2bits.SSET = 0; // SS(out) is driven to the active state while the
                           // transmit counter is not zero
    SPI1CON2bits.TXR = 1;  // TxFIFO data is required for a transfer
    SPI1CON2bits.RXR = 0;  // Received data is not stored in the FIFO

    SPI1BAUD = 7; // Divide the clock source by 16(FOSC/(2*(BAUD+1)))

    SPI1CLK = 0; // FOSC

    SPI1CON0bits.MST = 1; // Set as bus master
    SPI1CON0bits.EN = 1;  // Enable SPI module
}

/* ************************************************************************** */

static spi_device_t deviceRegistry[MAX_SPI_DEVICES];
static uint8_t devices = 0;

uint8_t spi1_register_device(spi_device_t device) {
    if (devices >= MAX_SPI_DEVICES ||
        (device.slaveSelect.useHardware && !device.slaveSelect.pin)) {
        return SPI_INVALID_DEVICE;
    }
    deviceRegistry[devices] = device;

    return devices++;
}

#define DEVICE deviceRegistry[deviceID]

static void select_device(uint8_t deviceID) {
    if (DEVICE.slaveSelect.useHardware) {
        pps_unlock();
        SPI1CON1bits.SSP = DEVICE.slaveSelect.polarity;
        SPI1CON2bits.SSET = DEVICE.slaveSelect.enable;
        pps_out_SPI1_SS(DEVICE.slaveSelect.pin);
        pps_lock();
    }
}

static void clear_device_selection(uint8_t deviceID) {
    if (DEVICE.slaveSelect.useHardware) {
        pps_unlock();
        pps_out_LATCH(DEVICE.slaveSelect.pin);
        pps_lock();
    }
}

/* -------------------------------------------------------------------------- */

void spi1_write_byte(uint8_t data) {
    SPI1TXB = data; //
}

uint8_t spi1_read_byte(void) {
    return SPI1RXB; //
}

// CON2 may only change between transfers. The FIFO can be empty while
// the last byte is still on the wire.
static void wait_for_idle(void) {
    while (!SPI1STATUSbits.TXBE || SPI1CON2bits.BUSY) {
    }
}

void spi1_exchange_block(uint8_t deviceID, uint8_t *block, uint8_t size) {
    if (deviceID >= devices || !block || !size) {
        return;
    }
    wait_for_idle();
    select_device(deviceID);

    if (deviceRegistry[deviceID].prehook) {
        deviceRegistry[deviceID].prehook();
    }

    // Raw writes (including prehook commands) discard input. An exchange
    // must store each received byte or RXIF will never arrive.
    wait_for_idle();
    SPI1CON2bits.RXR = 1;
    uint8_t *data = block;
    while (size--) {
        SPI1TCNTL = 1;
        SPI1TXB = *data;
        while (!SPI1RXIF) {
            // wait for byte to finish
        }

        *data++ = SPI1RXB;
    }

    wait_for_idle();
    SPI1CON2bits.RXR = 0;
    if (deviceRegistry[deviceID].posthook) {
        deviceRegistry[deviceID].posthook();
        wait_for_idle();
    }

    clear_device_selection(deviceID);
}