#pragma once

#include <ff.h>

class SdCard
{
public:
    static FRESULT mount();
    static void tick10ms();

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
