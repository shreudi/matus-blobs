cmake_minimum_required(VERSION 3.21)

project(matus-blobs VERSION 0.2.0 LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

set(INSTALL_QMLDIR "lib/qt6/qml" CACHE STRING "QML module install directory (relative to CMAKE_INSTALL_PREFIX)")
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Qml ShaderTools)

if(COMMAND qt_standard_project_setup)
    qt_standard_project_setup(REQUIRES 6.5)
endif()

qt_add_qml_module(matus-blobs
    URI MatusBlobs
    VERSION 1.0
    SOURCES
        src/blobgroup.hpp
        src/blobgroup.cpp
        src/blobmaterial.hpp
        src/blobmaterial.cpp
        src/blobshape.hpp
        src/blobshape.cpp
        src/blobrect.hpp
        src/blobrect.cpp
        src/blobinvertedrect.hpp
        src/blobinvertedrect.cpp
)

qt_add_shaders(matus-blobs "matus_blob_shaders"
    OPTIMIZED
    GLSL "300es,330"
    HLSL 50
    MSL 12
    PREFIX "/"
    FILES
        shaders/blob.frag
        shaders/blob.vert
)

set_target_properties(matus-blobs PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 0
)

target_include_directories(matus-blobs PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_compile_options(matus-blobs PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
)

target_link_libraries(matus-blobs PRIVATE Qt6::Quick)

qt_query_qml_module(matus-blobs
    PLUGIN_TARGET _matus_blobs_plugin
    TARGET_PATH _matus_blobs_target_path
    QMLDIR _matus_blobs_qmldir
    TYPEINFO _matus_blobs_typeinfo
)

set(_matus_blobs_module_dir "${INSTALL_QMLDIR}/${_matus_blobs_target_path}")

if(IS_ABSOLUTE "${_matus_blobs_module_dir}")
    set(_matus_blobs_abs_module_dir "${_matus_blobs_module_dir}")
else()
    set(_matus_blobs_abs_module_dir "/${_matus_blobs_module_dir}")
endif()
if(IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
    set(_matus_blobs_abs_libdir "${CMAKE_INSTALL_LIBDIR}")
else()
    set(_matus_blobs_abs_libdir "/${CMAKE_INSTALL_LIBDIR}")
endif()
file(RELATIVE_PATH _matus_blobs_plugin_to_lib "${_matus_blobs_abs_module_dir}" "${_matus_blobs_abs_libdir}")
set_property(TARGET "${_matus_blobs_plugin}" APPEND PROPERTY INSTALL_RPATH "$ORIGIN/${_matus_blobs_plugin_to_lib}")

install(TARGETS matus-blobs
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

install(TARGETS "${_matus_blobs_plugin}"
    LIBRARY DESTINATION "${_matus_blobs_module_dir}"
    RUNTIME DESTINATION "${_matus_blobs_module_dir}"
)

install(FILES
    "${_matus_blobs_qmldir}"
    "${_matus_blobs_typeinfo}"
    DESTINATION "${_matus_blobs_module_dir}"
)
