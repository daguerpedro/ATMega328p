#pragma once

#include <ff.h>

class SdCard
{
public:
    static FRESULT mount();
    static FRESULT unmount();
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

    static FRESULT syncFile(FIL &file)
    {
        return f_sync(&file);
    }

    static FRESULT closeFile(FIL &file)
    {
        return f_close(&file);
    }

    static FRESULT createDirectory(const TCHAR *path)
    {
        return f_mkdir(path);
    }

    static FRESULT openDirectory(DIR &directory, const TCHAR *path)
    {
        return f_opendir(&directory, path);
    }

    static FRESULT readDirectory(DIR &directory, FILINFO &entry)
    {
        return f_readdir(&directory, &entry);
    }

    static FRESULT closeDirectory(DIR &directory)
    {
        return f_closedir(&directory);
    }

    static FRESULT rename(const TCHAR *oldPath, const TCHAR *newPath)
    {
        return f_rename(oldPath, newPath);
    }

    static FRESULT remove(const TCHAR *path)
    {
        return f_unlink(path);
    }
};
