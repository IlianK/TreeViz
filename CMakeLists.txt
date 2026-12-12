cmake_minimum_required(VERSION 3.16)

project(TreeViz VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

# Trees and inputs (Qt Core only), shared by the app and the tests
set(CORE_SOURCES
    inputs.cpp
    inputs.h
    trees/tree.cpp
    trees/tree.h
    trees/searchtree.cpp
    trees/searchtree.h
    trees/avltree.cpp
    trees/avltree.h
    trees/redblacktree.cpp
    trees/redblacktree.h
    trees/btree.cpp
    trees/btree.h
    trees/binaryheap.cpp
    trees/binaryheap.h
    trees/treeregistry.cpp
    trees/treeregistry.h
)

set(PROJECT_SOURCES
    main.cpp
    mainwindow.cpp
    mainwindow.h
    treeview.cpp
    treeview.h
    raceview.cpp
    raceview.h
    codeview.cpp
    codeview.h
    codedrawer.cpp
    codedrawer.h
    ${CORE_SOURCES}
    resources/resource.qrc
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(TreeViz MANUAL_FINALIZATION ${PROJECT_SOURCES})
else()
    add_executable(TreeViz ${PROJECT_SOURCES})
endif()

target_include_directories(TreeViz PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TreeViz PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)

set_target_properties(TreeViz PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(TreeViz)
endif()

# --- Tests: cmake --build <dir> && ctest --test-dir <dir> --output-on-failure ---
option(TREEVIZ_BUILD_TESTS "Build the tree correctness tests" ON)
if(TREEVIZ_BUILD_TESTS)
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    add_executable(tst_trees tests/tst_trees.cpp ${CORE_SOURCES})
    target_include_directories(tst_trees PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(tst_trees PRIVATE
        Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test)
    add_test(NAME tst_trees COMMAND tst_trees)
endif()
