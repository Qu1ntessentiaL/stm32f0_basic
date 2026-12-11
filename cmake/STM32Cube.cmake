# STM32CubeF0: CMSIS (ядро и device header). HAL в сборку не входит.

function(add_stm32cube)
    set(STM32_CUBE_DIR ${CMAKE_SOURCE_DIR}/STM32CubeF0_v1.11.6)

    add_subdirectory(${STM32_CUBE_DIR}/CMSIS)
    # add_subdirectory(${STM32_CUBE_DIR}/STM32F0xx_HAL_Driver)

    message(STATUS "STM32CubeF0: ${STM32_CUBE_DIR}")
endfunction()
