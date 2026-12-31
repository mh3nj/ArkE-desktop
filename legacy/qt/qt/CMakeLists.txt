cmake_minimum_required(VERSION 3.21)
project(ark_e_desktop VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Gui Core)

add_executable(arke
  main.cpp
  resources.qrc
  theme_qss.hpp
  life_review_widget.hpp
  sky_widget.hpp
  about_dialog.hpp
  settings_dialog.hpp
  theme_studio_dialog.hpp
  gift_dialog.hpp
  memory_dialogs.hpp
  main_window.hpp
)

target_include_directories(arke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../../src/core)
target_link_libraries(arke PRIVATE Qt6::Widgets Qt6::Gui Qt6::Core)
