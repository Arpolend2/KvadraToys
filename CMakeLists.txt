cmake_minimum_required(VERSION 3.12)
project(ru.arpolend.KvadraToys VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX /usr CACHE PATH "Install prefix" FORCE)
endif()

find_package(Qt5 REQUIRED COMPONENTS Core DBus Gui Qml Quick Sensors Network)
find_package(PkgConfig REQUIRED)
pkg_check_modules(AURORA REQUIRED IMPORTED_TARGET auroraapp)
pkg_check_modules(STREAMCAMERA REQUIRED IMPORTED_TARGET streamcamera)

add_executable(${PROJECT_NAME} src/main.cpp src/inputgrabber.cpp src/linuxinput.cpp src/keyboardshortcut.cpp src/screenshot.cpp src/frameconversion.cpp src/notification.cpp src/filesearch.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE Qt5::Quick Qt5::DBus Qt5::Sensors Qt5::Network PkgConfig::AURORA PkgConfig::STREAMCAMERA)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)
install(FILES qml/Main.qml qml/CoverPage.qml qml/SearchPage.qml DESTINATION share/${PROJECT_NAME}/qml)
install(FILES
    qml/icons/input-enabled-white.svg qml/icons/input-enabled-black.svg
    qml/icons/input-disabled-white.svg qml/icons/input-disabled-black.svg
    DESTINATION share/${PROJECT_NAME}/qml/icons)
install(FILES ${PROJECT_NAME}.desktop DESTINATION share/applications)
install(FILES ${PROJECT_NAME}.svg DESTINATION share/icons/hicolor/scalable/apps)
foreach(size 86 108 128 172)
    install(FILES icons/${size}x${size}/${PROJECT_NAME}.png
        DESTINATION share/icons/hicolor/${size}x${size}/apps)
endforeach()
