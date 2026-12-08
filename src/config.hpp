/**
 * @file config.hpp
 * @author Pedro Daguer
 * @brief Configurações dos periféricos e dispositivos internos/externos.
 * @version 1.0.0
 * @date 2026-12-01
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#pragma once

#include <stdint.h>
#include <avr/io.h>

#include "funsape/peripheral/pcint0.hpp"

/// @brief Configurações dos periféricos e dispositivos internos/externos.
namespace Config
{
    constexpr uint8_t               OLED_ADDRESS            = 0x3C;         // A5:SCL  A4:SDA 

    inline const ioRegAddress_t     DHT11_PORT              = &PORTC;
    constexpr PinIndex              DHT11_PIN               = PinIndex::P3; // PINO A3
    constexpr uint16_t              SAMPLE_PERIOD_MS        = 2000;         // 2 Segundos
    constexpr uint16_t              SAMPLE_TO_SAVE          = 30;           // Salvara 1 acada 30 amostras (a cada 60 segundos) 

    inline const ioRegAddress_t     RTC_PORT                = &PORTD;
    constexpr PinIndex              RTC_CE_PIN              = PinIndex::P5; // PINO D5
    constexpr PinIndex              RTC_CLK_PIN             = PinIndex::P6; // PINO D6
    constexpr PinIndex              RTC_IO_PIN              = PinIndex::P7; // PINO D7
    constexpr uint16_t              RTC_OFFSET_MS           = 1000;         // 1 Segundo

    inline const ioRegAddress_t     ENCODER_PORT            = &PORTB;
    constexpr PinIndex              ENCODER_S1_PIN          = PinIndex::P0; // PINO D8
    constexpr PinIndex              ENCODER_S2_PIN          = PinIndex::P1; // PINO D9
    inline const ioRegAddress_t     ENCODER_KEY_PORT        = &PORTC;
    constexpr PinIndex              ENCODER_KEY_PIN         = PinIndex::P2; // PINO A2
    constexpr uint8_t               ENCODER_KEY_PERIOD_MS   = 1;            // 1 ms
    constexpr bool                  ENCODER_PULL_UP         = true;
    
    constexpr uint8_t               SD_TICK_PERIOD_MS       = 10;         // 10 ms

    constexpr Pcint0::Pin           ENCODER_INTERRUPT_PINS = static_cast<Pcint0::Pin>(
        (1 << static_cast<uint8_t>(ENCODER_S1_PIN)) |
        (1 << static_cast<uint8_t>(ENCODER_S2_PIN))
    );
}
