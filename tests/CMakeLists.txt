add_executable(core_tests
    fake_card.h
    login_fixture.h
    soft_key.h
    soft_piv_card.h
    test_apdu.cpp
    test_crypto.cpp
    test_loopback.cpp
    test_main.cpp
    test_piv.cpp
    test_piv_ops.cpp
    test_proto.cpp
    test_reader_select.cpp
    test_records.cpp
    test_station_session.cpp
    test_station_text.cpp
    test_status.cpp
    test_tlv.cpp
    test_verifier.cpp
    testing.h
)
target_link_libraries(core_tests PRIVATE cams_core Qt6::Core Qt6::Network)
cams_copy_libcrypto(core_tests)
add_test(NAME core_tests COMMAND core_tests)
