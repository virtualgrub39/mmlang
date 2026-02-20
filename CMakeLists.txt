cmake_minimum_required (VERSION 3.20)
project (mml LANGUAGES C)

# Library sources

set (mmlsrc "source/mmlang.h" "source/mmerror.c" "source/mmlexer.c" "source/mmparser.c")

# Object files

add_library (mmlobj OBJECT ${mmlsrc})
set_property (TARGET mmlobj PROPERTY POSITION_INDEPENDENT_CODE ON)

# Compile options

target_compile_options(mmlobj PRIVATE
    -Wall -Wextra -Werror -Wno-unused-variable
)
target_compile_features(mmlobj PUBLIC c_std_23)

# Also export header

target_include_directories(mmlobj
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/source>
        $<INSTALL_INTERFACE:include>
)
target_sources(mmlobj PUBLIC FILE_SET HEADERS BASE_DIRS source FILES source/mmlang.h)

# Libraries themselves

add_library(mml_shared SHARED $<TARGET_OBJECTS:mmlobj>)
set_target_properties(mml_shared PROPERTIES OUTPUT_NAME "mml")

add_library(mml_static STATIC $<TARGET_OBJECTS:mmlobj>)
set_target_properties(mml_static PROPERTIES OUTPUT_NAME "mml")

target_include_directories(mml_shared
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/source>
    $<INSTALL_INTERFACE:include>
)

target_include_directories(mml_static
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/source>
    $<INSTALL_INTERFACE:include>
)

add_library(mml::mml ALIAS mml_shared)
add_library(mml::mml_static ALIAS mml_static)

# Installation stuff

include(GNUInstallDirs) 

install(TARGETS mml_shared mml_static
    EXPORT mmlTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}   
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} 
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}  
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(FILES source/mmlang.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT mmlTargets
    FILE mmlTargets.cmake
    NAMESPACE mml::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mml
)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/mmlConfigVersion.cmake
    VERSION 1.0.0
    COMPATIBILITY AnyNewerVersion
)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/mmlConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/mmlConfig.cmake
    @ONLY
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/mmlConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/mmlConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mml
)
