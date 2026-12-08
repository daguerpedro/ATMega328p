#include <avr/pgmspace.h>

#include "system.h"

#include "config.hpp"
#include "drivers/sdCard.hpp"
#include "funsape/peripheral/timer0.hpp"
#include "funsape/peripheral/timer1.hpp"
#include "funsape/peripheral/timer2.hpp"

#include <stdio.h>
#include <util/atomic.h>

/// @brief Região onde somente System.cpp consegue ter acesso
namespace
{
    const char cfgPath[]    PROGMEM = "0:/cfg.cfg";
    const char csvPath[]    PROGMEM = "0:/data.csv";
    const char logPath[]    PROGMEM = "0:/lts_log.txt";
    const char csvHeader[]  PROGMEM = "data;hora;temperatura;unidade;umidade;unidade\n";
    const char title[]      PROGMEM = "ThermoLOG";
    constexpr size_t logMessageSize = sizeof("Clique para confirmar");

    /// @brief Macro usando PROGMEM
    /// @param file Struct arquivo
    /// @param path Caminho arquivo
    /// @param mode Modo leitura
    /// @return Status de abertura
    FRESULT openFile_P(FIL &file, PGM_P path, BYTE mode)
    {
        char pathBuffer[sizeof(logPath)];
        strcpy_P(pathBuffer, path);
        return SdCard::openFile(file, pathBuffer, mode);
    }

    /// @brief Macro para fechar
    /// @param file Struct Arquivo
    /// @param result Resultado da última operação feita
    /// @return Status de fechamento
    FRESULT finishFile(FIL &file, FRESULT result)
    {
        const FRESULT closeResult = SdCard::closeFile(file);
        return result == FR_OK ? closeResult : result;
    }

    /// @brief Macro para escrever bytes diretamente
    /// @param file Struct Arquivo  
    /// @param data Bytes
    /// @param size Tamanho dos bytes
    /// @return Status de escrita
    FRESULT writeBytes(FIL &file, const void *data, UINT size)
    {
        UINT written;
        const FRESULT result = SdCard::writeFile(file, data, size, written);
        return result == FR_OK && written != size ? FR_DENIED : result;
    }

    /// @brief Contador de amostras
    uint16_t curSample = 0;
}

/// @brief Inicia o laço principal
void System::run()
{
    // rtc.setTime( 8, 51, 00 );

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

/// @brief Processa e exibe erros do SD, DHT11 e RTC. Salva no log caso cartão SD disponível.
void System::raiseError()
{
    char logMessage[logMessageSize];
    if(sdResult != FRESULT::FR_OK)
    {
        snprintf_P(logMessage, sizeof(logMessage), PSTR("SD: %S"), SdCard::ResultString_P(sdResult));
        display.print(0, 0, logMessage);
        
        writeRecord(logMessage);
    }

    if(dhtSampleResult != DHT11::Result::OK)
    {
        snprintf_P(logMessage, sizeof(logMessage), PSTR("DHT: %S"), DHT11::ResultString_P(dhtSampleResult));
        display.print(0, 24, logMessage);

        writeRecord(logMessage);
    }

    if(rtcRunning == false)
    {
        strcpy_P(logMessage, PSTR("RTC Não iniiado"));
        writeRecord(logMessage);
    }

    if(rtcTimeValid == false)
    {
        display.print_P(0, 40, PSTR("RTC sem leitura"));
        strcpy_P(logMessage, PSTR("RTC Sem leitura"));
        writeRecord(logMessage);
    }
}

/// @brief Inicia os dispositivos externos: Display, Encoder, DHT e RTC.
void System::startDevices()
{
    if(display.init(Config::OLED_ADDRESS, true))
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


    raiseError();
}

/// @brief Inicia os periféricos internos do microcontrolador: Timers e Interrupções.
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

/// @brief Verifica, atomicamente, se as flags foram levantadas.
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

/// @brief Rotina de amostragem de dados do DHT11.
void System::sampleRoutine()
{
    if (sampleRequested)
    {
        if (dhtInitResult == DHT11::Result::OK)
        {
            dhtSampleResult = dht11.read(dhtBuffer);
            curSample++;
            
            if(dhtSampleResult == DHT11::Result::OK)
            {
                if (fahrenheit)
                {
                    const unsigned celsiusTenths = dhtBuffer.temperature * 10U + dhtBuffer.temperatureDecimal;
                    const unsigned temperature = (celsiusTenths * 9U + 2U) / 5U + 320U;
                    
                    dhtBuffer.temperature = temperature / 10U;
                    dhtBuffer.temperatureDecimal = temperature % 10U;
                    
                }

                if(curSample >= Config::SAMPLE_TO_SAVE)
                {
                    curSample = 0;
                    writeRecord(nullptr, dhtBuffer.temperature, dhtBuffer.temperatureDecimal);
                }
            }
        }
        else
        {
            raiseError();
        }

        if (activeScreen == SCREEN::SENSORS)
            updateScreen = true;
    }
}

/// @brief Rotina de amostragem do RTC.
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

/// @brief Tratamento de entradas.\n Rotina de atualização do Encoder.
void System::inputRoutine()
{
    const Encoder::InputAction action = encoder.getInputAction();

    if(activeScreen == SCREEN::SENSORS)
    {
        if(action.clicked)
        {
            activeScreen = SCREEN::CONFIG;
            display.clearDisplay();
            updateScreen = true;
        }

        return;
    }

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
                display.clearDisplay();
            }

            updateScreen = true;
        }
        return;
    }

}

