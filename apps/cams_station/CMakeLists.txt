qt_add_executable(cams_station WIN32
    card_watcher.cpp
    card_watcher.h
    main.cpp
    main_window.cpp
    main_window.h
    pin_dialog.cpp
    pin_dialog.h
    qt_text.h
    result_dialog.cpp
    result_dialog.h
)
target_link_libraries(cams_station PRIVATE cams_core Qt6::Widgets Qt6::Concurrent)
cams_copy_libcrypto(cams_station)
