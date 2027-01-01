# Build the bootloader.
#
#   cmake -S bootloader -B bootloader/build
#   cmake --build bootloader/build                        # both boards
#   cmake --build bootloader/build --target wavetooeasy   # or propboard
#
# The result is <build>/<board>/bootloader.bin, to be flashed at 0x08000000.
#
# The compiler is the newest arm-none-eabi-gcc of the ronnatech Arduino
# package, or else the one in the PATH. To use another one:
#
#   cmake -S bootloader -B bootloader/build -DCMAKE_C_COMPILER=/opt/gcc/bin/arm-none-eabi-gcc
#
# The settings are those of the Release configuration of the Eclipse project
# this bootloader was first built with, and the same as in build.sh.

cmake_minimum_required(VERSION 3.20)

if(NOT CMAKE_TOOLCHAIN_FILE)
	set(CMAKE_SYSTEM_NAME Generic)
	set(CMAKE_SYSTEM_PROCESSOR arm)
	# A test program cannot be linked without the linker script.
	set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

	if(NOT CMAKE_C_COMPILER)
		file(GLOB packaged
			"$ENV{HOME}/.arduino15/packages/ronnatech/tools/arm-none-eabi-gcc/*/bin")
		list(SORT packaged COMPARE NATURAL ORDER DESCENDING)
		find_program(CMAKE_C_COMPILER arm-none-eabi-gcc HINTS ${packaged} REQUIRED)
	endif()
endif()

project(bootloader LANGUAGES C ASM)

# The code was written for gnu11: newer compilers default to gnu23.
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

# The objects are linked in this order. The external memory controllers do not
# exist on the STM32F401.
file(GLOB drivers stm32f4xx/src/*.c)
list(FILTER drivers EXCLUDE REGEX "/stm32f4xx_(fsmc|fmc)\\.c$")
file(GLOB fatfs fatfs/*.c)
set(sources ${drivers} ${fatfs} main.c sdcard.c startup_stm32f401xx.S)

set(cpu_flags -mcpu=cortex-m4 -mthumb)
set(linker_script ${CMAKE_CURRENT_SOURCE_DIR}/STM32F401RCT6.ld)

# Newer linkers warn that the code shares its segment with .init_array, which
# is writable. It all lives in flash memory.
execute_process(COMMAND ${CMAKE_C_COMPILER} -Wl,--help
	OUTPUT_VARIABLE linker_help ERROR_QUIET)
if(linker_help MATCHES "--no-warn-rwx-segments")
	set(no_warn_rwx -Wl,--no-warn-rwx-segments)
endif()

get_filename_component(toolchain_bin ${CMAKE_C_COMPILER} DIRECTORY)
find_program(SIZE arm-none-eabi-size HINTS ${toolchain_bin} REQUIRED)

function(add_bootloader board)
	string(TOUPPER ${board} define)
	set(out ${CMAKE_BINARY_DIR}/${board})

	add_executable(${board} ${sources})
	set_target_properties(${board} PROPERTIES
		OUTPUT_NAME bootloader
		SUFFIX .elf
		RUNTIME_OUTPUT_DIRECTORY ${out}
		LINK_DEPENDS ${linker_script})

	target_compile_definitions(${board} PRIVATE
		STM32F401xx USE_STDPERIPH_DRIVER printf=iprintf HSE_VALUE=10000000
		BOOTLOADER_${define})
	target_include_directories(${board} PRIVATE
		CMSIS/Device/ST/STM32F4xx/Include stm32f4xx/inc . fatfs CMSIS/Include)
	target_compile_options(${board} PRIVATE
		${cpu_flags} -Os
		-fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections
		-Wall)
	target_link_options(${board} PRIVATE
		${cpu_flags} -T ${linker_script} -Wl,--gc-sections ${no_warn_rwx}
		-Wl,-Map,${out}/bootloader.map --specs=nano.specs --specs=nosys.specs)

	# The image cannot outgrow the bootloader's 16K: the linker script
	# refuses it.
	add_custom_command(TARGET ${board} POST_BUILD
		COMMAND ${CMAKE_OBJCOPY} -O binary
			$<TARGET_FILE:${board}> ${out}/bootloader.bin
		COMMAND ${SIZE} $<TARGET_FILE:${board}>
		BYPRODUCTS ${out}/bootloader.bin ${out}/bootloader.map)
endfunction()

add_bootloader(wavetooeasy)
add_bootloader(propboard)
