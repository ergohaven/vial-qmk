// SPDX-License-Identifier: GPL-2.0-or-later
#include "phenom_lcd.h"
#include "gpio.h"
#include "wait.h"
#include "spi_master.h"
#include "hal.h"
#include "timer.h"
#include <string.h>
#ifdef CONSOLE_ENABLE
#    include "debug.h"
#    include "print.h"
#    include "timer.h"
#    include "keyboard.h"
#    include "usb_util.h"
#endif

void phenom_lcd_probe_observe(uint32_t a, uint32_t b, bool accepted) {
#ifdef CONSOLE_ENABLE
    // Per-half, per-boot budget. Do not consume it before post_init enables debug.
    // This is local QMK console only; peer output is NOT forwarded over split RPC.
    static uint8_t emitted;
    static uint32_t last_log;
    if (!debug_enable || emitted >= 8) return;
    uint32_t now=timer_read32();
    if (emitted && (uint32_t)(now-last_log) < 1000u) return;
    last_log=now;
    ++emitted;
    // NO_DATA describes only both uniform raw words (0 / FF), not an
    // electrical diagnosis. A nonuniform reply remains unexpected/mismatched.
    bool a_blank=a==0 || a==0xffffffu, b_blank=b==0 || b==0xffffffu;
    const char *result=accepted ? "ACCEPT" : (a_blank && b_blank) ? "NO_DATA" : a!=b ? "MISMATCH" : "UNEXPECTED";
    uprintf("[LCD-ID] side=%c usb=%u master=%u n=%u a=%06lX b=%06lX result=%s\n",
            is_keyboard_left()?'L':'R', (unsigned)usb_connected_state(),
            (unsigned)is_keyboard_master(), (unsigned)emitted,
            (unsigned long)a, (unsigned long)b, result);
#else
    (void)a; (void)b; (void)accepted;
#endif
}

#ifdef PHENOM_LCD_SM62_INPUT_SERVICE
uint32_t phenom_lcd_refresh_clock_us(void) { return TIMER->TIMERAWL; }
#endif
static bool spi_ready, pwm_ready;
#ifdef PHENOM_LCD_ADC0_MARKER
// Mainloop/early-init only. One digital read per 10ms, 40ms stable level.
// Unsigned elapsed time handles timer wrap. No delays, ADC, RPC or writes.
static bool marker_started, marker_valid, marker_candidate, marker_stable;
static uint32_t marker_sample_time, marker_candidate_time;
bool phenom_lcd_marker_present(void) {
    uint32_t now=timer_read32();
    if(!marker_started) {
        gpio_set_pin_input_high(26); // Existing software mapping; never output.
        marker_started=true;
        marker_candidate=!gpio_read_pin(26);
        marker_sample_time=marker_candidate_time=now;
    } else if((uint32_t)(now-marker_sample_time)>=10u) {
        marker_sample_time=now;
        bool present=!gpio_read_pin(26);
        if(present!=marker_candidate) {
            marker_candidate=present;
            marker_candidate_time=now;
        } else if((uint32_t)(now-marker_candidate_time)>=40u) {
            marker_stable=marker_candidate;
            marker_valid=true;
        }
    }
    // Unknown startup excludes encoder pins, but detector waits for validity.
    return !marker_valid || marker_stable;
}
bool phenom_lcd_marker_ready(void) { return marker_valid; }
// First sampled from the early encoder guard, after QMK timer_init().
// keyboard_pre_init_user() runs before timer_init() resets the epoch.
#endif
void phenom_lcd_ordinary_release(void) {
    // Sensors run synchronously in the same mainloop and have already been
    // marked unavailable/uninitialized by the detector. PMW is bit-banged;
    // I2C uses independent GP20/21, not LCD pins. Drop all shared GPIO owners.
    phenom_lcd_bus_release();
    gpio_set_pin_input(8); gpio_set_pin_input(9);
    gpio_set_pin_input(23); gpio_set_pin_input(24);
}
void phenom_lcd_output(uint8_t pin, bool high) {
    gpio_write_pin(pin,high); // preload before enabling output: no unwanted edge
    gpio_set_pin_output(pin);
}
void phenom_lcd_input(uint8_t pin) {gpio_set_pin_input(pin);}
bool phenom_lcd_read(uint8_t pin) {return gpio_read_pin(pin);}
void phenom_lcd_delay_us(uint16_t us) {wait_us(us);}
void phenom_lcd_bus_release(void) {
    // Each synchronous TX already stopped SPI and released its mutex.
    // spi_ready describes pad setup only, not ownership of a live transaction.
    spi_ready=false;
    gpio_set_pin_input(10); gpio_set_pin_input(11);
    gpio_set_pin_input(8); gpio_set_pin_input(9);
}

