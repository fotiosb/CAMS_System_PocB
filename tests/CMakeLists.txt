add_executable(core_tests
    fake_card.h
    test_apdu.cpp
    test_main.cpp
    test_piv.cpp
    test_reader_select.cpp
    test_tlv.cpp
    testing.h
)
target_link_libraries(core_tests PRIVATE cams_core)
cams_copy_libcrypto(core_tests)
add_test(NAME core_tests COMMAND core_tests)
