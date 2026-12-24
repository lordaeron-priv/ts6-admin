qt_add_executable(ts6admin WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.h
    mainwindow.cpp
    connectiondialog.h
    connectiondialog.cpp
    queryconsole.h
    queryconsole.cpp
    serversettingsdialog.h
    serversettingsdialog.cpp
    permissionswidget.h
    permissionswidget.cpp
    groupswidget.h
    groupswidget.cpp
    banstokenswidget.h
    banstokenswidget.cpp
    maintenancewidget.h
    maintenancewidget.cpp
    permoverviewdialog.h
    permoverviewdialog.cpp
    fileswidget.h
    fileswidget.cpp
    statswidget.h
    statswidget.cpp
    serverwidget.h
    serverwidget.cpp
    userdbwidget.h
    userdbwidget.cpp
    miscwidget.h
    miscwidget.cpp
    helpdialog.h
    helpdialog.cpp
    resources.qrc
    ${CMAKE_CURRENT_SOURCE_DIR}/app.rc
)
# Einzige Versionsquelle im Build — installer/ts6admin_setup.iss
# (#define VER) beim Bumpen synchron halten!
target_compile_definitions(ts6admin PRIVATE APP_VERSION="0.2.0-rc1")
qt_add_translations(ts6admin
    IMMEDIATE_CALL
    TS_FILES
        translations/ts6admin_en.ts
        translations/ts6admin_fr.ts
)
target_link_libraries(ts6admin PRIVATE ts6core Qt6::Widgets)
