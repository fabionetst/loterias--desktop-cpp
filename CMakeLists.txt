cmake_minimum_required(VERSION 3.16)
project(loterias_desktop_cpp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)

pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)

add_executable(loterias-desktop
    src/main.cpp
    src/domain/Types.cpp
    src/domain/LotofacilGame.cpp
    src/domain/MegaSenaGame.cpp
    src/domain/QuinaGame.cpp
    src/domain/LotomaniaGame.cpp
    src/data/AppPaths.cpp
    src/data/LotteryConfigs.cpp
    src/data/HistoryRepository.cpp
    src/data/SavedGamesRepository.cpp
    src/ui/HomeView.cpp
    src/ui/LotteryView.cpp
    src/ui/MainWindow.cpp
)

target_include_directories(loterias-desktop PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(loterias-desktop PRIVATE
    PkgConfig::GTKMM
    CURL::libcurl
    nlohmann_json::nlohmann_json
    Threads::Threads
)

target_compile_options(loterias-desktop PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_custom_command(TARGET loterias-desktop POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/data $<TARGET_FILE_DIR:loterias-desktop>/data
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:loterias-desktop>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/resources $<TARGET_FILE_DIR:loterias-desktop>/resources
)

set(LOTERIAS_EXE_PATH "${CMAKE_BINARY_DIR}/loterias-desktop")
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/resources/loterias-desktop.desktop.in
    ${CMAKE_BINARY_DIR}/loterias-desktop.desktop
    @ONLY
)
