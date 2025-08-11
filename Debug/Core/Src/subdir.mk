################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/app_alarm.c \
../Core/Src/app_cli.c \
../Core/Src/app_debug.c \
../Core/Src/app_mode.c \
../Core/Src/app_packets.c \
../Core/Src/app_power.c \
../Core/Src/app_rtc.c \
../Core/Src/app_sensor.c \
../Core/Src/app_setup.c \
../Core/Src/app_transmission.c \
../Core/Src/freertos.c \
../Core/Src/i2c.c \
../Core/Src/main.c \
../Core/Src/mdm.c \
../Core/Src/stm32l4xx_hal_msp.c \
../Core/Src/stm32l4xx_it.c \
../Core/Src/syscalls.c \
../Core/Src/sysmem.c \
../Core/Src/system_stm32l4xx.c 

OBJS += \
./Core/Src/app_alarm.o \
./Core/Src/app_cli.o \
./Core/Src/app_debug.o \
./Core/Src/app_mode.o \
./Core/Src/app_packets.o \
./Core/Src/app_power.o \
./Core/Src/app_rtc.o \
./Core/Src/app_sensor.o \
./Core/Src/app_setup.o \
./Core/Src/app_transmission.o \
./Core/Src/freertos.o \
./Core/Src/i2c.o \
./Core/Src/main.o \
./Core/Src/mdm.o \
./Core/Src/stm32l4xx_hal_msp.o \
./Core/Src/stm32l4xx_it.o \
./Core/Src/syscalls.o \
./Core/Src/sysmem.o \
./Core/Src/system_stm32l4xx.o 

C_DEPS += \
./Core/Src/app_alarm.d \
./Core/Src/app_cli.d \
./Core/Src/app_debug.d \
./Core/Src/app_mode.d \
./Core/Src/app_packets.d \
./Core/Src/app_power.d \
./Core/Src/app_rtc.d \
./Core/Src/app_sensor.d \
./Core/Src/app_setup.d \
./Core/Src/app_transmission.d \
./Core/Src/freertos.d \
./Core/Src/i2c.d \
./Core/Src/main.d \
./Core/Src/mdm.d \
./Core/Src/stm32l4xx_hal_msp.d \
./Core/Src/stm32l4xx_it.d \
./Core/Src/syscalls.d \
./Core/Src/sysmem.d \
./Core/Src/system_stm32l4xx.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/%.o Core/Src/%.su Core/Src/%.cyclo: ../Core/Src/%.c Core/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32L476xx -c -I../Core/Inc -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/AppDrivers" -I../Drivers/STM32L4xx_HAL_Driver/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32L4xx/Include -I../Drivers/CMSIS/Include -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Sensors" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Modem" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/App/Inc" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Src

clean-Core-2f-Src:
	-$(RM) ./Core/Src/app_alarm.cyclo ./Core/Src/app_alarm.d ./Core/Src/app_alarm.o ./Core/Src/app_alarm.su ./Core/Src/app_cli.cyclo ./Core/Src/app_cli.d ./Core/Src/app_cli.o ./Core/Src/app_cli.su ./Core/Src/app_debug.cyclo ./Core/Src/app_debug.d ./Core/Src/app_debug.o ./Core/Src/app_debug.su ./Core/Src/app_mode.cyclo ./Core/Src/app_mode.d ./Core/Src/app_mode.o ./Core/Src/app_mode.su ./Core/Src/app_packets.cyclo ./Core/Src/app_packets.d ./Core/Src/app_packets.o ./Core/Src/app_packets.su ./Core/Src/app_power.cyclo ./Core/Src/app_power.d ./Core/Src/app_power.o ./Core/Src/app_power.su ./Core/Src/app_rtc.cyclo ./Core/Src/app_rtc.d ./Core/Src/app_rtc.o ./Core/Src/app_rtc.su ./Core/Src/app_sensor.cyclo ./Core/Src/app_sensor.d ./Core/Src/app_sensor.o ./Core/Src/app_sensor.su ./Core/Src/app_setup.cyclo ./Core/Src/app_setup.d ./Core/Src/app_setup.o ./Core/Src/app_setup.su ./Core/Src/app_transmission.cyclo ./Core/Src/app_transmission.d ./Core/Src/app_transmission.o ./Core/Src/app_transmission.su ./Core/Src/freertos.cyclo ./Core/Src/freertos.d ./Core/Src/freertos.o ./Core/Src/freertos.su ./Core/Src/i2c.cyclo ./Core/Src/i2c.d ./Core/Src/i2c.o ./Core/Src/i2c.su ./Core/Src/main.cyclo ./Core/Src/main.d ./Core/Src/main.o ./Core/Src/main.su ./Core/Src/mdm.cyclo ./Core/Src/mdm.d ./Core/Src/mdm.o ./Core/Src/mdm.su ./Core/Src/stm32l4xx_hal_msp.cyclo ./Core/Src/stm32l4xx_hal_msp.d ./Core/Src/stm32l4xx_hal_msp.o ./Core/Src/stm32l4xx_hal_msp.su ./Core/Src/stm32l4xx_it.cyclo ./Core/Src/stm32l4xx_it.d ./Core/Src/stm32l4xx_it.o ./Core/Src/stm32l4xx_it.su ./Core/Src/syscalls.cyclo ./Core/Src/syscalls.d ./Core/Src/syscalls.o ./Core/Src/syscalls.su ./Core/Src/sysmem.cyclo ./Core/Src/sysmem.d ./Core/Src/sysmem.o ./Core/Src/sysmem.su ./Core/Src/system_stm32l4xx.cyclo ./Core/Src/system_stm32l4xx.d ./Core/Src/system_stm32l4xx.o ./Core/Src/system_stm32l4xx.su

.PHONY: clean-Core-2f-Src

