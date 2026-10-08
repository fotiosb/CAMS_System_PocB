add_library(cams_core STATIC
    include/cams/apdu.h
    include/cams/bytes.h
    include/cams/error.h
    include/cams/log.h
    include/cams/ossl.h
    include/cams/paths.h
    include/cams/pcsc.h
    include/cams/piv.h
    include/cams/reader_select.h
    include/cams/text.h
    include/cams/tlv.h
    include/cams/x509_info.h
    src/apdu.cpp
    src/bytes.cpp
    src/error.cpp
    src/log.cpp
    src/ossl.cpp
    src/paths.cpp
    src/pcsc.cpp
    src/piv.cpp
    src/reader_select.cpp
    src/text_win.cpp
    src/tlv.cpp
    src/x509_info.cpp
)
target_include_directories(cams_core PUBLIC include)
target_link_libraries(cams_core PUBLIC OpenSSL::Crypto winscard)
