cmake_minimum_required(VERSION 3.16)
project(batchTerminator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_definitions(-DUNICODE -D_UNICODE)

set(SOURCES
    src/main.cpp
    src/Watchdog.cpp
    src/ProcessInfo.cpp
    src/ProcessEnumerator.cpp
    src/ConsoleRenderer.cpp
    src/Utils.cpp
    src/Config.cpp
    src/Logger.cpp
    src/InstanceLock.cpp
)

add_executable(batchTerminator ${SOURCES})

target_include_directories(batchTerminator PRIVATE include)

# Need to link Advapi32 (for ConvertStringSecurityDescriptorToSecurityDescriptorW and ACL functions)
target_link_libraries(batchTerminator PRIVATE Advapi32)
# Also Psapi (if you use GetProcessMemoryInfo) and others if needed:
target_link_libraries(batchTerminator PRIVATE Psapi)