/// @brief Prepara o CSV de amostrage.\n Cria o arquivo e grava o cabeçalho caso não exista.
void System::loadCSV()
{
    if(sdRunning == false)
        return;

    FIL csv;
    sdResult = openFile_P(csv, csvPath, FA_WRITE | FA_OPEN_APPEND);
    if (sdResult != FR_OK)
        return;

    if (f_size(&csv) == 0)
    {
        char header[sizeof(csvHeader) - 1];
        memcpy_P(header, csvHeader, sizeof(header));
        sdResult = writeBytes(csv, header, sizeof(header));
    }

    sdResult = finishFile(csv, sdResult);
}

/// @brief Carrega do cartão SD a configuração de unidade de temperatura.\n Cria a configuração padrão caso não exista.
void System::loadCfg()
{
    // -------------------- MONTAGEM DO DISCO --------------------
    sdResult = SdCard::mount();
    sdRunning = sdResult == FR_OK;

    if (!sdRunning)
        return;

    FIL cfg;
    // -------------------- CONFIG PADRÃO     --------------------
    sdResult = openFile_P(cfg, cfgPath, FA_READ | FA_OPEN_EXISTING);
    if (sdResult == FR_NO_FILE)
    {
        writeCfg();
        return;
    }
    if (sdResult != FR_OK)
        return;

    // -------------------- LEITURA DA CONFIG --------------------
    uint8_t unit;
    UINT readBytes;
    sdResult = SdCard::readFile(cfg, &unit, sizeof(unit), readBytes);
    sdResult = finishFile(cfg, sdResult);
    if (sdResult != FR_OK)
        return;

    if (readBytes == sizeof(unit) && unit <= 1)
        fahrenheit = unit == 1;
    else
        writeCfg();
}

/// @brief Escreve a configuração de unidade de temperatura atual no arquivo de configuração no cartão SD.
void System::writeCfg()
{
    if (!sdRunning)
        return;

    FIL cfg;
    sdResult = openFile_P(cfg, cfgPath, FA_WRITE | FA_CREATE_ALWAYS);
    if (sdResult != FR_OK)
        return;

    const uint8_t buffer[] = {static_cast<uint8_t>(fahrenheit), '\n'};
    sdResult = finishFile(cfg, writeBytes(cfg, buffer, sizeof(buffer)));
}

