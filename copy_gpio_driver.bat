@echo off
echo ========================================
echo Copia Driver GPIO per Bootloader
echo ========================================
echo.

cd C:\Users\gianp\STM32CubeIDE\workspace_cl

echo Copia stm32l4xx_hal_gpio.c...
copy /Y "orione_fw\Drivers\STM32L4xx_HAL_Driver\Src\stm32l4xx_hal_gpio.c" "Orione_Bootloader\Drivers\STM32L4xx_HAL_Driver\Src\"

echo.
echo ========================================
echo Copia completata!
echo ========================================
pause
