# CMakeList.txt : CMake project for EmbeddedIOServicesUnitTests, include source and define
# project specific logic here.
#
cmake_minimum_required (VERSION 3.30[3.30])

set(TARGET		EmbeddedIOServicesUnitTests)
set(HDR_DIR		include)
set(SRCS_DIR	src)
set(ATTINY427EXPANDER_HDR_DIR		../HardwareAbstractions/ATTiny427Expander/include)
set(ATTINY427EXPANDER_SRCS_DIR	../HardwareAbstractions/ATTiny427Expander/src)

project(${TARGET} CXX)

# headers are always in include/
include_directories(${HDR_DIR})
include_directories(${ATTINY427EXPANDER_HDR_DIR})
# sources are always in src/
file(GLOB_RECURSE SRCS CONFIGURE_DEPENDS ${SRCS_DIR}/*.cpp)
file(GLOB_RECURSE ATTINY427EXPANDER_SRCS CONFIGURE_DEPENDS ${ATTINY427EXPANDER_SRCS_DIR}/*.cpp)

# create executable
add_executable(${TARGET} ${SRCS} ${ATTINY427EXPANDER_SRCS})

# link static libraries
target_link_libraries(${TARGET} EmbeddedIOServices)
target_link_libraries(${TARGET} EmbeddedIOServicesMockedObjects)
Set(FETCHCONTENT_QUIET FALSE)
include(FetchContent)
FetchContent_Declare(
    gtest
    GIT_REPOSITORY    https://github.com/google/googletest
    GIT_TAG           main
    GIT_PROGRESS TRUE
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(gtest)
target_link_libraries(${TARGET} gtest gtest_main gmock)

add_test(ALLTESTS ${TARGET})

# Protocol-only MCP2515 tests; no platform SPI driver is linked.
add_executable(MCP2515_CANServiceTests
    ../HardwareAbstractions/MCP2515/test/MCP2515_CANServiceTests.cpp
    ../HardwareAbstractions/MCP2515/src/MCP2515_CANService.cpp)
target_include_directories(MCP2515_CANServiceTests PRIVATE
    ../HardwareAbstractions/MCP2515/include)
target_link_libraries(MCP2515_CANServiceTests PRIVATE EmbeddedIOServices gtest_main)
add_test(NAME MCP2515_CANServiceTests COMMAND MCP2515_CANServiceTests)
