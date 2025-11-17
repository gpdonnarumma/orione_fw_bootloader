@echo off
REM Script per copiare i file Core e Startup del Bootloader

set SOURCE_DIR=orione_fw\Bootloader
set DEST_DIR=Orione_Bootloader

echo Copiando file Core del Bootloader...

REM Crea le directory di destinazione
if not exist "%DEST_DIR%\Core\Inc" mkdir "%DEST_DIR%\Core\Inc"
if not exist "%DEST_DIR%\Core\Src" mkdir "%DEST_DIR%\Core\Src"
if not exist "%DEST_DIR%\Startup" mkdir "%DEST_DIR%\Startup"

REM Copia header files
echo Copiando header files...
copy "%SOURCE_DIR%\Core\Inc\main.h" "%DEST_DIR%\Core\Inc\"
copy "%SOURCE_DIR%\Core\Inc\stm32l4xx_it.h" "%DEST_DIR%\Core\Inc\"
copy "%SOURCE_DIR%\Core\Inc\stm32l4xx_hal_conf.h" "%DEST_DIR%\Core\Inc\"

REM Copia source files
echo Copiando source files...
copy "%SOURCE_DIR%\Core\Src\main.c" "%DEST_DIR%\Core\Src\"
copy "%SOURCE_DIR%\Core\Src\stm32l4xx_it.c" "%DEST_DIR%\Core\Src\"
copy "%SOURCE_DIR%\Core\Src\system_stm32l4xx.c" "%DEST_DIR%\Core\Src\"

REM Copia startup file
echo Copiando startup file...
copy "%SOURCE_DIR%\Startup\startup_stm32l476rgtx.s" "%DEST_DIR%\Startup\"

REM Copia linker script
echo Copiando linker script...
copy "%SOURCE_DIR%\STM32L476RGTX_BOOTLOADER.ld" "%DEST_DIR%\"

echo.
echo Copia completata!
echo.
pause
