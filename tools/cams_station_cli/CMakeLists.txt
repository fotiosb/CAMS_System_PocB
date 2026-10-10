add_executable(cams_station_cli
    args.cpp
    args.h
    cmd_login.cpp
    cmd_readers.cpp
    commands.h
    main.cpp
)
target_link_libraries(cams_station_cli PRIVATE cams_core Qt6::Core)
cams_copy_libcrypto(cams_station_cli)
