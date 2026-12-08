/**
 * @file dht11.hpp
 * @author Pedro Daguer
 * @brief Driver para o sensor de temperatura e umidade DHT11 & KY015 para ATMega328p.
 * @version 1.0.0
 * @date 2026-12-01
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#pragma once

#include <avr/pgmspace.h>
#include "../funsape/peripheral/gpioPin.hpp"

#include <stdint.h>
#include <util/delay.h>
#include <util/atomic.h>

/// @brief Driver para o sensor de temperatura e umidade DHT11 & KY015 para ATMega328p.
class DHT11
{
public:
    DHT11() = default;
    ~DHT11() = default;

    DHT11(const DHT11 &) = delete;
    DHT11 &operator=(const DHT11 &) = delete;

    /// @brief Resultados de operações do DHT11.
    enum class Result : uint8_t
    {
        OK,
        Invalid,
        NotInitialized,
        NoResponse,
        TimeOut,
        ChecksumError
    };

    /// @brief Converte Result em uma string gravada em progmem.
    /// @param res DHT11::Result de uma operação a ser convertido para string.
    /// @return  String PTSTR.
    static PGM_P ResultString_P(Result res)
    {
        switch (res)
        {
            case Result::OK:                return PSTR("OK");
            case Result::Invalid:           return PSTR("Invalid");
            case Result::NotInitialized:    return PSTR("Not initialized");
            case Result::NoResponse:        return PSTR("No response");
            case Result::TimeOut:           return PSTR("Timeout");
            case Result::ChecksumError:     return PSTR("Checksum error");
        }

        return PSTR("Unknown");
    }

    /// @brief Estrutura de dados de Temperatura e Umidade.
    struct Data
    {
        uint8_t humidity;
        uint8_t humidityDecimal;
        uint8_t temperature;
        uint8_t temperatureDecimal;
    };

    /// @brief Inicia o DHT11.
    /// @param port Registrador associado à porta de dados do DHT11.
    /// @param pinIndex Pino associado ao DHT11.
    /// @return Resultado de inicialização.
    Result init(ioRegAddress_t port, PinIndex pinIndex)
    {
        if (static_cast<uint8_t>(pinIndex) >= 8 || m_gpio.isInitialized() || !m_gpio.init(port, pinIndex))
            return Result::Invalid;

        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            m_gpio.setMode(PinMode::INPUT_PULLED_UP); // Input Internal pull-up
        }

        return Result::OK;
    }

    /// @brief Amostra a temperatura e umidade.
    /// @param out Buffer de saída.
    /// @return Resultado da amostragem.
    Result read(Data &out)
    {
        if (!m_gpio.isInitialized())
            return Result::NotInitialized;

        // 5.2 - MCU Sends out Start Signal to DHT
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            m_gpio.low();
            m_gpio.setMode(PinMode::OUTPUT_PUSH_PULL);
        }
        _delay_ms(20);

        uint8_t data[5] = {};
        Result result = Result::OK;

        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            // Release DATA line.
            m_gpio.setMode(PinMode::INPUT_PULLED_UP); // Internal pull-up.

            // 5.3 - DHT Responses to MCU
            // |------ Handshake ------|
            if (!waitLevel(true) || !waitLevel(false)) // HIGH: 20-40us
                result = Result::NoResponse;
            else if (!waitLevel(true) || !waitLevel(false)) // LOW: 80us | HIGH: 80us
                result = Result::TimeOut;
            // |--- End Of Handshake ---|

            else
            {
                for (uint8_t i = 0; i < 40; ++i) // Receive 40 bits, MSB first.
                {
                    // LOW: 50us
                    if (!waitLevel(true))
                    {
                        result = Result::TimeOut;
                        break;
                    }

                    // Detect bit after edge: HIGH: 26-28us = bit 0; 70us = bit 1
                    _delay_us(40);

                    const bool bit = m_gpio.read();
                    const uint8_t byteIndex = i / 8;

                    data[byteIndex] = (data[byteIndex] << 1) | bit;

                    if (!waitLevel(false))
                    {
                        result = Result::TimeOut;
                        break;
                    }
                }

                // End of transmission.
                if (result == Result::OK && !waitLevel(true))
                    result = Result::TimeOut;
            }
        }

        if (result != Result::OK)
            return result;

        // Checksum validation.
        if (static_cast<uint8_t>(data[0] + data[1] + data[2] + data[3]) != data[4])
        {
            return Result::ChecksumError;
        }

        out = Data{data[0], data[1], data[2], data[3]};

        return Result::OK;
    }

private:
    GpioPin m_gpio;

    inline bool waitLevel(bool high)
    {
        uint8_t timeout = 120;

        while (m_gpio.read() != high)
        {
            if (--timeout == 0)
                return false;

            _delay_us(1);
        }

        return true;
    }
};
