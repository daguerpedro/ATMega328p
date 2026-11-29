#include "sdCard.hpp"

#include <mmc_avr.h>
#include "funsape/peripheral/gpioPin.hpp"

namespace
{
    FATFS volume;
    bool mounted = false;
}

FRESULT SdCard::mount()
{
    if (mounted)
        return FR_OK;

    GpioPin hardwareSs;
    if (!hardwareSs.init(&PORTB, PinIndex::P2))
        return FR_INT_ERR;

    hardwareSs.high();
    if (!hardwareSs.setMode(PinMode::OUTPUT_PUSH_PULL))
        return FR_INT_ERR;

    sdCardCreate(LOCATION_PD4);

    const FRESULT result = f_mount(&volume, "0:", 1);
    mounted = result == FR_OK;
    if (!mounted)
        f_unmount("0:");

    return result;
}

FRESULT SdCard::unmount()
{
    const FRESULT result = f_unmount("0:");
    if (result == FR_OK)
        mounted = false;

    return result;
}

void SdCard::tick10ms()
{
    disk_timerproc();
}
