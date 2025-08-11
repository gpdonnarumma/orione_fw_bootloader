################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Drivers/AppDrivers/STTS22HTR.c \
../Drivers/AppDrivers/iis2dh.c 

OBJS += \
./Drivers/AppDrivers/STTS22HTR.o \
./Drivers/AppDrivers/iis2dh.o 

C_DEPS += \
./Drivers/AppDrivers/STTS22HTR.d \
./Drivers/AppDrivers/iis2dh.d 


# Each subdirectory must supply rules for building sources it contributes
Drivers/AppDrivers/%.o Drivers/AppDrivers/%.su Drivers/AppDrivers/%.cyclo: ../Drivers/AppDrivers/%.c Drivers/AppDrivers/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32L476xx -c -I../Core/Inc -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/AppDrivers" -I../Drivers/STM32L4xx_HAL_Driver/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32L4xx/Include -I../Drivers/CMSIS/Include -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Sensors" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Modem" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/App/Inc" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Drivers-2f-AppDrivers

clean-Drivers-2f-AppDrivers:
	-$(RM) ./Drivers/AppDrivers/STTS22HTR.cyclo ./Drivers/AppDrivers/STTS22HTR.d ./Drivers/AppDrivers/STTS22HTR.o ./Drivers/AppDrivers/STTS22HTR.su ./Drivers/AppDrivers/iis2dh.cyclo ./Drivers/AppDrivers/iis2dh.d ./Drivers/AppDrivers/iis2dh.o ./Drivers/AppDrivers/iis2dh.su

.PHONY: clean-Drivers-2f-AppDrivers

