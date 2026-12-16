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

    sdCardCreate(LOCATION_PB2);

    const FRESULT result = f_mount(&volume, "0:", 1);
    mounted = result == FR_OK;
    if (!mounted)
        f_unmount("0:");

    return result;
}

void SdCard::tick10ms()
{
    disk_timerproc();
}
