cmake_minimum_required(VERSION 3.21)

project(GoldSrcSpriteStudio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

option(BUILD_TESTING "Build automated test suite" ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Svg Concurrent)

if(BUILD_TESTING)
    find_package(Qt6 6.2 REQUIRED COMPONENTS Test)
endif()

# Core non-UI library (SPR format, ImageIO, Palette/Quantizer, Document, Animation, Localization)
add_library(goldsrc_core STATIC
    src/core/sprite/SprTypes.h
    src/core/sprite/SpriteData.h
    src/core/sprite/SpriteData.cpp
    src/core/sprite/SpriteRenderer.h
    src/core/sprite/SpriteRenderer.cpp
    src/core/palette/PaletteUtils.h
    src/core/palette/PaletteUtils.cpp
    src/core/palette/ColorQuantizer.h
    src/core/palette/ColorQuantizer.cpp
    src/core/history/UndoCommands.h
    src/core/history/UndoCommands.cpp
    src/core/document/SpriteDocument.h
    src/core/document/SpriteDocument.cpp
    src/core/animation/AnimationController.h
    src/core/animation/AnimationController.cpp
    src/io/filesystem/AtomicFileWriter.h
    src/io/filesystem/AtomicFileWriter.cpp
    src/io/spr/BinaryStream.h
    src/io/spr/SprReader.h
    src/io/spr/SprReader.cpp
    src/io/spr/SprWriter.h
    src/io/spr/SprWriter.cpp
    src/io/image/TgaCodec.h
    src/io/image/TgaCodec.cpp
    src/io/image/ImageIO.h
    src/io/image/ImageIO.cpp
    src/localization/TranslationManager.h
    src/localization/TranslationManager.cpp
    resources/resources.qrc
)

target_include_directories(goldsrc_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(goldsrc_core PUBLIC
    Qt6::Core
    Qt6::Gui
)

# Editor UI library
add_library(goldsrc_editor STATIC
    src/app/Application.h
    src/app/Application.cpp
    src/app/SettingsKeys.h
    src/editor/tools/ToolTypes.h
    src/editor/tools/DrawingTools.h
    src/editor/tools/DrawingTools.cpp
    src/editor/canvas/SpriteCanvasWidget.h
    src/editor/canvas/SpriteCanvasWidget.cpp
    src/editor/timeline/TimelineWidget.h
    src/editor/timeline/TimelineWidget.cpp
    src/themes/ThemeManager.h
    src/themes/ThemeManager.cpp
    src/platform/PlatformIntegration.h
    src/platform/PlatformIntegration.cpp
    src/ui/commands/ShortcutManager.h
    src/ui/commands/ShortcutManager.cpp
    src/ui/widgets/IconHelper.h
    src/ui/widgets/IconHelper.cpp
    src/ui/widgets/PaletteWidget.h
    src/ui/widgets/PaletteWidget.cpp
    src/ui/panels/ToolBoxWidget.h
    src/ui/panels/ToolBoxWidget.cpp
    src/ui/panels/FrameListWidget.h
    src/ui/panels/FrameListWidget.cpp
    src/ui/panels/PropertiesPanelWidget.h
    src/ui/panels/PropertiesPanelWidget.cpp
    src/ui/dialogs/NewSpriteDialog.h
    src/ui/dialogs/NewSpriteDialog.cpp
    src/ui/dialogs/ResizeDialog.h
    src/ui/dialogs/ResizeDialog.cpp
    src/ui/dialogs/AboutDialog.h
    src/ui/dialogs/AboutDialog.cpp
    src/ui/dialogs/ImportImageDialog.h
    src/ui/dialogs/ImportImageDialog.cpp
    src/ui/dialogs/ExportDialog.h
    src/ui/dialogs/ExportDialog.cpp
    src/ui/preferences/PreferencesDialog.h
    src/ui/preferences/PreferencesDialog.cpp
    src/ui/mainwindow/MainWindow.h
    src/ui/mainwindow/MainWindow.cpp
)

target_link_libraries(goldsrc_editor PUBLIC
    goldsrc_core
    Qt6::Widgets
    Qt6::Svg
    Qt6::Concurrent
)

foreach(target_name goldsrc_core goldsrc_editor)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

# Native Desktop Application Executable
qt_add_executable(GoldSrcSpriteStudio
    src/app/main.cpp
)

set_target_properties(GoldSrcSpriteStudio PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "GoldSrc Sprite Studio"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.goldsrcspritestudio.app"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

target_link_libraries(GoldSrcSpriteStudio PRIVATE goldsrc_editor)

include(GNUInstallDirs)
install(TARGETS GoldSrcSpriteStudio
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
