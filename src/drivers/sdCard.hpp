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

/// @brief Wrapper para a lib FatFS para ATMega328p.
class SdCard
{
public:
    /// @brief Monta o cartão SD em FAT.
    /// @return 
    static FRESULT mount();

    /// @brief Tick de operação do cartão.
    static void tick10ms();

    /// @brief Converte um FRESULT para string em progmem.
    /// @param res Resultado FRESULT do FatFS.
    /// @return 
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

    /// @brief Abre um arquivo
    /// @param file Estrutura do arquivo.
    /// @param path Caminho do arquivo.
    /// @param mode Modo de abertura.
    /// @return Resultado do FatFS.
    static FRESULT openFile(FIL &file, const TCHAR *path, BYTE mode)
    {
        return f_open(&file, path, mode);
    }

    /// @brief Le um arquivo.
    /// @param file Estrutura do arquivo.
    /// @param buffer Buffer para leitura.
    /// @param size Tamanho da leitura.
    /// @param bytesRead Feedback dos bytes lidos.
    /// @return Resultado do FatFS.
    static FRESULT readFile(FIL &file, void *buffer, UINT size, UINT &bytesRead)
    {
        return f_read(&file, buffer, size, &bytesRead);
    }

    /// @brief Escreve no arquivo.
    /// @param file Estrutura do arquivo.
    /// @param buffer Buffer para leitura.
    /// @param size Tamanho da leitura.
    /// @param bytesWritten Feedback dos bytes escritos.
    /// @return Resultado do FatFS. 
    static FRESULT writeFile(FIL &file, const void *buffer, UINT size, UINT &bytesWritten)
    {
        return f_write(&file, buffer, size, &bytesWritten);
    }

    /// @brief Fecha e salva u arquivo.
    /// @param file Estrutura do arquivo.
    /// @return Resultado do FatFS. 
    static FRESULT closeFile(FIL &file)
    {
        return f_close(&file);
    }
};
