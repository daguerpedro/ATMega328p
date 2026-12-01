#include <avr/pgmspace.h>

#include "system.h"

#include "config.hpp"
#include "drivers/sdCard.hpp"
#include "funsape/peripheral/timer0.hpp"
#include "funsape/peripheral/timer1.hpp"
#include "funsape/peripheral/timer2.hpp"

#include <ssd1306.h>
#include <ssd1306_fonts.h>
#include <stdio.h>
#include <util/atomic.h>

void System::run()
{
    loadCfg();
    loadCSV();
        
    delayMs(1000);  // Dar um tempo para mostrar SPLASH e para o DHT iniciar

    activeScreen = SCREEN::SENSORS;
    updateScreen = true;

    while (1)
    {
        checkFlags();

        sampleRoutine();
        inputRoutine();
        rtcRoutine();

        drawScreen();
    }
}

void System::raiseError()
{
    if(sdResult != FRESULT::FR_OK)
    {
        snprintf(displayBuffer, sizeof(displayBuffer), "SD: %s", SdCard::ResultString(sdResult));
        ssd1306_printFixed(0, 0, displayBuffer, EFontStyle::STYLE_NORMAL);
        
        writeLog(displayBuffer);
    }

    if(dhtSampleResult != DHT11::Result::OK)
    {
        snprintf(displayBuffer, sizeof(displayBuffer), "DHT: %s", DHT11::ResultString(dhtSampleResult));
        ssd1306_printFixed(0, 24, displayBuffer, EFontStyle::STYLE_NORMAL); 

        writeLog(displayBuffer);
    }

    if(rtcRunning == false)
    {
        writeLog("RTC Não iniiado");
    }

    if(rtcTimeValid == false)
    {
        ssd1306_printFixed(0, 38, "RTC sem leitura", STYLE_NORMAL);
        writeLog("RTC Sem leitura");
    }
}

void System::startDevices()
{
    ssd1306_128x64_i2c_initEx
    (
        -1,
        -1,
        Config::OLED_ADDRESS
    );
    ssd1306_flipVertical(1);
    ssd1306_flipHorizontal(1);
    ssd1306_setFixedFont(ssd1306xled_font6x8);
    drawSplash();
    
    encoder.init
    (
        Config::ENCODER_PORT,
        Config::ENCODER_S1_PIN,
        Config::ENCODER_S2_PIN,
        Config::ENCODER_KEY_PORT,
        Config::ENCODER_KEY_PIN,
        Config::ENCODER_PULL_UP
    );

    dhtInitResult = dht11.init
    (
        Config::DHT11_PORT,
        Config::DHT11_PIN
    );

    rtcRunning = rtc.init
    (
        Config::RTC_PORT,
        Config::RTC_CE_PIN,
        Config::RTC_CLK_PIN,
        Config::RTC_IO_PIN
    ) && rtc.clockStart();

    rtcTimeValid = rtcRunning && rtc.getTime
    (
        &rtcBuffer.hora,
        &rtcBuffer.min,
        &rtcBuffer.sec
    );
}

void System::startPeripherals()
{
    pcint0.init(Config::ENCODER_INTERRUPT_PINS);
    pcint0.activateInterrupt();

    timer0.init(Timer0::Mode::CTC_OCRA, Timer0::ClockSource::PRESCALER_64);
    timer0.setCompareAValue(((F_CPU / 64UL) * Config::ENCODER_KEY_PERIOD_MS / 1000UL) - 1);
    timer0.activateCompareAInterrupt();

    timer1.init(Timer1::Mode::CTC_OCRA, Timer1::ClockSource::PRESCALER_1024);
    timer1.setCompareAValue(((F_CPU / 1024UL) * Config::SAMPLE_PERIOD_MS / 1000UL) - 1);
    timer1.activateCompareAInterrupt();
    timer1.setCompareBValue(((F_CPU / 1024UL) * Config::RTC_OFFSET_MS / 1000UL) - 1);
    timer1.activateCompareBInterrupt();

    timer2.init(Timer2::Mode::CTC_OCRA, Timer2::ClockSource::PRESCALER_1024);
    timer2.setCompareAValue(((F_CPU * Config::SD_TICK_PERIOD_MS + (1024UL * 1000UL) / 2) / (1024UL * 1000UL)) - 1);
    timer2.activateCompareAInterrupt();
}

void System::checkFlags()
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        sampleRequested = fRequestSample;
        fRequestSample = false;

        rtcRequested = fRequestRTC;
        fRequestRTC = false;
    }
};

void System::sampleRoutine()
{
    if (sampleRequested)
    {
        if (dhtInitResult == DHT11::Result::OK)
            dhtSampleResult = dht11.read(dhtBuffer);

        if (activeScreen == SCREEN::SENSORS)
            updateScreen = true;
    }
}

void System::rtcRoutine()
{
    if (rtcRequested && rtcRunning)
    {
        rtcTimeValid = rtc.getTime
        (
            &rtcBuffer.hora,
            &rtcBuffer.min,
            &rtcBuffer.sec
        );

        if (activeScreen == SCREEN::SENSORS)
            updateScreen = true;
    }
}