#if defined(KEYBOARD_ergohaven_phenom_micro_rev1) && defined(PHENOM_LCD_QP_REFRESH)
/* Micro's LCD is the sole hardware SPI1 client. Other connector owners use
 * GPIO or I2C. Take two private HAL-allocated DMA channels, without the SPI
 * HAL's unbounded blocking wait/abort. Poll completion with the thread asleep. */
static const rp_dma_channel_t *lcd_rx_dma, *lcd_tx_dma;
static bool lcd_dma_quarantined;
static uint8_t lcd_dma_data[1024], lcd_dma_sink;

static bool lcd_release_reset(uint32_t mask) {
    RESETS->RESET &= ~mask;
    const uint32_t start = TIMER->TIMERAWL;
    while ((RESETS->RESET_DONE & mask) != mask) {
        if ((uint32_t)(TIMER->TIMERAWL - start) >= 500u) return false;
    }
    return true;
}

static bool lcd_dma_begin(bool data) {
    if (lcd_dma_quarantined || !phenom_lcd_owned()) return false;
    if (!lcd_tx_dma || !lcd_rx_dma) {
        if (!lcd_release_reset(RESETS_ALLREG_DMA)) return false;
        if (!lcd_rx_dma) lcd_rx_dma = dmaChannelAlloc(RP_DMA_CHANNEL_ID_ANY, RP_IRQ_SPI1_PRIORITY, NULL, NULL);
        if (!lcd_tx_dma) lcd_tx_dma = dmaChannelAlloc(RP_DMA_CHANNEL_ID_ANY, RP_IRQ_SPI1_PRIORITY, NULL, NULL);
        if (!lcd_rx_dma || !lcd_tx_dma) return false;
        dmaChannelDisableInterruptX(lcd_rx_dma);
        dmaChannelDisableInterruptX(lcd_tx_dma);
    }
    if (!spi_ready) {
        phenom_lcd_output(9, true);
        RESETS->RESET |= RESETS_ALLREG_SPI1;
        if (!lcd_release_reset(RESETS_ALLREG_SPI1)) return false;
        SPI1->SSPCR0 = SPI_SSPCR0_DSS_8BIT | SPI_SSPCR0_SPO | SPI_SSPCR0_SPH;
        SPI1->SSPCPSR = 8; // Keep Phenom's mode 3 and clock, not the SM62 pinout/divider.
        SPI1->SSPCR1 = SPI_SSPCR1_SSE;
        palSetPadMode(PAL_PORT(10),PAL_PAD(10),PAL_MODE_ALTERNATE_SPI);
        palSetPadMode(PAL_PORT(11),PAL_PAD(11),PAL_MODE_ALTERNATE_SPI);
        spi_ready = true;
    }
    phenom_lcd_output(8, data);
    gpio_write_pin(9, false);
    SPI1->SSPDMACR = SPI_SSPDMACR_RXDMAE | SPI_SSPDMACR_TXDMAE;
    return true;
}

static bool lcd_dma_busy(void) {
    return dmaChannelIsBusyX(lcd_tx_dma) || dmaChannelIsBusyX(lcd_rx_dma);
}

static void lcd_dma_end(bool ok) {
    gpio_write_pin(9, true);
    SPI1->SSPDMACR = 0;
    if (ok) return;
    SPI1->SSPCR1 = 0;
    spi_ready = false;
    dmaChannelSuspendX(lcd_tx_dma);
    dmaChannelSuspendX(lcd_rx_dma);
    const uint32_t mask = lcd_tx_dma->chnmask | lcd_rx_dma->chnmask;
    if (lcd_dma_busy()) {
        lcd_tx_dma->dma->SET.CHAN_ABORT = mask;
        const uint32_t start = TIMER->TIMERAWL;
        while (lcd_dma_busy() || (lcd_tx_dma->dma->CHAN_ABORT & mask)) {
            if ((uint32_t)(TIMER->TIMERAWL - start) >= 1000u) {
                // Never reuse channels or their private buffers without proof
                // of quiescence. Leave the display dark; keyboard is still live.
                lcd_dma_quarantined = true;
                return;
            }
            chThdSleepMicroseconds(80);
        }
    }
    // RP2040 E13: abort can raise a late completion IRQ. Neither channel has
    // its interrupt enabled; clear their raw flags only after quiescence.
    lcd_tx_dma->dma->INTR = mask;
}

