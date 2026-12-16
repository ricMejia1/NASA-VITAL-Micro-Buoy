from pathlib import Path
import os, subprocess, shutil
root=Path(__file__).resolve().parent
gcc = os.environ.get('ARM_NONE_EABI_GCC') or shutil.which('arm-none-eabi-gcc')
if not gcc:
    raise SystemExit('Set ARM_NONE_EABI_GCC to the full path of arm-none-eabi-gcc.exe, or add its directory to PATH.')
incs=['Core/Inc','Drivers/STM32F4xx_HAL_Driver/Inc','Drivers/STM32F4xx_HAL_Driver/Inc/Legacy','Drivers/BSP/STM32F4xx-Nucleo','Drivers/CMSIS/Device/ST/STM32F4xx/Include','Drivers/CMSIS/Include']
sources=list((root/'Core/Src').glob('*.c'))+list((root/'Core/Src/FatFs').glob('*.c'))+list((root/'Drivers/STM32F4xx_HAL_Driver/Src').glob('*.c'))+[root/'Drivers/BSP/STM32F4xx-Nucleo/stm32f4xx_nucleo.c',root/'Core/Startup/startup_stm32f446retx.s']
out=root/'build';out.mkdir(exist_ok=True)
cmd=[str(gcc),'-mcpu=cortex-m4','-mthumb','-mfpu=fpv4-sp-d16','-mfloat-abi=hard','-std=gnu11','-DUSE_NUCLEO_64','-DUSE_HAL_DRIVER','-DSTM32F446xx','-O0','-g','-ffunction-sections','-fdata-sections','-Wall']
cmd+=['-I'+str(root/x) for x in incs]+[str(x) for x in sources]
cmd+=['-T'+str(root/'STM32F446RETX_FLASH.ld'),'--specs=nano.specs','--specs=nosys.specs','-Wl,--gc-sections','-u','_printf_float','-o',str(out/'buoy_integrated.elf'),'-lm']
subprocess.run(cmd,cwd=root,check=True)
print('Built integrated prototype firmware (writes BUOY2.CSV)',out/'buoy_integrated.elf')