void System::inputRoutine()
{
    const Encoder::InputAction action = encoder.getInputAction();

    if(activeScreen == SCREEN::SENSORS)
    {
        if(action.clicked)
        {
            activeScreen = SCREEN::CONFIG;
            ssd1306_clearScreen();
            updateScreen = true;
        }

        return;
    }

    //TODO: salvar em sd
    if(activeScreen == SCREEN::CONFIG)
    {
        if(action.rotAction != Encoder::RotEvent::NONE)
        {
            unitSelected = !unitSelected;
            updateScreen = true;
            return;
        }

        if(action.clicked)
        {
            if(unitSelected)
            {
                fahrenheit = !fahrenheit;
                writeCfg();
            }
            else
            {
                activeScreen = SCREEN::SENSORS;
                ssd1306_clearScreen();
            }

            updateScreen = true;
        }
        return;
    }

}

void System::loadCSV()
{
    if(sdRunning == false)
        return;

    FIL csv;
    sdResult = SdCard::openFile(csv, "0:/data.csv", FA_READ | FA_OPEN_EXISTING);
    if(sdResult == FRESULT::FR_NO_FILE)
    {
        if(SdCard::openFile(csv, "0:/data.csv", FA_WRITE | FA_CREATE_NEW) == FR_OK)
        {
            const char* buffer = "data,hora,temperatura,unidade,humidade,unidade\n";
            UINT bytesWritten;
            SdCard::writeFile(csv, buffer, static_cast<UINT>(strlen(buffer)), bytesWritten);
            SdCard::closeFile(csv);
        }
    }

};

void System::loadCfg()
{
    // -------------------- MONTAGEM DO DISCO --------------------
    sdResult = SdCard::mount();
    sdRunning = sdResult == FRESULT::FR_OK;

    if(sdRunning == false)
        return;

    FIL cfg;
    // -------------------- CONFIG PADRÃO     --------------------
    sdResult = SdCard::openFile(cfg, "0:/cfg.cfg", FA_READ | FA_OPEN_EXISTING);
    if(sdResult == FRESULT::FR_NO_FILE)
    {
        if(SdCard::openFile(cfg, "0:/cfg.cfg", FA_WRITE | FA_CREATE_NEW) == FR_OK)
        {
            char buffer[2];
            buffer[0] = fahrenheit ? char(1) : char(0);
            buffer[1] = '\n';

            UINT bytesWritten;
            SdCard::writeFile(cfg, buffer, static_cast<UINT>(strlen(buffer)), bytesWritten);
            SdCard::closeFile(cfg);
        }
    }

    // -------------------- LEITURA DA CONFIG --------------------
    sdResult = SdCard::openFile(cfg, "0:/cfg.cfg", FA_READ | FA_OPEN_ALWAYS);
    if(sdResult != FRESULT::FR_OK)
        return;

    char buffer[2];
    UINT readBytes;
    
    sdResult = SdCard::readFile(cfg, buffer, sizeof(buffer), readBytes);
    if(sdResult != FRESULT::FR_OK)
        return;

    fahrenheit = static_cast<uint8_t>(buffer[0]);
    sdResult = SdCard::closeFile(cfg);
};

void System::writeCfg()
{
    if(sdRunning == false)
        return;
    
    FIL cfg;

    sdResult = SdCard::openFile(cfg, "0:/cfg.cfg", FA_WRITE | FA_CREATE_ALWAYS);
    if(sdResult != FRESULT::FR_OK)
        return;

    char buffer[2];
    UINT writtenBytes;

    buffer[0] = static_cast<uint8_t>(fahrenheit);
    buffer[1] = '\n';
    
    sdResult = SdCard::writeFile(cfg, buffer, sizeof(buffer), writtenBytes);
    if(sdResult != FRESULT::FR_OK)
        return;

    sdResult = SdCard::closeFile(cfg);
};

void System::writeSample(const char *sampleBuffer)
{
    if(sdRunning == false)
        return;

    char buffer[40];
    RTCData data{2026, 1, 1, 0, 0, 0};

    if (rtcRunning)
    {
        rtc.getDate(&data.ano, &data.mes, &data.dia);
        rtc.getTime(&data.hora, &data.min, &data.sec);
    }

    snprintf(
        buffer, 
        sizeof(buffer), 
        "%u-%02u-%02u,%02u:%02u:%02u,%s\n", 
        data.ano, 
        data.mes, 
        data.dia, 
        data.hora, 
        data.min, 
        data.sec,
        sampleBuffer
    );

    FIL csv;

    sdResult = SdCard::openFile(csv, "0:/data.csv", FA_WRITE | FA_OPEN_APPEND);
    if(sdResult != FRESULT::FR_OK)
        return;

    UINT writtenBytes;

    sdResult = SdCard::writeFile(csv, buffer, static_cast<UINT>(strlen(buffer)), writtenBytes);
    if(sdResult != FRESULT::FR_OK)
        return;

    sdResult = SdCard::closeFile(csv);
};

