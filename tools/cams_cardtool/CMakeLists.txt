add_executable(cams_cardtool
    args.cpp
    args.h
    cmd_issue.cpp
    cmd_readers.cpp
    cmd_rootinit.cpp
    cmd_selftest.cpp
    cmd_serve.cpp
    cmd_status.cpp
    commands.h
    main.cpp
)
target_link_libraries(cams_cardtool PRIVATE cams_core Qt6::Core)
cams_copy_libcrypto(cams_cardtool)
