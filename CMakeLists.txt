cmake_minimum_required(VERSION 3.21)
project(Retro VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

include(CTest)
include(GNUInstallDirs)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Concurrent Gui Qml Quick Network)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2>=2.24)

add_library(retro_core STATIC
    src/Api.cpp
    src/Catalogue.cpp
    src/Check.cpp
    src/Collection.cpp
    src/Covers.cpp
    src/Game.cpp
    src/GameFilterModel.cpp
    src/Gamepad.cpp
    src/IiDB.cpp
    src/Keys.cpp
    src/Launcher.cpp
    src/Library.cpp
    src/Memory.cpp
    src/Scanner.cpp
    src/Titles.cpp
)
target_include_directories(retro_core PUBLIC src)
target_link_libraries(retro_core PUBLIC
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network PkgConfig::SDL2
    PRIVATE Qt6::Concurrent)

add_executable(retro src/main.cpp)
target_link_libraries(retro PRIVATE retro_core)
target_compile_definitions(retro PRIVATE RETRO_VERSION="${PROJECT_VERSION}")

# Embed the interface so the installed executable can run outside the checkout.
file(GLOB_RECURSE retro_interface CONFIGURE_DEPENDS
    RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" qml/*.qml qml/*.js qml/*.svg)
qt_add_resources(retro retro_interface PREFIX "/retro" FILES ${retro_interface} desktop/retro.svg)

install(TARGETS retro RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES desktop/retro.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES desktop/retro.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DOCDIR}")
endif()
install(FILES README.md ROADMAP.md CHANGELOG.md CONTRIBUTING.md SECURITY.md
    DESTINATION "${CMAKE_INSTALL_DOCDIR}")
install(FILES desktop/retro.svg DESTINATION "${CMAKE_INSTALL_DOCDIR}/desktop")
install(FILES docs/INSTALL.md docs/GUIDE.md docs/ASSET-OWNERSHIP.md docs/THIRD-PARTY-NOTICES.md
    DESTINATION "${CMAKE_INSTALL_DOCDIR}/docs")
install(DIRECTORY docs/licenses/ DESTINATION "${CMAKE_INSTALL_DOCDIR}/docs/licenses")
install(FILES docs/images/home.png docs/images/library.png
    docs/images/collections.png docs/images/missing.png docs/images/details.png
    DESTINATION "${CMAKE_INSTALL_DOCDIR}/docs/images")
install(FILES examples/library.json examples/catalogue.json
    DESTINATION "${CMAKE_INSTALL_DOCDIR}/examples")
# A two-console shelf that needs no emulator, for a first look.
install(DIRECTORY examples/sample DESTINATION "${CMAKE_INSTALL_DOCDIR}/examples")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

set(CPACK_GENERATOR "TGZ")
set(CPACK_PACKAGE_NAME "retro")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "retro-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
set(CPACK_STRIP_FILES TRUE)
set(CPACK_POST_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Archive.cmake")
include(CPack)
