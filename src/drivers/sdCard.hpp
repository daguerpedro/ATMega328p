/**
 * @file sdCard.hpp
 * @author Pedro Daguer
 * @brief Wrapper para a lib FatFS para ATMega328p.
 * @version 1.0.0
 * @date 2026-12-01
 * 
 * @copyright Copyright (c) 2026
 * 
 */
#pragma once

#include <avr/pgmspace.h>
#include <ff.h>

class SdCard
{
public:
    static FRESULT mount();
    static void tick10ms();

    static PGM_P ResultString_P(FRESULT res)
    {
        switch (res)
        {
            case FR_OK: return PSTR("OK");
            case FR_DISK_ERR: return PSTR("Disk error");
            case FR_INT_ERR: return PSTR("Internal error");
            case FR_NOT_READY: return PSTR("Not ready");
            case FR_NO_FILE: return PSTR("No file");
            case FR_NO_PATH: return PSTR("No path");
            case FR_INVALID_NAME: return PSTR("Bad name");
            case FR_DENIED: return PSTR("Denied");
            case FR_EXIST: return PSTR("Exists");
            case FR_INVALID_OBJECT: return PSTR("Bad object");
            case FR_WRITE_PROTECTED: return PSTR("Write locked");
            case FR_INVALID_DRIVE: return PSTR("Bad drive");
            case FR_NOT_ENABLED: return PSTR("Not mounted");
            case FR_NO_FILESYSTEM: return PSTR("No FAT");
            case FR_MKFS_ABORTED: return PSTR("Format aborted");
            case FR_TIMEOUT: return PSTR("Timeout");
            case FR_LOCKED: return PSTR("Locked");
            case FR_NOT_ENOUGH_CORE: return PSTR("No memory");
            case FR_TOO_MANY_OPEN_FILES: return PSTR("Too many files");
            case FR_INVALID_PARAMETER: return PSTR("Bad param");
            default: return PSTR("Unknown");
        }
    }

    static FRESULT openFile(FIL &file, const TCHAR *path, BYTE mode)
    {
        return f_open(&file, path, mode);
    }

    static FRESULT readFile(FIL &file, void *buffer, UINT size, UINT &bytesRead)
    {
        return f_read(&file, buffer, size, &bytesRead);
    }

    static FRESULT writeFile(FIL &file, const void *buffer, UINT size, UINT &bytesWritten)
    {
        return f_write(&file, buffer, size, &bytesWritten);
    }

    static FRESULT closeFile(FIL &file)
    {
        return f_close(&file);
    }
};
