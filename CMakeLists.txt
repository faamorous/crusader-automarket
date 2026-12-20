cmake_minimum_required(VERSION 3.30)

project(automarket VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(automarket SHARED src/dllmain.cpp
                              src/log.cpp
                              src/menu.cpp
                              src/psutils.cpp
                              src/signature.cpp
                              src/internal.cpp
)

set_target_properties(automarket PROPERTIES OUTPUT_NAME "dplayx" PREFIX "")

add_subdirectory(src/include/minhook)

target_link_libraries(automarket PRIVATE minhook
                                 PRIVATE ws2_32
)

target_include_directories(automarket PUBLIC
                      "${PROJECT_SOURCE_DIR}/src"
                      "${PROJECT_SOURCE_DIR}/src/menu"
                      "${PROJECT_SOURCE_DIR}/src/include"
                      "${PROJECT_SOURCE_DIR}/src/include/directx"
)

target_compile_options(automarket PUBLIC -fpermissive -static -static-libgcc -static-libstdc++)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -static -static-libgcc -static-libstdc++")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static -static-libgcc -static-libstdc++")

include(CTest)
if(BUILD_TESTING)
    foreach(test_name settings ledger trade)
        add_executable(${test_name}_test tests/${test_name}_test.cpp)
        target_compile_options(${test_name}_test PRIVATE -UNDEBUG)
        add_test(NAME ${test_name} COMMAND ${test_name}_test)
    endforeach()
endif()
