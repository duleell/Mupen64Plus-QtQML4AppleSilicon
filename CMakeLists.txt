cmake_minimum_required(VERSION 3.16)

project(Mupen64PlusQtQML VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Quick QuickDialogs2 Qml QuickEffects Core5Compat)
find_package(Qt6 COMPONENTS QuickControls2 QUIET)
find_package(ZLIB REQUIRED)
if(NOT Qt6QuickControls2_FOUND)
    find_package(Qt6 COMPONENTS QuickControls2Basic QUIET)
    if(NOT Qt6QuickControls2Basic_FOUND)
        find_package(Qt6 COMPONENTS QuickControls2Material QUIET)
    endif()
endif()

qt_standard_project_setup(REQUIRES 6.8)

if(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE "mupen64plus.icns")
    set(PLATFORM_ICON_PATH "resources/icons/mupen64plus.icns")
elseif(WIN32)
    set(PLATFORM_ICON_PATH "resources/icons/mupen64plus.ico")
endif()

set(QML_FILES
    qml/Main.qml
    qml/RomGrid.qml
    qml/SettingsPage.qml
    qml/components/KeySetter.qml
    qml/components/MarqueeLabel.qml
)

qt_add_executable(appMupen64PlusQtQML
    main.cpp
)

set(CMAKE_AUTOMOC ON)  # 显式启用，确保 QML_ELEMENT 自动注册生效
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

qt_add_qml_module(appMupen64PlusQtQML
    URI Mupen64PlusQtQML
    QML_FILES ${QML_FILES}
    RESOURCES
        README.md
        resources/images/not-found.png
        resources/images/controller.png
        resources/images/keyboard.png
        resources/images/mupen64plus.png
        "resources/No-Intro Nintendo - Nintendo 64.dat"
    SOURCES
        src/backend/emulatorhandler.h src/backend/emulatorhandler.cpp
        src/backend/gamepadmanager.h src/backend/gamepadmanager.cpp
        src/models/rommodel.h src/models/rommodel.cpp
        src/models/settingsmodel.h src/models/settingsmodel.cpp
        src/utils/utils.h src/utils/utils.cpp
        src/service/covermanager.h src/service/covermanager.cpp
        src/models/rominfo.h
        src/service/romparser.h src/service/romparser.cpp
        src/service/rommapper.h src/service/rommapper.cpp
)

target_include_directories(appMupen64PlusQtQML PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
    ${CMAKE_CURRENT_SOURCE_DIR}/src/backend
    ${CMAKE_CURRENT_SOURCE_DIR}/src/service
    ${CMAKE_CURRENT_SOURCE_DIR}/src/utils
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appMupen64PlusQtQML PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.duleell.appMupen64PlusQtQML
    MACOSX_BUNDLE_ICON_FILE "${MACOSX_BUNDLE_ICON_FILE}"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appMupen64PlusQtQML PRIVATE
    Qt6::Core
    Qt6::Core5Compat
    Qt6::Quick
    Qt6::QuickDialogs2
    Qt6::Qml
    $<$<BOOL:${Qt6QuickControls2_FOUND}>:Qt6::QuickControls2>
    $<$<BOOL:${Qt6QuickControls2Basic_FOUND}>:Qt6::QuickControls2Basic>
    $<$<BOOL:${Qt6QuickControls2Material_FOUND}>:Qt6::QuickControls2Material>
    Qt6::QuickEffects
    ZLIB::ZLIB
)

# 统一的开发期拷贝逻辑
if(APPLE)
    # 显式路径：直接锁定到 MacOS 的上一级 Resources
    set(OS_RESOURCE_DIR "$<TARGET_FILE_DIR:appMupen64PlusQtQML>/../resources")
else()
    # Windows/Linux 保持同级
    set(OS_RESOURCE_DIR "$<TARGET_FILE_DIR:appMupen64PlusQtQML>")
endif()

# 预定义图标拷贝命令（仅 Mac）
set(MAC_ICON_CMD)
if(APPLE)
    set(MAC_ICON_CMD COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_CURRENT_SOURCE_DIR}/${PLATFORM_ICON_PATH}"
        "${OS_RESOURCE_DIR}/../resources/${MACOSX_BUNDLE_ICON_FILE}")
endif()

add_custom_command(TARGET appMupen64PlusQtQML POST_BUILD
    # # 拷贝图标
    ${MAC_ICON_CMD}

    # 拷贝目录
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${OS_RESOURCE_DIR}/mupen64plus-bundle"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/resources/mupen64plus-bundle"
        "${OS_RESOURCE_DIR}/mupen64plus-bundle"
    COMMENT "Embedding mupen64plus bundle & vulkan into .app"
    VERBATIM # 加上这个选项可以防止 Ninja 错误解析特殊字符
)

# add_custom_command(TARGET appMupen64PlusQtQML POST_BUILD
#     COMMAND ${CMAKE_COMMAND} -E copy "${FRAMEWORK_DIR}/libMoltenVK.dylib" "${FRAMEWORK_DIR}/libvulkan.1.dylib"
#     COMMAND install_name_tool -id "@loader_path/libSDL2-2.0.0.dylib" "${FRAMEWORK_DIR}/libSDL2-2.0.0.dylib"
#     COMMAND install_name_tool -change "/opt/homebrew/opt/sdl2/lib/libSDL2-2.0.0.dylib" "@loader_path/libSDL2-2.0.0.dylib" "${FRAMEWORK_DIR}/mupen64plus-video-parallel.dylib"
#     COMMAND codesign -f -s - "${FRAMEWORK_DIR}/libSDL2-2.0.0.dylib"
#     COMMAND codesign -f -s - "${FRAMEWORK_DIR}/mupen64plus-video-parallel.dylib"
#     COMMENT "Fixing library paths and resigning for Apple Silicon M4..."
# )

include(GNUInstallDirs)
install(TARGETS appMupen64PlusQtQML
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# 使用 DIRECTORY 方式安全安装文件夹，并防止版本控制系统（如 .DS_Store 或 .git）的杂碎文件被打包进去
install(DIRECTORY mupen64plus-bundle
    DESTINATION "$<IF:$<PLATFORM_ID:Apple>,appMupen64PlusQtQML.app/Contents/Resources,${CMAKE_INSTALL_DATADIR}>"
    PATTERN ".DS_Store" EXCLUDE
    PATTERN ".git*" EXCLUDE
)
