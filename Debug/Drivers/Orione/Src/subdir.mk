################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Drivers/Orione/Src/orione_camera.c \
../Drivers/Orione/Src/orione_gnss.c \
../Drivers/Orione/Src/orione_hal.c \
../Drivers/Orione/Src/orione_modem.c \
../Drivers/Orione/Src/orione_sensors.c 

OBJS += \
./Drivers/Orione/Src/orione_camera.o \
./Drivers/Orione/Src/orione_gnss.o \
./Drivers/Orione/Src/orione_hal.o \
./Drivers/Orione/Src/orione_modem.o \
./Drivers/Orione/Src/orione_sensors.o 

C_DEPS += \
./Drivers/Orione/Src/orione_camera.d \
./Drivers/Orione/Src/orione_gnss.d \
./Drivers/Orione/Src/orione_hal.d \
./Drivers/Orione/Src/orione_modem.d \
./Drivers/Orione/Src/orione_sensors.d 


# Each subdirectory must supply rules for building sources it contributes
Drivers/Orione/Src/%.o Drivers/Orione/Src/%.su Drivers/Orione/Src/%.cyclo: ../Drivers/Orione/Src/%.c Drivers/Orione/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32L476xx -c -I../Core/Inc -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/AppDrivers" -I../Drivers/STM32L4xx_HAL_Driver/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32L4xx/Include -I../Drivers/CMSIS/Include -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/Orione/Inc" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/App/Inc" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Drivers-2f-Orione-2f-Src

clean-Drivers-2f-Orione-2f-Src:
	-$(RM) ./Drivers/Orione/Src/orione_camera.cyclo ./Drivers/Orione/Src/orione_camera.d ./Drivers/Orione/Src/orione_camera.o ./Drivers/Orione/Src/orione_camera.su ./Drivers/Orione/Src/orione_gnss.cyclo ./Drivers/Orione/Src/orione_gnss.d ./Drivers/Orione/Src/orione_gnss.o ./Drivers/Orione/Src/orione_gnss.su ./Drivers/Orione/Src/orione_hal.cyclo ./Drivers/Orione/Src/orione_hal.d ./Drivers/Orione/Src/orione_hal.o ./Drivers/Orione/Src/orione_hal.su ./Drivers/Orione/Src/orione_modem.cyclo ./Drivers/Orione/Src/orione_modem.d ./Drivers/Orione/Src/orione_modem.o ./Drivers/Orione/Src/orione_modem.su ./Drivers/Orione/Src/orione_sensors.cyclo ./Drivers/Orione/Src/orione_sensors.d ./Drivers/Orione/Src/orione_sensors.o ./Drivers/Orione/Src/orione_sensors.su

.PHONY: clean-Drivers-2f-Orione-2f-Src

