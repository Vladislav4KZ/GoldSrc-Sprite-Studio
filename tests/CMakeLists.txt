function(add_gss_test target_name source_file)
    add_executable(${target_name} ${source_file})
    target_link_libraries(${target_name} PRIVATE goldsrc_editor Qt6::Test)
    if(target_name STREQUAL "test_gui")
        add_test(NAME ${target_name} COMMAND ${target_name} -v2)
    else()
        add_test(NAME ${target_name} COMMAND ${target_name})
    endif()
    set_tests_properties(${target_name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 60
    )
endfunction()

add_gss_test(test_spr spr/test_spr.cpp)
add_gss_test(test_image image/test_image.cpp)
add_gss_test(test_palette palette/test_palette.cpp)
add_gss_test(test_document document/test_document.cpp)
add_gss_test(test_localization localization/test_localization.cpp)
add_gss_test(test_gui gui/test_gui.cpp)