/// @brief Caso `logMessage` == `nullptr` escreve um amostra. Caso `logMessage` != `nullptr` escreve o log e ignora `degrees` e `decimals`.
/// @param logMessage Mensagem de log.
/// @param degrees Temperatura (`inteiro`) com unidade já calculada (°C / °F).
/// @param decimals Temperatura (`decimal`) com unidade já calculada (°C / °F).
void System::writeRecord(const char *logMessage, unsigned degrees, unsigned decimals)
{
    if (!sdRunning)
        return;

    RTCData data{2026, 1, 1, 0, 0, 0};
    if (rtcRunning)
    {
        rtc.getDate(&data.ano, &data.mes, &data.dia);
        rtc.getTime(&data.hora, &data.min, &data.sec);
    }

    char buffer[sizeof("2026-01-01 00:00:00 > ") + logMessageSize];
    int length;
    if (logMessage)
    {
        length = snprintf_P(
            buffer, sizeof(buffer), PSTR("%u-%02u-%02u %02u:%02u:%02u > %s\n"),
            data.ano, data.mes, data.dia, data.hora, data.min, data.sec, logMessage
        );
    }
    else
    {
        length = snprintf_P(
            buffer, sizeof(buffer), PSTR("%u-%02u-%02u;%02u:%02u:%02u;%u,%u;°%c;%u,%u;%%\n"),
            data.ano, data.mes, data.dia, data.hora, data.min, data.sec,
            degrees, decimals, fahrenheit ? 'F' : 'C', dhtBuffer.humidity, dhtBuffer.humidityDecimal
        );
    }

    if (length < 0 || static_cast<size_t>(length) >= sizeof(buffer))
    {
        sdResult = FR_INT_ERR;
        return;
    }

    FIL file;
    sdResult = openFile_P(file, logMessage ? logPath : csvPath, FA_WRITE | FA_OPEN_APPEND);
    if (sdResult == FR_OK)
        sdResult = finishFile(file, writeBytes(file, buffer, static_cast<UINT>(length)));
}

/// @brief Atualiza a tela do Display.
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

/// @brief Desenha a SplashScreen.
void System::drawSplash()
{
    display.clearDisplay();
    display.print_P(30, 8, title);
}

/// @brief Desenha a tela de exibição dos sensores.
void System::drawSensors()
{
    display.print_P(30, 8, title);

    if (dhtSampleResult == DHT11::Result::OK)
    {
        display.print_P(
            27, 24, PSTR("%u.%u*%c  "),
            dhtBuffer.temperature, dhtBuffer.temperatureDecimal, fahrenheit ? 'F' : 'C'
        );
        display.print_P(70, 24, PSTR("%u%%  "), static_cast<unsigned>(dhtBuffer.humidity));
    }

    if (rtcTimeValid)
    {
        display.print_P(
            30, 32,
            PSTR("%02u:%02u:%02u"),
            static_cast<unsigned>(rtcBuffer.hora),
            static_cast<unsigned>(rtcBuffer.min),
            static_cast<unsigned>(rtcBuffer.sec)
        );
    }
}

/// @brief Desenha a tela de configuração.
void System::drawConfig()
{
    display.print_P(0, 0, PSTR("Configuracao"));

    display.print_P(
        0, 8,
        PSTR("%c Unidade: *%c"),
        unitSelected ? '>' : ' ',
        fahrenheit ? 'F' : 'C'
    );
    display.print_P(0, 16, unitSelected ? PSTR("  Voltar") : PSTR("> Voltar"));
    display.print_P(0, 24, PSTR("Gire para selecionar"));
    display.print_P(0, 32, PSTR("Clique para confirmar"));
}

/// @brief Levanta a flag de atualização do RTC.
void timer1CompareBCallback()
{
    System::getInstance().requestRTC();
}

/// @brief Levanta a flag de amostragem e a flag de atualização do RTC.
void timer1CompareACallback()
{
    System::getInstance().requestSample();
    System::getInstance().requestRTC();
}

/// @brief Levanta a flag de amostragem da key do encoder.
void timer0CompareACallback()
{
    System::getInstance().sampleEncoderKey();
}

/// @brief Envia o tick de operação do cartão SD.
void timer2CompareACallback()
{
    SdCard::tick10ms();
}

/// @brief Levanta a flag do atualização do encoder.
void pcint0InterruptCallback()
{
    System::getInstance().updateEncoder();
}

extern "C" DWORD get_fattime(void)
{
    return System::getInstance().fatTimestamp();
};
