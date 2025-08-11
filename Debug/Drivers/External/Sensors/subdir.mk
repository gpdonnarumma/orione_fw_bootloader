################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Drivers/External/Sensors/STTS22HTR.c \
../Drivers/External/Sensors/iis2dh.c 

OBJS += \
./Drivers/External/Sensors/STTS22HTR.o \
./Drivers/External/Sensors/iis2dh.o 

C_DEPS += \
./Drivers/External/Sensors/STTS22HTR.d \
./Drivers/External/Sensors/iis2dh.d 


# Each subdirectory must supply rules for building sources it contributes
Drivers/External/Sensors/%.o Drivers/External/Sensors/%.su Drivers/External/Sensors/%.cyclo: ../Drivers/External/Sensors/%.c Drivers/External/Sensors/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32L476xx -c -I../Core/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32L4xx/Include -I../Drivers/CMSIS/Include -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Sensors" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Modem" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/App/Inc" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Drivers-2f-External-2f-Sensors

clean-Drivers-2f-External-2f-Sensors:
	-$(RM) ./Drivers/External/Sensors/STTS22HTR.cyclo ./Drivers/External/Sensors/STTS22HTR.d ./Drivers/External/Sensors/STTS22HTR.o ./Drivers/External/Sensors/STTS22HTR.su ./Drivers/External/Sensors/iis2dh.cyclo ./Drivers/External/Sensors/iis2dh.d ./Drivers/External/Sensors/iis2dh.o ./Drivers/External/Sensors/iis2dh.su

.PHONY: clean-Drivers-2f-External-2f-Sensors

