add_executable(cams_cardtool
    args.cpp
    args.h
    cmd_readers.cpp
    cmd_status.cpp
    commands.h
    main.cpp
)
target_link_libraries(cams_cardtool PRIVATE cams_core)
cams_copy_libcrypto(cams_cardtool)
