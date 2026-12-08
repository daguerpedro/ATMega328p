/**
 * @file system.h
 * @author Pedro Daguer
 * @brief Gerencia os periféricos, dispositivos internos e externos, interrupções entre outros.
 * @version 1.0.0
 * @date 2026-12-01
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#pragma once

#include <ff.h>
#include <avr/pgmspace.h>

#include "drivers/ds1302.hpp"
#include "drivers/encoder.hpp"
#include "drivers/dht11.hpp"
#include "drivers/SSD1306.hpp"

/// @brief Singleton, Implementação híbrida baseada em Eventos e Máquina de Estádos pequena.
class System
{
public:
    void startDevices();
    void startPeripherals();

    void run();

    /// @brief Levanta a flag de atualização do RTC.
    inline void requestRTC() { fRequestRTC = true; }
    
    /// @brief Levanta a flag de amostragem.
    inline void requestSample() { fRequestSample = true; };

    /// @brief Levanta a flag do atualização do encoder.
    inline void updateEncoder() { encoder.update(); };
    
    /// @brief Levanta a flag de amostragem da key do encoder.
    inline void sampleEncoderKey() { encoder.sampleKey(); }

private:
    struct RTCData
    {
        uint16_t ano;
        uint8_t  mes;
        uint8_t  dia;
        uint8_t  hora;
        uint8_t  min;
        uint8_t  sec;
    };

    enum SCREEN : uint8_t
    {
        SENSORS,
        CONFIG
    };

    void loadCSV();
    void loadCfg();

    void writeCfg();
    void writeRecord(const char *logMessage, unsigned degrees = 0, unsigned decimals = 0);

    void checkFlags();

    void sampleRoutine();
    void inputRoutine();
    void rtcRoutine();

    void raiseError();
    
    void drawScreen();
    void drawSensors();
    void drawConfig();
    void drawSplash();

    bool            rtcRunning      = false;
    bool            rtcTimeValid    = false;
    bool            sdRunning       = false;
    
    Ds1302          rtc;
    DHT11           dht11;
    Encoder         encoder;
    SSD1306         display;

    FRESULT         sdResult;
    DHT11::Result   dhtInitResult   = DHT11::Result::NotInitialized;
    DHT11::Result   dhtSampleResult = DHT11::Result::OK;

    RTCData         rtcBuffer{ 2026, 1, 1, 0, 0, 0 };
    DHT11::Data     dhtBuffer{};

    volatile bool   fRequestRTC     = false;
    volatile bool   fRequestSample  = false;
    
    bool            rtcRequested    = false;
    bool            tickRequested   = false;
    bool            sampleRequested = false;
    bool            updateScreen    = false;
    
    SCREEN          activeScreen    = SCREEN::SENSORS;

    bool            unitSelected    = true;
    bool            fahrenheit      = false;
private:
    System() : rtc(), dht11(), encoder() {};
    ~System() = default;

public:
    /// @brief Acessar o singleton system
    /// @return Instancia do System
    static System &getInstance() 
    { 
        static System sys; 
        return sys; 
    };

    System(const System &) = delete;
    System &operator=(const System &) = delete;
    
    DWORD fatTimestamp()
    {
        constexpr DWORD fallback = (DWORD(2026 - 1980) << 25) | (DWORD(1) << 21) | (DWORD(1) << 16);

        uint16_t ano;
        uint8_t mes, dia, hora, minuto, segundo;

        if (!rtcRunning || !rtc.getDate(&ano, &mes, &dia) || !rtc.getTime(&hora, &minuto, &segundo))
            return fallback;
        
        return (DWORD(ano - 1980) << 25)
             | (DWORD(mes)        << 21)
             | (DWORD(dia)        << 16)
             | (DWORD(hora)       << 11)
             | (DWORD(minuto)     << 5)
             |  DWORD(segundo / 2);
    };
};
