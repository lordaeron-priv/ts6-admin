add_executable(ts6admin
    main.cpp
    mainwindow.h
    mainwindow.cpp
    connectiondialog.h
    connectiondialog.cpp
    queryconsole.h
    queryconsole.cpp
    serversettingsdialog.h
    serversettingsdialog.cpp
)
target_link_libraries(ts6admin PRIVATE ts6core Qt6::Widgets)
