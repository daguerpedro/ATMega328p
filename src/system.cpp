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
    ssd1306_clearScreen();
    ssd1306_printFixed(
        30,
        8,
        "ThermoLOG",
        EFontStyle::STYLE_NORMAL
    );
    ssd1306_setCursor(0, 26);

    encoderReady = encoder.init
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

    delayMs(1000);
    dhtSampleResult = dht11.read(dhtBuffer);

    activeScreen = SCREEN::SENSORS;
    m_updateScreen = true;

    //TODO: Read from saved config at SD Card
    fahrenheit = false;

    ssd1306_clearScreen();
}

void System::startPeripherals()
{
    constexpr uint32_t timer1Frequency = F_CPU / 1024UL;
    constexpr uint32_t sampleCounts = timer1Frequency * Config::SAMPLE_PERIOD_MS / 1000UL;
    constexpr uint32_t rtcCounts = timer1Frequency * Config::RTC_OFFSET_MS / 1000UL;

    static_assert(sampleCounts >= 1 && sampleCounts <= 65536UL);
    static_assert(rtcCounts >= 1 && rtcCounts <= sampleCounts);

    timer1.init(Timer1::Mode::CTC_OCRA, Timer1::ClockSource::PRESCALER_1024);

    timer1.setCompareAValue(sampleCounts - 1);
    timer1.activateCompareAInterrupt();

    timer1.setCompareBValue(rtcCounts - 1);
    timer1.activateCompareBInterrupt();

    constexpr uint32_t timerFrequency = F_CPU / 64UL;
    constexpr uint32_t encoderCounts = timerFrequency * Config::ENCODER_KEY_PERIOD_MS / 1000UL;
    constexpr uint32_t sdTimerDivider = 1024UL * 1000UL;
    constexpr uint32_t sdTimerCounts =
        (F_CPU * Config::SD_TICK_PERIOD_MS + sdTimerDivider / 2) / sdTimerDivider;

    static_assert(encoderCounts >= 1 && encoderCounts <= 256 && timerFrequency * Config::ENCODER_KEY_PERIOD_MS % 1000UL == 0);
    static_assert(sdTimerCounts >= 1 && sdTimerCounts <= 256);
    static_assert(Config::SD_TICK_PERIOD_MS == 10, "FatFs requires a 10 ms tick");

    sdTimerReady = timer2.init(Timer2::Mode::CTC_OCRA, Timer2::ClockSource::PRESCALER_1024);
    if (sdTimerReady)
    {
        timer2.setCompareAValue(sdTimerCounts - 1);
        timer2.clearCompareAInterruptRequest();
        timer2.activateCompareAInterrupt();
    }

    encoderReady = encoderReady && pcint0.init(Config::ENCODER_INTERRUPT_PINS);
    encoderReady = encoderReady && timer0.init(Timer0::Mode::CTC_OCRA, Timer0::ClockSource::PRESCALER_64);

    if (encoderReady)
    {
        timer0.setCompareAValue(encoderCounts - 1);
        timer0.clearCompareAInterruptRequest();
        timer0.activateCompareAInterrupt();
        pcint0.activateInterrupt();
    }

}

void System::requestSdTick()
{
    m_fRequestSdTick = true;
    if (sdIoActive)
        serviceSdTick();
}

void System::serviceSdTick()
{
    bool tickRequested;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        tickRequested = m_fRequestSdTick;
        m_fRequestSdTick = false;
    }

    if (tickRequested)
        SdCard::tick10ms();
}

void System::checkFlags()
{
    serviceSdTick();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        sampleRequested = m_fRequestSample;
        m_fRequestSample = false;

        rtcRequested = m_fRequestRTC;
        m_fRequestRTC = false;
    }
};

void System::sampleRoutine()
{
    if (sampleRequested)
    {
        if (dhtInitResult == DHT11::Result::OK)
            dhtSampleResult = dht11.read(dhtBuffer);

        if (activeScreen == SCREEN::SENSORS)
            m_updateScreen = true;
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
            m_updateScreen = true;
    }
}

