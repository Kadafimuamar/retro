# Older CPack versions copy local user and group names into tar headers.
find_program(RETRO_PYTHON NAMES python3 REQUIRED)
foreach(package IN LISTS CPACK_PACKAGE_FILES)
    execute_process(
        COMMAND "${RETRO_PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/archive.py" "${package}"
        COMMAND_ERROR_IS_FATAL ANY)
endforeach()
