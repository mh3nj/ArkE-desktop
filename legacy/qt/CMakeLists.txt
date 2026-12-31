cmake_minimum_required(VERSION 3.21)
project(arke-desktop VERSION 3.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(ARKE_BUILD_GUI "Build Qt6 Quick/QML desktop GUI" ON)

add_library(arke_core STATIC
  src/core/themes.cpp
  src/core/desktop_settings.cpp
  src/core/i18n.cpp
  src/core/archive_store.cpp
)
target_include_directories(arke_core PUBLIC src/core)

enable_testing()
add_executable(test_arke_core tests/test_arke_core.cpp)
target_link_libraries(test_arke_core PRIVATE arke_core)
add_test(NAME arke_core_tests COMMAND test_arke_core WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/../..)
add_executable(test_vault_core tests/core_tests.cpp)
add_test(NAME arke_vault_tests COMMAND test_vault_core WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

if(ARKE_BUILD_GUI)
  find_package(Qt6 REQUIRED COMPONENTS Quick Widgets Svg QuickControls2)
  set(ARKE_GUI_SOURCES
    src/ui/main.cpp
    src/ui/app_bridge.hpp
    src/ui/app_bridge.cpp
    src/ui/tray_controller.hpp
    src/ui/tray_controller.cpp
    resources/arke.qrc
  )
  if(APPLE)
    add_executable(arke-desktop MACOSX_BUNDLE ${ARKE_GUI_SOURCES})
    set_target_properties(arke-desktop PROPERTIES
      MACOSX_BUNDLE_BUNDLE_NAME "ARK-E"
      MACOSX_BUNDLE_GUI_IDENTIFIER "com.dahgan.arke"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
      MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    )
  else()
    add_executable(arke-desktop WIN32 ${ARKE_GUI_SOURCES})
  endif()
  target_link_libraries(arke-desktop PRIVATE
    arke_core
    Qt6::Quick
    Qt6::Widgets
    Qt6::Svg
    Qt6::QuickControls2
  )
  target_compile_definitions(arke-desktop PRIVATE ARKE_APP_VERSION="${PROJECT_VERSION}")

  install(TARGETS arke-desktop
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
  )
  install(FILES assets/logo.svg DESTINATION share/icons/hicolor/scalable/apps RENAME arke.svg)
  install(DIRECTORY ../../assets/translations DESTINATION share/arke/assets)
  install(FILES ../../packaging/linux/com.dahgan.arke.metainfo.xml DESTINATION share/metainfo)
endif()

# CPack configuration for Windows MSI (WiX), Windows NSIS, Linux DEB, and Linux RPM
set(CPACK_PACKAGE_NAME "ARK-E")
set(CPACK_PACKAGE_VENDOR "Dahgan")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "ARK-E Personal Offline Memory Archive")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
set(CPACK_PACKAGE_EXECUTABLES "arke-desktop" "ARK-E")
set(CPACK_CREATE_DESKTOP_LINKS "arke-desktop")

if(WIN32)
  set(CPACK_GENERATOR "WIX;NSIS")
  set(CPACK_WIX_UPGRADE_GUID "7A2E3F4B-9C10-4D3E-8B2F-1D6E4A7C5910")
elseif(APPLE)
  set(CPACK_GENERATOR "DragNDrop")
else()
  set(CPACK_GENERATOR "DEB;RPM")
  set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Mohsen Jafari <mh3n.com>")
  set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
  set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6quick6, libqt6widgets6, libqt6svg6, libqt6quickcontrols2-6, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-dialogs, qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtquick-window, qml6-module-qtqml-workerscript")
  set(CPACK_RPM_PACKAGE_LICENSE "MIT")
  set(CPACK_RPM_PACKAGE_GROUP "Applications/Multimedia")
  set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtbase-gui, qt6-qtdeclarative, qt6-qtquickcontrols2, qt6-qtsvg")
endif()

include(CPack)
