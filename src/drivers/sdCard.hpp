#pragma once

#include <ff.h>

class SdCard
{
public:
    static FRESULT mount();
    static void tick10ms();

    static const char *ResultString(FRESULT res)
    {
        switch (res)
        {
            case FR_OK: return "OK";
            case FR_DISK_ERR: return "Disk error";
            case FR_INT_ERR: return "Internal error";
            case FR_NOT_READY: return "Not ready";
            case FR_NO_FILE: return "No file";
            case FR_NO_PATH: return "No path";
            case FR_INVALID_NAME: return "Bad name";
            case FR_DENIED: return "Denied";
            case FR_EXIST: return "Exists";
            case FR_INVALID_OBJECT: return "Bad object";
            case FR_WRITE_PROTECTED: return "Write locked";
            case FR_INVALID_DRIVE: return "Bad drive";
            case FR_NOT_ENABLED: return "Not mounted";
            case FR_NO_FILESYSTEM: return "No FAT";
            case FR_MKFS_ABORTED: return "Format aborted";
            case FR_TIMEOUT: return "Timeout";
            case FR_LOCKED: return "Locked";
            case FR_NOT_ENOUGH_CORE: return "No memory";
            case FR_TOO_MANY_OPEN_FILES: return "Too many files";
            case FR_INVALID_PARAMETER: return "Bad param";
            default: return "Unknown";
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