void System::writeLog(const char *logData)
{
    if(sdRunning == false)
        return;

    char buffer[50];
    RTCData data{2026, 1, 1, 0, 0, 0};

    if (rtcRunning)
    {
        rtc.getDate(&data.ano, &data.mes, &data.dia);
        rtc.getTime(&data.hora, &data.min, &data.sec);
    }

    snprintf(
        buffer, 
        sizeof(buffer), 
        "%u-%02u-%02u %02u:%02u:%02u > %s\n", 
        data.ano, 
        data.mes, 
        data.dia, 
        data.hora, 
        data.min, 
        data.sec,
        logData
    );

    FIL log;

    sdResult = SdCard::openFile(log, "0:/lts_log.txt", FA_WRITE | FA_OPEN_APPEND);
    if(sdResult != FRESULT::FR_OK)
        return;

    UINT writtenBytes;

    sdResult = SdCard::writeFile(log, buffer, static_cast<UINT>(strlen(buffer)), writtenBytes);
    if(sdResult != FRESULT::FR_OK)
        return;

    sdResult = SdCard::closeFile(log);
};

void System::drawScreen()
{
    if (updateScreen)
    {
        updateScreen = false;

        if (activeScreen == SCREEN::SENSORS)
            drawSensors();
        else
            drawConfig();
    }
}

void System::drawSplash()
{     
    ssd1306_clearScreen();
    ssd1306_printFixed(
        30,
        8,
        "ThermoLOG",
        EFontStyle::STYLE_NORMAL
    );
};

void System::drawSensors()
{
    ssd1306_printFixed(
        30,
        8,
        "ThermoLOG",
        EFontStyle::STYLE_NORMAL
    );
    
    if (dhtSampleResult == DHT11::Result::OK)
    {
        char sampleBuffer[30];
        uint16_t temperature = 0;

        if(fahrenheit)
        {
            uint16_t celsiusTenths = dhtBuffer.temperature * 10U + dhtBuffer.temperatureDecimal;
            temperature = (celsiusTenths * 9U + 2U) / 5U + 320U;

            snprintf_P(
                displayBuffer, 
                sizeof(displayBuffer), 
                PSTR("%u.%u*F"),
                temperature / 10U, 
                temperature % 10U
            );
        }
        else
        {
            snprintf_P(
                displayBuffer, 
                sizeof(displayBuffer), 
                PSTR("%u.%u*C"),
                dhtBuffer.temperature, 
                dhtBuffer.temperatureDecimal
            );
        }
        ssd1306_printFixed(27, 24, displayBuffer, STYLE_NORMAL);

        snprintf_P(
            displayBuffer, 
            sizeof(displayBuffer), 
            PSTR("%u%%"),
            dhtBuffer.humidity
        );
        ssd1306_printFixed(70, 24, displayBuffer, STYLE_NORMAL);

        snprintf(
            sampleBuffer,
            sizeof(sampleBuffer),
            "%u.%u,%s,%u.%u,%%",
            fahrenheit ? temperature / 10U : dhtBuffer.temperature, 
            fahrenheit ? temperature % 10U : dhtBuffer.temperatureDecimal,
            fahrenheit ? "°F" : "°C",
            dhtBuffer.humidity,
            dhtBuffer.humidityDecimal
        );
        writeSample(sampleBuffer);
    }
    else
    {
        raiseError();
    }

    if (rtcTimeValid)
    {
        snprintf_P(
            displayBuffer,
            sizeof(displayBuffer),
            PSTR("%02u:%02u:%02u"),
            rtcBuffer.hora, 
            rtcBuffer.min,
            rtcBuffer.sec
        );
        ssd1306_printFixed(30, 38, displayBuffer, STYLE_NORMAL);
    }
}

void System::drawConfig()
{
    ssd1306_printFixed(0, 0, "Configuracao", STYLE_NORMAL);

    snprintf_P(
        displayBuffer, 
        sizeof(displayBuffer), 
        PSTR("%c Unidade: *%c"),
        unitSelected ? '>' : ' ',
        fahrenheit ? 'F' : 'C'
    );
    ssd1306_printFixed(0, 10, displayBuffer, STYLE_NORMAL);
    ssd1306_printFixed(0, 20, unitSelected ? "  Voltar" : "> Voltar", STYLE_NORMAL);
    ssd1306_printFixed(0, 30, "Gire para selecionar", STYLE_NORMAL);
    ssd1306_printFixed(0, 38, "Clique para confirmar", STYLE_NORMAL);
}

void timer1CompareBCallback()
{
    System::getInstance().requestRTC();
}

void timer1CompareACallback()
{
    System::getInstance().requestSample();
    System::getInstance().requestRTC();
}

void timer0CompareACallback()
{
    System::getInstance().sampleEncoderKey();
}

void timer2CompareACallback()
{
    SdCard::tick10ms();
}

void pcint0InterruptCallback()
{
    System::getInstance().updateEncoder();
}

extern "C" DWORD get_fattime(void)
{
    return System::getInstance().fatTimestamp();
};