void System::inputRoutine()
{
    if (!encoderReady)
        return;

    const Encoder::InputAction action = encoder.getInputAction();

    if(activeScreen == SCREEN::SENSORS)
    {
        if(action.clicked)
        {
            activeScreen = SCREEN::CONFIG;
            ssd1306_clearScreen();
            m_updateScreen = true;
        }

        return;
    }

    if(activeScreen == SCREEN::CONFIG)
    {
        if(action.rotAction != Encoder::RotEvent::NONE)
        {
            configUnitSelected = !configUnitSelected;
            m_updateScreen = true;
            return;
        }

        if(action.clicked)
        {
            if(configUnitSelected)
            {
                fahrenheit = !fahrenheit;
            }
            else
            {
                activeScreen = SCREEN::SENSORS;
                ssd1306_clearScreen();
            }

            m_updateScreen = true;
        }
        return;
    }

}

void System::testSdCard()
{
    if (!sdTimerReady)
    {
        sdTestResult = FR_INT_ERR;
        return;
    }

    sdIoActive = true;
    FRESULT result = SdCard::mount();
    if (result == FR_OK)
    {
        FIL file{};
        result = SdCard::openFile(file, "0:/TESTE.TXT", FA_WRITE | FA_OPEN_ALWAYS);
        if (result == FR_OK)
        {
            UINT written;
            SdCard::writeFile(file, "teste\n", sizeof("teste\n"), written);
            result = SdCard::closeFile(file);
        }
    }

    sdIoActive = false;
    sdTestResult = result;
}

void System::run()
{
    testSdCard();

    while (1)
    {
        checkFlags();

        sampleRoutine();
        inputRoutine();
        rtcRoutine();
        drawScreen();
    }
}
void System::drawScreen()
{
    if (m_updateScreen)
    {
        m_updateScreen = false;

        if (activeScreen == SCREEN::SENSORS)
            drawSensors();
        else
            drawConfig();
    }
}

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
        if(fahrenheit)
        {
            const uint16_t celsiusTenths = dhtBuffer.temperature * 10U + dhtBuffer.temperatureDecimal;
            const uint16_t temperature =  (celsiusTenths * 9U + 2U) / 5U + 320U;

            snprintf_P(
                displayBuffer, 
                sizeof(displayBuffer), 
                PSTR("%u.%u*F"),
                temperature / 10U, 
                temperature % 10U
            );
        }else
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
        ssd1306_printFixed(30, 34, displayBuffer, STYLE_NORMAL);
    }
    else
    {
        ssd1306_printFixed(0, 34, (rtcRunning ? "RTC sem leitura" : "Falha ao ligar RTC "), STYLE_NORMAL);
    }

    ssd1306_printFixed(0, 48, encoderReady ? "Clique: configurar" : "Falha no encoder", STYLE_NORMAL);

    if (sdTestResult == FR_OK)
    {
        ssd1306_printFixed(0, 0, "SD: TESTE.TXT OK", STYLE_NORMAL);
    }
    else
    {
        snprintf_P(displayBuffer, sizeof(displayBuffer), PSTR("SD: erro %u"),
                   static_cast<unsigned int>(sdTestResult));
        ssd1306_printFixed(0, 0, displayBuffer, STYLE_NORMAL);
    }

    if(dhtInitResult != DHT11::Result::OK || dhtSampleResult != DHT11::Result::OK)
    {
        ssd1306_setCursor(0, 24);
        ssd1306_print("DHT: ");
        ssd1306_print(DHT11::ResultString(dhtInitResult != DHT11::Result::OK ? dhtInitResult : dhtSampleResult));   
    }
}

void System::drawConfig()
{
    ssd1306_printFixed(0, 0, "Configuracao", STYLE_NORMAL);

    snprintf_P(
        displayBuffer, 
        sizeof(displayBuffer), 
        PSTR("%c Unidade: *%c"),
        configUnitSelected ? '>' : ' ',
        fahrenheit ? 'F' : 'C'
    );
    ssd1306_printFixed(0, 10, displayBuffer, STYLE_NORMAL);
    ssd1306_printFixed(0, 20, configUnitSelected ? "  Voltar" : "> Voltar", STYLE_NORMAL);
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
    System::getInstance().requestSdTick();
}

void pcint0InterruptCallback()
{
    System::getInstance().requestEncoder();
}
