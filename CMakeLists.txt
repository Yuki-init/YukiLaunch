cmake_minimum_required(VERSION 3.21)
project(YukiLaunch VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Quick Qml Xml Svg Concurrent Network)
qt_standard_project_setup(REQUIRES 6.5)

# Gamepad input through SDL3 (gamepad subsystem only, no SDL window). Without it: keyboard and touch.
option(YUKI_GAMEPAD "Gamepad input through SDL3" ON)

qt_add_executable(yukilaunch
    src/main.cpp
)

set(YUKI_QML
    qml/Theme.qml
    qml/Single.qml
    qml/Top.qml
    qml/Bottom.qml
    qml/DsCarousel.qml
    qml/YText.qml
    qml/Icon.qml
    qml/ArtImage.qml
    qml/ButtonGlyph.qml
    qml/HintBar.qml
    qml/StatusBar.qml
    qml/Battery.qml
    qml/Background.qml
    qml/GamePicture.qml
    qml/PageGrid.qml
    qml/SystemTile.qml
    qml/SystemsPage.qml
    qml/GamesPage.qml
    qml/GameList.qml
    qml/GameDetails.qml
    qml/MenuOverlay.qml
    qml/SettingsPage.qml
    qml/MediaPage.qml
    qml/NowPlaying.qml
    qml/PhotoView.qml
    qml/SearchPage.qml
    qml/Keyboard.qml
    qml/StorePage.qml
    qml/StoreDetails.qml
    qml/Toast.qml
    qml/LaunchOverlay.qml
    qml/GamePanel.qml
    qml/StateOverlay.qml
)
# QML files sit at the module root in the resources, so they see each other and the C++ types without imports.
foreach(f IN LISTS YUKI_QML)
    get_filename_component(n ${f} NAME)
    set_source_files_properties(${f} PROPERTIES QT_RESOURCE_ALIAS ${n})
endforeach()
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(yukilaunch
    URI Yuki
    VERSION 1.0
    QML_FILES ${YUKI_QML}
    SOURCES
        src/config.h src/config.cpp
        src/units.h src/units.cpp
        src/esde.h src/esde.cpp
        src/library.h src/library.cpp
        src/discs.h src/discs.cpp
        src/makers.h src/makers.cpp
        src/gamefile.h src/gamefile.cpp
        src/extras.h src/extras.cpp
        src/power.h src/power.cpp
        src/nav.h src/nav.cpp
        src/settings.h src/settings.cpp
        src/media.h src/media.cpp
        src/player.h src/player.cpp
        src/search.h src/search.cpp
        src/romm.h src/romm.cpp
        src/downloads.h src/downloads.cpp
        src/store.h src/store.cpp
        src/launcher.h src/launcher.cpp
        src/panel.h src/panel.cpp
        src/input.h src/input.cpp
        src/device.h src/device.cpp
        src/windows.h src/windows.cpp
    RESOURCES
        theme/theme.json
        resources/es_find_rules.xml
        assets/icons/star.svg
        assets/icons/back.svg
        assets/icons/menu.svg
        assets/icons/clock.svg
        assets/icons/collection.svg
        assets/icons/gamepad.svg
        assets/icons/yuki.svg
        assets/icons/music.svg
        assets/icons/video.svg
        assets/icons/photo.svg
        assets/icons/folder.svg
        assets/icons/shuffle.svg
        assets/icons/pause.svg
        assets/icons/play.svg
        assets/icons/save.svg
        assets/icons/disc-next.svg
        assets/icons/disc-prev.svg
        assets/icons/restore.svg
        assets/icons/reset.svg
        assets/icons/forward.svg
        assets/icons/camera.svg
        assets/icons/sliders.svg
        assets/icons/power.svg
        assets/icons/cartridge.svg
        assets/icons/disc.svg
        assets/icons/handheld.svg
        assets/icons/arcade.svg
        assets/icons/computer.svg
        assets/icons/phone.svg
        assets/icons/tools.svg
        assets/icons/search.svg
        assets/icons/store.svg
        assets/icons/tile-one.svg
        assets/icons/tile-four.svg
)

target_include_directories(yukilaunch PRIVATE src)
target_compile_definitions(yukilaunch PRIVATE YUKI_VERSION="${PROJECT_VERSION}")
find_package(ZLIB REQUIRED)
find_package(LibLZMA REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ZSTD REQUIRED IMPORTED_TARGET libzstd)
target_link_libraries(yukilaunch PRIVATE ZLIB::ZLIB LibLZMA::LibLZMA PkgConfig::ZSTD)
target_link_libraries(yukilaunch PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::Xml Qt6::Concurrent Qt6::Network)

if(YUKI_GAMEPAD)
    find_package(SDL3 CONFIG REQUIRED)
    target_link_libraries(yukilaunch PRIVATE SDL3::SDL3)
    target_compile_definitions(yukilaunch PRIVATE YUKI_HAVE_SDL)
endif()

# The code to scan when the game store is connected. Without it: the address and code to type.
pkg_check_modules(QRENCODE IMPORTED_TARGET libqrencode)
if(QRENCODE_FOUND)
    target_link_libraries(yukilaunch PRIVATE PkgConfig::QRENCODE)
    target_compile_definitions(yukilaunch PRIVATE YUKI_HAVE_QR)
endif()

include(GNUInstallDirs)
install(TARGETS yukilaunch RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY themes layouts DESTINATION ${CMAKE_INSTALL_DATADIR}/yukilaunch) # Settings > Appearance: Colors, Layout
