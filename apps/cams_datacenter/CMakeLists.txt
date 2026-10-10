qt_add_executable(cams_datacenter WIN32
    busy_indicator.cpp
    busy_indicator.h
    issue_group.cpp
    issue_group.h
    log_pane.cpp
    log_pane.h
    main.cpp
    main_window.cpp
    main_window.h
    qt_text.h
    root_group.cpp
    root_group.h
    task_runner.cpp
    task_runner.h
    verifier_group.cpp
    verifier_group.h
)
target_link_libraries(cams_datacenter PRIVATE cams_core Qt6::Widgets Qt6::Concurrent)
cams_copy_libcrypto(cams_datacenter)