static bool lcd_dma_send(const uint8_t *bytes, uint16_t count, uint32_t start, uint32_t budget) {
    const uint32_t clear_errors = DMA_CTRL_TRIG_READ_ERROR | DMA_CTRL_TRIG_WRITE_ERROR;
    while (count) {
        if ((uint32_t)(TIMER->TIMERAWL - start) >= budget) return false;
        const uint16_t chunk = count > sizeof(lcd_dma_data) ? sizeof(lcd_dma_data) : count;
        // A faulting DMA never retains a pointer into LVGL or a caller's stack.
        memcpy(lcd_dma_data, bytes, chunk);
        lcd_rx_dma->dma->INTR = lcd_rx_dma->chnmask | lcd_tx_dma->chnmask;
        dmaChannelSetSourceX(lcd_rx_dma, (uintptr_t)&SPI1->SSPDR);
        dmaChannelSetDestinationX(lcd_rx_dma, (uintptr_t)&lcd_dma_sink);
        dmaChannelSetCounterX(lcd_rx_dma, chunk);
        dmaChannelSetModeX(lcd_rx_dma, DMA_CTRL_TRIG_TREQ_SPI1_RX | clear_errors);
        dmaChannelSetSourceX(lcd_tx_dma, (uintptr_t)lcd_dma_data);
        dmaChannelSetDestinationX(lcd_tx_dma, (uintptr_t)&SPI1->SSPDR);
        dmaChannelSetCounterX(lcd_tx_dma, chunk);
        dmaChannelSetModeX(lcd_tx_dma, DMA_CTRL_TRIG_TREQ_SPI1_TX | DMA_CTRL_TRIG_INCR_READ | clear_errors);
        dmaChannelEnableX(lcd_rx_dma);
        dmaChannelEnableX(lcd_tx_dma);
        for (;;) {
            if ((uint32_t)(TIMER->TIMERAWL - start) >= budget) return false;
            if ((lcd_rx_dma->channel->CTRL_TRIG | lcd_tx_dma->channel->CTRL_TRIG) & DMA_CTRL_TRIG_AHB_ERROR) return false;
            uint32_t status = SPI1->SSPSR;
            if (!lcd_dma_busy() && !lcd_rx_dma->channel->TRANS_COUNT && !lcd_tx_dma->channel->TRANS_COUNT &&
                (status & SPI_SSPSR_TFE) && !(status & SPI_SSPSR_BSY)) break;
            chThdSleepMicroseconds(80);
        }
        bytes += chunk;
        count -= chunk;
    }
    return true;
}

bool phenom_lcd_tx(bool data, const uint8_t *bytes, uint16_t count) {
    if (!bytes || !count || count > 560 || !lcd_dma_begin(data)) return false;
    const bool ok = lcd_dma_send(bytes, count, TIMER->TIMERAWL, 2000u);
    lcd_dma_end(ok);
    return ok;
}

