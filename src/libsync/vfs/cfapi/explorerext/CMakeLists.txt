# SPDX-FileCopyrightText: 2026 PIMHub LTDA
# SPDX-License-Identifier: GPL-2.0-or-later

# Explorer itself loads this library (the handler of the drag and drop). It uses nothing but the Windows API, linked
# statically, so that no library of the client ends up inside Explorer.
unset(CMAKE_CXX_CLANG_TIDY)

configure_file(explorerextensionconfig.h.in ${CMAKE_CURRENT_BINARY_DIR}/explorerextensionconfig.h)

add_library(ExplorerExtension MODULE
    explorerextension.cpp
    explorerextension.def
)

if (COMMAND nextcloud_add_windows_version_resource)
    nextcloud_add_windows_version_resource(ExplorerExtension)
endif()

set_target_properties(ExplorerExtension PROPERTIES
    AUTOMOC OFF
    AUTOUIC OFF
    AUTORCC OFF
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    LIBRARY_OUTPUT_NAME ${EXPLORER_EXTENSION_LIB_NAME}
    RUNTIME_OUTPUT_NAME ${EXPLORER_EXTENSION_LIB_NAME}
    LIBRARY_OUTPUT_DIRECTORY ${BIN_OUTPUT_DIRECTORY}
    RUNTIME_OUTPUT_DIRECTORY ${BIN_OUTPUT_DIRECTORY}
)

target_compile_features(ExplorerExtension PRIVATE cxx_std_17)
target_compile_definitions(ExplorerExtension PRIVATE UNICODE _UNICODE)
target_include_directories(ExplorerExtension PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(ExplorerExtension PRIVATE cldapi shell32 shlwapi ole32 user32)

install(TARGETS ExplorerExtension
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES $<TARGET_PDB_FILE:ExplorerExtension> DESTINATION bin OPTIONAL)
