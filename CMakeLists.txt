cmake_minimum_required(VERSION 3.21)
project(omakeybr LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)
# ICU names languages and regions in the interface language, as keybr's
# Intl.DisplayNames does; Qt itself depends on it.
find_package(ICU REQUIRED COMPONENTS uc)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB omakeybr_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM omakeybr_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(omakeybr_core STATIC ${omakeybr_sources})
target_include_directories(omakeybr_core PUBLIC src)
target_link_libraries(omakeybr_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus ICU::uc)
target_compile_options(omakeybr_core PUBLIC -Wall -Wextra)

# data/ holds keybr's language models and word lists (scripts/import-keybr.py).
add_executable(omakeybr src/main.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(omakeybr PRIVATE omakeybr_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(omakeybr_tests tests/omakeybr_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(omakeybr_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME omakeybr_tests COMMAND omakeybr_tests)
set_tests_properties(omakeybr_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS omakeybr RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/omakeybr.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/omakeybr.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omakeybr)

# Lessons besides the guided one, the typing test's generators, and the code
# grammars, against what upstream generates (tests/fixtures/lessons.json).
add_executable(lessons_tests tests/lessons_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(lessons_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME lessons_tests COMMAND lessons_tests)
set_tests_properties(lessons_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# Persistence, statistics and settings; they run offscreen with temporary
# files, never the user's.
add_executable(storage_tests tests/storage_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(storage_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME storage_tests COMMAND storage_tests)
set_tests_properties(storage_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The keyboard tests need the layouts, so they carry the resources too.
add_executable(keyboard_tests tests/keyboard_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(keyboard_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME keyboard_tests COMMAND keyboard_tests)
set_tests_properties(keyboard_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The typing test: its session on a clock the test moves by hand, and the
# real window switched to it.
add_executable(typingtest_tests tests/typingtest_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(typingtest_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME typingtest_tests COMMAND typingtest_tests)
set_tests_properties(typingtest_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The profile page's numbers, and the window with it open, with and without results.
add_executable(profile_tests tests/profile_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(profile_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME profile_tests COMMAND profile_tests)
set_tests_properties(profile_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The settings page: the option catalog, importing and exporting results with
# a fake file picker, and the real window with a settings change in it.
add_executable(settingsview_tests tests/settingsview_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(settingsview_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME settingsview_tests COMMAND settingsview_tests)
set_tests_properties(settingsview_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The custom layout designer: keybr's layout JSON in and out, live import,
# files through a fake picker, and clicks on the virtual keyboard.
add_executable(designer_tests tests/designer_tests.cpp src/resources.qrc data/data.qrc data/sounds.qrc data/fonts.qrc)
target_link_libraries(designer_tests PRIVATE omakeybr_core Qt6::Test)
add_test(NAME designer_tests COMMAND designer_tests)
set_tests_properties(designer_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
