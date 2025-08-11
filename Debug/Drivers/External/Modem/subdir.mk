################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Drivers/External/Modem/mdm.c 

OBJS += \
./Drivers/External/Modem/mdm.o 

C_DEPS += \
./Drivers/External/Modem/mdm.d 


# Each subdirectory must supply rules for building sources it contributes
Drivers/External/Modem/%.o Drivers/External/Modem/%.su Drivers/External/Modem/%.cyclo: ../Drivers/External/Modem/%.c Drivers/External/Modem/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32L476xx -c -I../Core/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32L4xx/Include -I../Drivers/CMSIS/Include -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Sensors" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Modem" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/App/Inc" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Drivers-2f-External-2f-Modem

clean-Drivers-2f-External-2f-Modem:
	-$(RM) ./Drivers/External/Modem/mdm.cyclo ./Drivers/External/Modem/mdm.d ./Drivers/External/Modem/mdm.o ./Drivers/External/Modem/mdm.su

.PHONY: clean-Drivers-2f-External-2f-Modem

