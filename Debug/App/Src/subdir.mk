################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../App/Src/app_fsm.c \
../App/Src/check_iis.c \
../App/Src/cli_task.c \
../App/Src/modem_task.c \
../App/Src/sensor_mgr.c 

OBJS += \
./App/Src/app_fsm.o \
./App/Src/check_iis.o \
./App/Src/cli_task.o \
./App/Src/modem_task.o \
./App/Src/sensor_mgr.o 

C_DEPS += \
./App/Src/app_fsm.d \
./App/Src/check_iis.d \
./App/Src/cli_task.d \
./App/Src/modem_task.d \
./App/Src/sensor_mgr.d 


# Each subdirectory must supply rules for building sources it contributes
App/Src/%.o App/Src/%.su App/Src/%.cyclo: ../App/Src/%.c App/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32L476xx -c -I../Core/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc -I../Drivers/STM32L4xx_HAL_Driver/Inc/Legacy -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../Drivers/CMSIS/Device/ST/STM32L4xx/Include -I../Drivers/CMSIS/Include -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Sensors" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/Drivers/External/Modem" -I"C:/Users/gianp/STM32CubeIDE/workspace_1.18.1/ORIONEGP-V02/App/Inc" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-App-2f-Src

clean-App-2f-Src:
	-$(RM) ./App/Src/app_fsm.cyclo ./App/Src/app_fsm.d ./App/Src/app_fsm.o ./App/Src/app_fsm.su ./App/Src/check_iis.cyclo ./App/Src/check_iis.d ./App/Src/check_iis.o ./App/Src/check_iis.su ./App/Src/cli_task.cyclo ./App/Src/cli_task.d ./App/Src/cli_task.o ./App/Src/cli_task.su ./App/Src/modem_task.cyclo ./App/Src/modem_task.d ./App/Src/modem_task.o ./App/Src/modem_task.su ./App/Src/sensor_mgr.cyclo ./App/Src/sensor_mgr.d ./App/Src/sensor_mgr.o ./App/Src/sensor_mgr.su

.PHONY: clean-App-2f-Src