bool phenom_lcd_tx_strip(const uint8_t window[11], const uint8_t *pixels, uint16_t count) {
    if (!window || !pixels || !count || count > 2u * PHENOM_LCD_STRIP_MAX_PIXELS || !lcd_dma_begin(false)) return false;
    const uint32_t start = TIMER->TIMERAWL;
    const uint32_t budget = 3000u + ((count + 11u) * 64u + 124u) / 125u;
    const uint8_t *const segments[] = {window, window + 1, window + 5, window + 6, window + 10, pixels};
    const uint16_t lengths[] = {1, 4, 1, 4, 1, count};
    bool ok = true;
    for (unsigned i = 0; i < 6 && ok; ++i) {
        if (i) gpio_write_pin(8, (i & 1u) != 0);
        ok = lcd_dma_send(segments[i], lengths[i], start, budget);
    }
    lcd_dma_end(ok);
    return ok;
}
#else
static bool phenom_lcd_tx_fifo(const uint8_t *bytes, uint16_t count, uint32_t start, uint32_t budget_us) {
    // RP2040 SPIv1's blocking spiSend waits forever for its DMA IRQ and
    // this HAL has no usable abort. No DMA starts here. Drain the RX FIFO
    // (even with no MISO pin) and wait for the physical shifter before CS.
    uint16_t sent = 0, received = 0;
    while ((uint32_t)(TIMER->TIMERAWL - start) < budget_us) {
        uint32_t flags = SPID1.spi->SSPSR;
        if (received < sent && (flags & SPI_SSPSR_RNE)) {
            (void)SPID1.spi->SSPDR;
            ++received;
        }
        if (sent < count && sent - received < 8 && (flags & SPI_SSPSR_TNF)) {
            SPID1.spi->SSPDR = bytes[sent++];
        } else if (received == count && (flags & SPI_SSPSR_TFE) && !(flags & SPI_SSPSR_BSY)) {
            return true;
        }
    }
    return false;
}
static bool phenom_lcd_tx_begin(bool data) {
    if(!phenom_lcd_owned()) return false;
    if(!spi_ready) {
        // Rebind explicitly after every bit-bang/PMW owner. spi_init's one-shot
        // flag alone cannot restore pads after a GPIO turnaround.
        palSetPadMode(PAL_PORT(10),PAL_PAD(10),PAL_MODE_ALTERNATE_SPI);
        palSetPadMode(PAL_PORT(11),PAL_PAD(11),PAL_MODE_ALTERNATE_SPI);
        spi_ready=true;
    }
    phenom_lcd_output(8,data); // GP8 is DC, NEVER MISO.
    // Match SM62's ST7789 clock polarity and phase without raising bus speed.
    return spi_start(9,false,3,8);
}
bool phenom_lcd_tx(bool data, const uint8_t *bytes, uint16_t count) {
    if(!bytes || !count || count>560 || !phenom_lcd_tx_begin(data)) return false;
    bool ok=phenom_lcd_tx_fifo(bytes,count,TIMER->TIMERAWL,1000u);
    spi_stop(); return ok;
}

bool phenom_lcd_tx_strip(const uint8_t window[11], const uint8_t *pixels, uint16_t count) {
    if (!window || !pixels || !count || count > 2u * PHENOM_LCD_STRIP_MAX_PIXELS || !phenom_lcd_tx_begin(false)) return false;
    // One CS assertion and one shared polling deadline. A completed FIFO
    // segment includes an idle shifter, so D/C never changes mid-byte.
    const uint32_t start = TIMER->TIMERAWL;
    // At 125 MHz / 8, a full reference band takes ~6.9 ms on the wire.
    // Budget all bytes, including the window; retain 1 ms polling slack.
#ifdef PHENOM_LCD_QP_REFRESH
    const uint32_t budget_us = 1000u + ((count + 11u) * 64u + 124u) / 125u;
#else
    const uint32_t budget_us = 1000u;
#endif
    const uint8_t *const segments[] = {window, window + 1, window + 5, window + 6, window + 10, pixels};
    const uint16_t lengths[] = {1, 4, 1, 4, 1, count};
    bool ok = true;
    for (unsigned i = 0; i < 6 && ok; ++i) {
        if (i) gpio_write_pin(8, (i & 1u) != 0);
        ok = phenom_lcd_tx_fifo(segments[i], lengths[i], start, budget_us);
    }
    spi_stop();
    return ok;
}
#endif
void phenom_lcd_backlight(uint8_t percent) {
    if(!phenom_lcd_owned()) return;
    if(!pwm_ready) {
        static const PWMConfig config={
            .frequency=1000000, .period=1000, .callback=NULL,
            .channels={{PWM_OUTPUT_ACTIVE_HIGH,NULL},{PWM_OUTPUT_DISABLED,NULL}}
        };
        pwmStart(&PWMD4,&config); pwm_ready=true;
    }
    // RP2040 GP24 = PWM slice 4 A, not SM62's slice 3 B.
    palSetPadMode(PAL_PORT(24),PAL_PAD(24),PAL_MODE_ALTERNATE_PWM | PAL_RP_PAD_DRIVE4 | PAL_RP_GPIO_OE);
    pwmEnableChannel(&PWMD4,0,(percent>100?100:percent)*9u);
}
