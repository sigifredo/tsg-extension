cmake_minimum_required(VERSION 3.16)
project(TsgExtension LANGUAGES CXX VERSION 0.11.0)

include(cmake/build.cmake)
include(cmake/deps.cmake)

# ActivityGuard usa Foundation en macOS (App Nap), así que allí se compila un .mm.
if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 23)
endif()

set(HEADERS
    include/RegisterTypes.hpp
    include/TsgExtension.hpp
    include/platform/ActivityGuard.hpp
    include/stream/ZmqPublisher.hpp
    include/stream/ZmqSubscriber.hpp
)

set(SOURCES
    src/RegisterTypes.cpp
    src/TsgExtension.cpp
    src/stream/ZmqPublisher.cpp
    src/stream/ZmqSubscriber.cpp
)

if(APPLE)
    list(APPEND SOURCES src/platform/ActivityGuard.mm)
else()
    list(APPEND SOURCES src/platform/ActivityGuard.cpp)
endif()

# Genera Version.hpp con la versión de project(); es la única fuente de la versión.
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/Version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/include/Version.hpp
)

add_library(tsg_extension SHARED ${SOURCES} ${HEADERS})

target_include_directories(tsg_extension PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}/include
)

target_link_libraries(tsg_extension PRIVATE
    godot::cpp
    libzmq-static
)

if(APPLE)
    set_source_files_properties(src/platform/ActivityGuard.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(tsg_extension PRIVATE "-framework Foundation")
endif()

# En Linux, libstdc++ y libgcc van dentro de la biblioteca: solo depende de libc. Con --exclude-libs los símbolos de las
# bibliotecas estáticas (libstdc++, libgcc, libzmq, godot-cpp) no se exportan: si se exportaran, el cargador los mezclaría con los
# de la libstdc++ del proceso anfitrión y libzmq se caería al formatear texto con iostream en cuanto se abre una conexión.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(tsg_extension PRIVATE -static-libstdc++ -static-libgcc -Wl,--exclude-libs,ALL)
endif()

get_target_property(GODOTCPP_SUFFIX godot-cpp GODOTCPP_SUFFIX)

# El nombre debe coincidir con las rutas de demo/bin/tsg_extension.gdextension.
set_target_properties(tsg_extension PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "tsg_extension${GODOTCPP_SUFFIX}"
    LIBRARY_OUTPUT_DIRECTORY "$<1:${CMAKE_SOURCE_DIR}/demo/bin>"
    POSITION_INDEPENDENT_CODE ON
)
