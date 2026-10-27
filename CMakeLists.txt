cmake_minimum_required(VERSION 3.16)

# Release only avoids the toolchain's Debug flag (-debug); optimisation flags
# are set explicitly below because the toolchain's Release flags are empty.
set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type")
set(ZCCTARGET sms CACHE STRING "z88dk target")
set(CMAKE_TOOLCHAIN_FILE /snap/z88dk/current/share/z88dk/cmake/Toolchain-zcc.cmake CACHE FILEPATH "z88dk CMake toolchain file")

project(shooter C ASM)

option(GG "Build Game Gear ROM" OFF)
set(DEVKITSMS_BASE "${CMAKE_CURRENT_SOURCE_DIR}/../devkitSMS" CACHE PATH "Path to devkitSMS root directory")
set(SMSLIB_INCDIR "${DEVKITSMS_BASE}/SMSlib/src")
set(EMU "gearsystem.exe" CACHE STRING "SMS emulator command")

find_package(Python3 3.6 REQUIRED COMPONENTS Interpreter)
find_program(MAKE_EXECUTABLE NAMES gmake make REQUIRED)
find_program(Z88DK_DIS_EXECUTABLE z88dk-dis)

# The toolchain file applies +${ZCCTARGET} during project(), so GG is selected
# via -subtype=gamegear on top of +sms (matching the Makefile).
if(GG)
  set(ROM_EXT gg)
  set(TILE_OPTS --gamegear)
  set(ZCC_DEF_FLAGS -DTARGET_GG)
  set(ZCC_SUBTYPE -subtype=gamegear)
  set(SMSLIB_NAME SMSlib_GG)
else()
  set(ROM_EXT sms)
  set(TILE_OPTS "")
  set(ZCC_DEF_FLAGS -DVDPTYPE_DETECTION)
  set(ZCC_SUBTYPE "")
  set(SMSLIB_NAME SMSlib)
endif()

set(PROGNAME shooter)
set(ASSETS ship left_ship right_ship missile)

# Converted assets go in the build dir so SMS and GG builds don't share palettes.
set(ASSET_OUTPUTS "")
foreach(name IN LISTS ASSETS)
  set(base ${CMAKE_CURRENT_BINARY_DIR}/${name})
  add_custom_command(
    OUTPUT ${base}.tiles ${base}.pal
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/sms_converter.py --tile8x16 --remove-blank --no-map --nomirror ${TILE_OPTS} ${CMAKE_CURRENT_SOURCE_DIR}/${name}.png ${base}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${name}.png ${CMAKE_CURRENT_SOURCE_DIR}/sms_converter.py
    COMMENT "Converting ${name}.png"
  )
  list(APPEND ASSET_OUTPUTS ${base}.tiles ${base}.pal)
endforeach()
add_custom_target(assets DEPENDS ${ASSET_OUTPUTS})

# SMSlib is always re-made (its own Makefile is incremental) so library source
# changes are picked up, then copied into the build dir only if it changed.
# Keeping the copy here means cleaning one build dir doesn't remove the library
# used by another. SMSlib compiles its shared objects once for both libs and
# adds -DTARGET_GG to the GG-specific ones itself, so always pass
# VDPTYPE_DETECTION. Concurrent builds of build/ and build-gg/ still share
# SMSlib/src, so don't build both in parallel.
set(SMSLIB_LIB ${CMAKE_CURRENT_BINARY_DIR}/z${SMSLIB_NAME}.lib)
add_custom_target(build_smslib
  COMMAND ${MAKE_EXECUTABLE} -C ${SMSLIB_INCDIR} CC=zcc CONFIG+=-DVDPTYPE_DETECTION
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${SMSLIB_INCDIR}/${SMSLIB_NAME}.lib ${SMSLIB_LIB}
  BYPRODUCTS ${SMSLIB_LIB}
  COMMENT "Building SMSlib for z88dk"
  USES_TERMINAL
)

add_executable(${PROGNAME} shooter.c ship.asm)
set_target_properties(${PROGNAME} PROPERTIES
  SUFFIX ".${ROM_EXT}"
  LINK_DEPENDS ${SMSLIB_LIB}
  # Side outputs of zcc -m -create-app that CMake doesn't know about.
  ADDITIONAL_CLEAN_FILES "${PROGNAME}.map;${PROGNAME}_BSS.bin;${PROGNAME}_DATA.bin"
)

target_include_directories(${PROGNAME} PRIVATE ${SMSLIB_INCDIR})
target_compile_options(${PROGNAME} PRIVATE
  ${ZCC_SUBTYPE}
  $<$<COMPILE_LANGUAGE:C>:${ZCC_DEF_FLAGS} -custom-copt-rules=${SMSLIB_INCDIR}/rules.copt -compiler=sdcc -SO3 -O3>
  $<$<COMPILE_LANGUAGE:ASM>:-Ca-I${CMAKE_CURRENT_BINARY_DIR}>
)
target_link_options(${PROGNAME} PRIVATE ${ZCC_SUBTYPE} ${ZCC_DEF_FLAGS} -pragma-redirect:fputc_cons=_SMS_putchar -m -create-app -L${CMAKE_CURRENT_BINARY_DIR} -lz${SMSLIB_NAME})

set_property(SOURCE ship.asm APPEND PROPERTY OBJECT_DEPENDS ${ASSET_OUTPUTS})
add_dependencies(${PROGNAME} assets build_smslib)

add_custom_target(run
  COMMAND ${EMU} $<TARGET_FILE:${PROGNAME}>
  DEPENDS ${PROGNAME}
  USES_TERMINAL
)
if(Z88DK_DIS_EXECUTABLE)
  add_custom_target(dis
    COMMAND ${Z88DK_DIS_EXECUTABLE} -x $<TARGET_FILE_DIR:${PROGNAME}>/${PROGNAME}.map $<TARGET_FILE:${PROGNAME}>
    DEPENDS ${PROGNAME}
    USES_TERMINAL
  )
endif()
