find_package(Qt6 6.6 REQUIRED COMPONENTS Test)

function(retro_add_test test)
    add_executable(${test} "${test}.cpp")
    target_link_libraries(${test} PRIVATE retro_core Qt6::Test)
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES
        TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endfunction()

retro_add_test(library_tests)
retro_add_test(metadata_tests)
retro_add_test(gamepad_tests)
retro_add_test(ui_tests)
target_compile_definitions(ui_tests PRIVATE RETRO_TEST_QML_DIR="${PROJECT_SOURCE_DIR}/qml")

find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
add_test(NAME installed_smoke
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/installed_smoke.py"
        --cmake "${CMAKE_COMMAND}" --build "${PROJECT_BINARY_DIR}"
        --bin "${CMAKE_INSTALL_BINDIR}/retro" --data "${CMAKE_INSTALL_DATADIR}"
        --docs "${CMAKE_INSTALL_DOCDIR}" --version "${PROJECT_VERSION}")
set_tests_properties(installed_smoke PROPERTIES TIMEOUT 60)
