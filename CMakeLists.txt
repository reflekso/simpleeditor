cmake_minimum_required(VERSION 3.16)
project(simpleeditor VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Core)

find_package(QTermWidget6 QUIET)
if (NOT TARGET qtermwidget6)
    # Fallback for offline builds: a locally extracted qtermwidget6 package
    # (headers + lib + cmake files) in .qterm-prefix.
    set(_qtw_local "${CMAKE_CURRENT_SOURCE_DIR}/.qterm-prefix")
    if (EXISTS "${_qtw_local}/lib/cmake/qtermwidget6/qtermwidget6-config.cmake")
        list(APPEND CMAKE_PREFIX_PATH "${_qtw_local}")
        set(CMAKE_BUILD_RPATH "${_qtw_local}/lib")
        find_package(QTermWidget6 REQUIRED)
    else()
        message(FATAL_ERROR
            "qtermwidget6 not found. Install qtermwidget-qt6-devel "
            "(sudo xbps-install qtermwidget-qt6-devel) and reconfigure.")
    endif()
endif()

add_executable(simpleeditor
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/config.cpp
    src/config.h
    src/help.cpp
    src/help.h
    src/markdownhighlighter.cpp
    src/markdownhighlighter.h
    src/markdownrenderer.cpp
    src/markdownrenderer.h
    src/markdownview.cpp
    src/markdownview.h
    src/mermaidrenderer.cpp
    src/mermaidrenderer.h
    src/imageview.cpp
    src/imageview.h
    src/vaultindex.cpp
    src/vaultindex.h
    src/graphview.cpp
    src/graphview.h
    src/gitfilesystemmodel.cpp
    src/gitfilesystemmodel.h
    data/resources.qrc
)

target_link_libraries(simpleeditor PRIVATE Qt6::Widgets Qt6::Core qtermwidget6)

install(TARGETS simpleeditor RUNTIME DESTINATION bin)
install(FILES editor.conf DESTINATION share/simpleeditor)
install(FILES README.md LICENSE DESTINATION share/doc/simpleeditor)
install(FILES data/style.qss DESTINATION share/simpleeditor)
install(FILES data/simpleeditor.desktop DESTINATION share/applications)
install(FILES data/simpleeditor.svg DESTINATION share/icons/hicolor/scalable/apps)
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/mmdr/mmdr" AND
    CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    install(PROGRAMS vendor/mmdr/mmdr DESTINATION lib/simpleeditor)
    install(FILES vendor/mmdr/LICENSE DESTINATION share/doc/simpleeditor
            RENAME mmdr-LICENSE)
    install(FILES vendor/mmdr/README.md DESTINATION share/doc/simpleeditor
            RENAME mmdr-README.md)
endif()
