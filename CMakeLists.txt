cmake_minimum_required(VERSION 3.20)
project(vigil LANGUAGES CXX VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core DBus Gui Qml Quick QuickControls2)
find_package(KF6I18n REQUIRED)
include(GNUInstallDirs)

add_compile_definitions(QT_NO_CAST_FROM_ASCII QT_NO_KEYWORDS VIGIL_VERSION="${PROJECT_VERSION}")

add_library(vigilcommon STATIC src/common/ring.cpp src/common/ring.h src/common/sysfs.cpp src/common/sysfs.h
            src/common/record.h)
target_include_directories(vigilcommon PUBLIC src/common)
target_link_libraries(vigilcommon PUBLIC Qt6::Core)

add_executable(vigild src/daemon/main.cpp src/daemon/sampler.cpp src/daemon/sampler.h src/daemon/store.cpp
               src/daemon/store.h)
target_link_libraries(vigild PRIVATE vigilcommon Qt6::DBus)
install(TARGETS vigild DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})

add_executable(vigil src/app/main.cpp src/app/series.cpp src/app/series.h src/app/history.cpp src/app/history.h
               src/app/live.cpp src/app/live.h src/app/chart.cpp src/app/chart.h)
qt_add_resources(vigil qml PREFIX / FILES qml/Main.qml qml/ChartView.qml qml/CurrentPage.qml qml/BatteryPage.qml
                 qml/SleepPage.qml qml/Fmt.js)
target_link_libraries(vigil PRIVATE vigilcommon Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 KF6::I18n
                      KF6::I18nQml)
install(TARGETS vigil DESTINATION ${CMAKE_INSTALL_BINDIR})

configure_file(data/vigil.service.in vigil.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/vigil.service DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/system)
install(FILES data/io.github.masterxq.Vigil.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/io.github.masterxq.Vigil.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

ki18n_install(po)

enable_testing()
add_executable(vigil-test tests/test.cpp src/app/series.cpp src/app/history.cpp src/daemon/store.cpp)
target_include_directories(vigil-test PRIVATE src/app src/daemon)
target_link_libraries(vigil-test PRIVATE vigilcommon)
add_test(NAME vigil-test COMMAND vigil-test)
