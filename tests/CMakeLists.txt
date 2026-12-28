find_package(Qt6 REQUIRED COMPONENTS Test Core)
find_package(Qt6 REQUIRED COMPONENTS Sql)

qt_add_executable(tst_parsers tst_parsers.cpp)
target_include_directories(tst_parsers PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(tst_parsers PRIVATE Qt6::Core Qt6::Test)

add_test(NAME parsers COMMAND tst_parsers)

# HistoryStore / HistoryQueryModel are compiled straight into this target (the
# app has no static lib yet), mirroring how the sources land in the executable.
qt_add_executable(tst_historystore
    tst_historystore.cpp
    ${CMAKE_SOURCE_DIR}/src/core/HistoryStore.cpp
    ${CMAKE_SOURCE_DIR}/src/core/HistoryQueryModel.cpp
)
target_include_directories(tst_historystore PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/core)
target_link_libraries(tst_historystore PRIVATE Qt6::Core Qt6::Test Qt6::Sql)

add_test(NAME historystore COMMAND tst_historystore)
